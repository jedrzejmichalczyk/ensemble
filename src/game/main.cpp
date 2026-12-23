#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include "engine/gpu.h"
#include "engine/ui.h"
#include "game/hud.h"
#include "game/renderer.h"
#include "game/scene.h"
#include "sim/savefile.h"

using namespace game;

namespace {

const char* kHelp = R"(Ensemble

  --seed N         valley to play in
  --size WxH       window or picture size
  --no-vsync

Studio mode renders pictures without opening a window:
  --shot FILE.png  save a picture and quit
  --ticks N        let the tribes (both played by the computer) live for N ticks first; 20 per second
  --load GAME      a saved game instead of a fresh valley
  --look X,Y       centre of the picture, in tiles
  --focus NAME     ... or on the first thing of that kind, e.g. Tree, Hearth, Mammoth, "Fish shoal"
  --work           ... or on somebody hard at work, combined with --focus: at work on such a thing
  --zoom H         world units from top to bottom, default 17
  --frames N       save N pictures FILE-000.png, FILE-001.png ... 2 ticks apart
  --reveal         no fog of war
  --no-hud
  --select         select what the picture is centred on
)";

struct Args {
    std::map<std::string, std::string> values;
    Args(int argc, char** argv) {
        for (int i = 1; i < argc; ++i) {
            const std::string key = argv[i];
            const bool value = i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0;
            values[key] = value ? argv[++i] : "";
        }
    }
    bool has(const std::string& k) const { return values.contains(k); }
    std::string text(const std::string& k, const std::string& other = "") const { const auto it = values.find(k); return it == values.end() ? other : it->second; }
    double number(const std::string& k, double other) const { return has(k) ? std::atof(text(k).c_str()) : other; }
    glm::vec2 pair(const std::string& k, char sep, glm::vec2 other) const {
        const std::string v = text(k);
        const size_t cut = v.find(sep);
        return cut == std::string::npos ? other : glm::vec2(std::atof(v.c_str()), std::atof(v.c_str() + cut + 1));
    }
};

glm::vec2 campOf(const sim::World& w, int p) {
    const sim::Tile t = w.map().start[p];
    return {static_cast<float>(t.x) + 0.5f, static_cast<float>(t.y) + 1.5f};
}

int studio(const Args& args, uint64_t seed, glm::uvec2 size) {
    engine::Gpu gpu(nullptr, false);
    std::optional<sim::Saved> saved;
    if (args.has("--load")) {
        saved = sim::readSave(args.text("--load"));
        if (!saved) { SDL_Log("cannot read %s", args.text("--load").c_str()); return 2; }
    }
    sim::World world = saved ? std::move(saved->world) : sim::World(seed);
    const Models models = buildModels();
    Scene scene(world);
    Renderer renderer(gpu, world, models);
    engine::Ui ui(gpu);
    Hud hud(1);
    sim::Bot one(1), two(2);
    if (saved) two.remember(saved->rival);
    auto step = [&] {
        if (!saved) one.think(world);
        two.think(world);
        world.tick();
        scene.onEvents(world);
        hud.onTick(world);
        world.clearEvents();
    };
    for (int i = 0; i < static_cast<int>(args.number("--ticks", 0)); ++i) step();

    Camera cam;
    cam.screen = size;
    cam.height = static_cast<float>(args.number("--zoom", 17));
    cam.target = campOf(world, 1);
    const std::string kind = args.text("--focus");
    if (args.has("--focus") || args.has("--work")) {
        const glm::vec2 home = campOf(world, 1);
        const sim::Entity* best = nullptr;
        float bestD = 1e9f;
        for (const sim::Entity& e : world.entities()) {
            if (e.type == sim::Type::None) continue;
            const sim::Entity* on = world.find(e.target);
            const bool match = args.has("--work")
                ? sim::isHuman(e.type) && e.work != sim::Work::None && (kind.empty() || (on && kind == sim::def(on->type).name))
                : kind == sim::def(e.type).name;
            const float d = glm::distance(home, {e.pos.x.toFloat(), e.pos.y.toFloat()});
            if (match && d < bestD) { best = &e; bestD = d; }
        }
        if (!best) { SDL_Log("nothing to look at: %s", kind.c_str()); return 2; }
        cam.target = {best->pos.x.toFloat(), best->pos.y.toFloat()};
        if (args.has("--select")) hud.select({best->id});
    }
    cam.target = args.pair("--look", ',', cam.target);

    ViewState view = hud.view();
    view.revealAll = args.has("--reveal");
    const int frames = std::max(1, static_cast<int>(args.number("--frames", 1)));
    const std::string file = args.text("--shot");
    DrawList list;
    for (int i = 0; i < 30; ++i) renderer.updateMaps(world, 1, scene.wear(), view.revealAll);
    for (int i = 0; i < (saved ? 2 : 40); ++i) { step(); scene.build(world, cam, view, 1, 0.05f, list); }  // let smoke and fire settle
    for (int i = 0; i < frames; ++i) {
        if (i) for (int k = 0; k < 2; ++k) { step(); scene.build(world, cam, view, 1, 0.05f, list); }
        renderer.updateMaps(world, 1, scene.wear(), view.revealAll);
        scene.build(world, cam, view, 1, 0, list);
        ui.begin(cam.screen, cam.screen.y / 1080);
        if (!args.has("--no-hud")) hud.draw(ui, world, cam);
        std::string name = file;
        if (frames > 1) {
            char tail[16];
            SDL_snprintf(tail, sizeof tail, "-%03d.png", i);
            name = file.substr(0, file.rfind(".png")) + tail;
        }
        renderer.draw(list, ui, size, name);
    }
    SDL_Log("%s: day %d, tick %u, %d degrees", file.c_str(), world.day(), world.now(), world.temperature());
    return 0;
}

int play(const Args& args, uint64_t seed, glm::uvec2 size) {
    SDL_Window* window = SDL_CreateWindow("Ensemble", static_cast<int>(size.x), static_cast<int>(size.y),
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) engine::fail("Could not open a window.");
    {
        engine::Gpu gpu(window, !args.has("--no-vsync"));
        sim::World world(seed);
        const Models models = buildModels();
        Scene scene(world);
        Renderer renderer(gpu, world, models);
        engine::Ui ui(gpu);
        Hud hud(1);
        sim::Bot rival(2);
        Camera cam;
        cam.target = campOf(world, 1);
        DrawList list;
        const double tick = 1.0 / sim::kTicksPerSecond;
        double owed = 0, mapsAge = 1;
        Uint64 last = SDL_GetPerformanceCounter();
        const uint32_t stopAfter = static_cast<uint32_t>(args.number("--quit-after", 0));  // for automated runs

        while (!hud.quit) {
            const Uint64 now = SDL_GetPerformanceCounter();
            const double dt = std::min(static_cast<double>(now - last) / static_cast<double>(SDL_GetPerformanceFrequency()), 0.1);
            last = now;
            int w = 0, h = 0;
            SDL_GetWindowSizeInPixels(window, &w, &h);
            cam.screen = {std::max(w, 1), std::max(h, 1)};

            for (SDL_Event e; SDL_PollEvent(&e);) hud.onEvent(e, world, scene, cam);
            hud.update(world, scene, cam, static_cast<float>(dt));

            owed += hud.paused ? 0 : dt * hud.speed;
            for (const sim::Command& c : hud.takeCommands()) world.apply(c);
            for (int n = 0; owed >= tick; owed -= tick) {
                if (++n > 8) { owed = 0; break; }  // slow machine: slow the game down rather than spiral
                rival.think(world);
                world.tick();
                scene.onEvents(world);
                hud.onTick(world);
                world.clearEvents();
            }
            if ((mapsAge += dt) > 0.05) {
                renderer.updateMaps(world, 1, scene.wear(), hud.view().revealAll);
                mapsAge = 0;
            }
            scene.build(world, cam, hud.view(), static_cast<float>(owed / tick), hud.paused ? 0 : static_cast<float>(dt) * static_cast<float>(hud.speed), list);
            ui.begin(cam.screen, std::max(cam.screen.y / 1080, 0.6f));
            hud.draw(ui, world, cam);
            renderer.draw(list, ui, {}, {});
            if (stopAfter && world.now() >= stopAfter) break;
        }
    }
    SDL_DestroyWindow(window);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const Args args(argc, argv);
    if (args.has("--help")) { SDL_Log("%s", kHelp); return 0; }
    SDL_SetAppMetadata("Ensemble", "0.1.0", "ensemble.rts");
    const uint64_t seed = args.has("--seed") ? static_cast<uint64_t>(args.number("--seed", 1)) : args.has("--shot") ? 1 : SDL_GetPerformanceCounter();
    const glm::vec2 s = args.pair("--size", 'x', {1600, 900});
    if (args.has("--shot") && !SDL_getenv("SDL_VIDEODRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen,x11,wayland,cocoa,windows");
    if (!SDL_Init(SDL_INIT_VIDEO)) engine::fail("SDL could not start.");
    const int code = args.has("--shot") ? studio(args, seed, glm::uvec2(s)) : play(args, seed, glm::uvec2(s));
    SDL_Quit();
    return code;
}
