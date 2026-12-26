#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <glm/glm.hpp>
#include "engine/audio.h"
#include "engine/gpu.h"
#include "engine/host.h"
#include "engine/ui.h"
#include "game/exhibit.h"
#include "game/hud.h"
#include "game/likeness.h"
#include "game/parts.h"
#include "game/pointer.h"
#include "game/renderer.h"
#include "game/scene.h"
#include "game/score.h"
#include "game/soundscape.h"
#include "game/show.h"
#include "sim/journal.h"
#include "sim/savefile.h"
#include "sim/version.h"

using namespace game;

namespace {

const char* kHelp = R"(Ensemble

  --seed N         valley to play in
  --crossing       ... and not a valley but the way across the mountains
  --size WxH       window or picture size
  --no-vsync
  --no-sound
  --load GAME      start from this saved game
  --exhibit S      for a museum or a gallery: fills the screen, and when nobody has touched it for S seconds (40) the great
                   moments follow each other

Studio mode renders pictures without opening a window:
  --shot FILE.png  save a picture and quit
  --ticks N        let the tribes (both played by the computer) live for N ticks first; 20 per second
  --load GAME      a saved game instead of a fresh valley
  --both           ... in which the computer plays both tribes
  --look X,Y       centre of the picture, in tiles
  --focus NAME     ... or on the first thing of that kind, e.g. Tree, Hearth, Mammoth, "Fish shoal"
  --select         ... and it is chosen; --talk: and answers an order, with --hostile to attack; --select-tribe: everybody is
  --work           ... or on somebody hard at work, combined with --focus: at work on such a thing
  --zoom H         world units from top to bottom, default 15
  --frames N       save N pictures FILE-000.png, FILE-001.png ... 2 ticks apart
  --film           ... instead 30 pictures a second, smoothly, for making a video
  --wav FILE.wav   the sound that belongs to those pictures
  --prod           ... in which somebody clicks on what --focus found, once a second
  --blind          ... only the sound and none of the pictures, which is a hundred times faster
  --steps          ... and write down where heels and balls of the feet are in every picture, to see whether they slide
  --glide H        zoom to this height during the film
  --pan X,Y        ... and move to this place
  --follow         ... or stay with what --focus found (with --look: the one nearest to that place)
  --diary          instead of a picture: in which tick somebody throws, fights, falls or tells, and where, to know which --ticks to film
  --speed F        time run F times as fast in the film: 0.3 is slow motion, 20 shows the snow falling and the paths forming
  --reveal         no fog of war
  --likeness I     only the portrait of the first of --focus, dressed up as sample person I
  --facing D       ... seen from D degrees further round
  --each           ... and in the next picture the next one
  --say WHAT       ... who says so, 30 pictures a second with --film: chosen, yes, fight, enough, sore, cold, sleepy, chat; --line N: which of those
  --voices F.wav   nothing but everything they can say, one after another: men, women, children
  --pointers F.png nothing but the pointers of the mouse, as they are and enlarged, on snow and at night
  --as STATE       ... who is hurt, cold, sick, asleep, down, grieving or talking
  --lineup N       a row of sample people, chosen by N
  --only I         ... just one of them, 0..7
  --acts K         ... at eight kinds of work, K = 1, 2 or 3
  --strip ACT      ... one of them (--only) at eight moments of an act: Walk, Run, Chop, Throw ...
  --facing D       ... turned D degrees away
  --carry NAME     ... with what they bring home from there: Tree, Carcass, "Flint outcrop", "Berry bush"
  --wardrobe N     what everybody wears: 0 summer hides, 1 leggings and capes, 2 sewn shirts, 3 coats of fur
  --alone          what --focus found, and nothing else
  --model N        one shape out of models.h, and nothing else
  --portrait Y,P   a free camera turned Y degrees and raised P, for posters
  --frame H,L      with --portrait: H tiles high, looking L tiles above the ground
  --no-hud
  --wall           what the tribe remembers; --kin N: who its people are, and the life of number N
  --select         select what the picture is centred on
  --do "E D W @84,20 down @84,26"   keys and mouse, as a player would use them: letters, Esc, Return, a place in
                   tiles, down, up, right, click, shift, noshift, and a number of ticks to wait
  --title          the opening screen
  --fine           with --title or --tableau: people sculpted as finely as for a portrait
  --tableau NAME   one of the great moments: cave, morning, leaving, winter, strangers, hunt, hands, goodland, coldhearth, north, dark, sun
  --age S          ... S seconds after the curtain rose; it begins as a drawing on the rock
  --wav FILE.wav   ... and its music, --seconds long
  --load GAME      ... as the last picture of this game, which has to be about to end; --said S seconds after the last word began
  --elders         with --crossing: what is said before it begins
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

// Orders are carried out at once, whether time passes or not, and answered.
bool obey(sim::World& world, Hud& hud) {
    const std::vector<sim::Command> orders = hud.takeCommands();
    for (const sim::Command& c : orders) {
        const size_t since = world.events().size();
        world.apply(c);
        hud.answer(world, c, since);
    }
    return !orders.empty();
}

// A player's hands, for pictures of the interface: see --do.
void play(const std::string& script, Hud& hud, sim::World& world, const Scene& scene, Camera& cam, const std::function<void()>& step, const std::function<void()>& look) {
    glm::vec2 mouse(0);
    bool shift = false;
    auto send = [&](SDL_Event e) {
        hud.onEvent(e, world, scene, cam);
        hud.update(world, scene, cam, 0.01f);
        obey(world, hud);
        hud.onTick(world);
        world.clearEvents();
    };
    auto key = [&](SDL_Keycode k, bool down) { SDL_Event e{}; e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; e.key.key = k; e.key.down = down; e.key.mod = shift ? SDL_KMOD_SHIFT : SDL_KMOD_NONE; send(e); };
    auto button = [&](uint8_t b, bool down) { SDL_Event e{}; e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP; e.button.button = b; e.button.x = mouse.x, e.button.y = mouse.y; send(e); };
    std::istringstream words(script);
    for (std::string word; words >> word;) {
        look();         // the buttons have to be somewhere before they can be pressed
        if (word == "down" || word == "click") button(SDL_BUTTON_LEFT, true);
        if (word == "up" || word == "click") button(SDL_BUTTON_LEFT, false);
        if (word == "right") button(SDL_BUTTON_RIGHT, true), button(SDL_BUTTON_RIGHT, false);
        if (word == "shift" || word == "noshift") shift = word == "shift", key(SDLK_LSHIFT, shift);
        else if (word[0] == '@' || word.find(',') != std::string::npos) {
            const bool tiles = word[0] == '@';
            const size_t cut = word.find(',');
            mouse = {std::atof(word.c_str() + tiles), std::atof(word.c_str() + cut + 1)};
            if (tiles) mouse = cam.toScreen({mouse.x, scene.height(world, mouse), mouse.y});
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_MOTION, e.motion.x = mouse.x, e.motion.y = mouse.y;
            send(e);
        } else if (std::isdigit(static_cast<unsigned char>(word[0]))) for (int i = std::atoi(word.c_str()); i > 0; --i) step(), hud.update(world, scene, cam, 0.05f);
        else if (word == "Esc" || word == "Return" || word.size() == 1) {
            const SDL_Keycode k = word == "Esc" ? SDLK_ESCAPE : word == "Return" ? SDLK_RETURN : static_cast<SDL_Keycode>(std::tolower(static_cast<unsigned char>(word[0])));
            key(k, true), key(k, false);
        }
    }
}

glm::vec2 campOf(const sim::World& w, int p) {
    if (const sim::Entity* fire = w.campOf(p)) return {fire->pos.x.toFloat(), fire->pos.y.toFloat() + 1};
    glm::vec2 sum(0);
    float n = 0;
    if (w.north())                          // they have only just come, and have no fire yet
        for (const sim::Entity& e : w.entities()) if (e.owner == p && sim::isHuman(e.type)) sum += glm::vec2(e.pos.x.toFloat(), e.pos.y.toFloat()), ++n;
    const sim::Tile t = w.map().start[p];
    return n > 0 ? sum / n : glm::vec2(static_cast<float>(t.x) + 0.5f, static_cast<float>(t.y) + 1.5f);
}

sim::Land landOf(const Args& args) { return args.has("--crossing") ? sim::Land::Crossing : sim::Land::Valley; }

// Pictures of a tableau. The valley stands by, for the sake of whoever needs one.
int rehearse(const Args& args, uint64_t seed, glm::uvec2 size, Tableau which) {
    engine::Gpu gpu(nullptr, false);
    std::optional<sim::Saved> saved;
    if (args.has("--load")) saved = sim::readSave(args.text("--load"));
    sim::World world = saved ? std::move(saved->world) : sim::World(seed);
    const Models models = buildModels(args.has("--fine") ? Fine::All : Fine::None);
    Renderer renderer(gpu, world, models);
    engine::Ui ui(gpu);
    Show show(models);
    Hud hud(1);
    Camera cam;
    cam.screen = size;
    if (args.has("--title")) hud.showTitle(true);
    if (saved) {                                // a game about to end: what is said in front of its last picture
        for (int i = 0; i < 1200 && !hud.atEnd(); ++i) { world.clearEvents(); world.tick(); hud.onTick(world); }
        const Scene scene(world, models);
        ui.begin(size, static_cast<float>(size.y) / 1080);
        hud.onStage = true;
        hud.draw(ui, world, cam);
        hud.update(world, scene, cam, static_cast<float>(args.number("--said", 15)));
    }
    const Uint64 before = SDL_GetPerformanceCounter();
    show.newGame(0, static_cast<int>(args.number("--north", 1)));
    show.rehearse(which, static_cast<float>(args.number("--age", 9)));
    SDL_Log("%s: %.2f s", nameOf(which), static_cast<double>(SDL_GetPerformanceCounter() - before) / static_cast<double>(SDL_GetPerformanceFrequency()));
    if (args.has("--wav")) {                    // its music, from the curtain on
        engine::Mixer mixer;
        const Soundscape sounds(mixer, 1);
        Score score(mixer, sounds.ids());
        std::vector<float> track;
        constexpr int kChunk = engine::kSampleRate / 30;
        const auto seconds = static_cast<float>(args.number("--seconds", 17));
        for (float t = 0; t < seconds + 1.5f; t += 1 / 30.0f) {
            score.update(t < seconds ? which : Tableau::Count, t, 1 / 30.0f, t > seconds - 1.9f);
            track.resize(track.size() + kChunk * 2);
            mixer.mix(track.data() + track.size() - kChunk * 2, kChunk);
        }
        if (!engine::saveWav(args.text("--wav"), track)) SDL_Log("cannot write %s", args.text("--wav").c_str());
    }
    DrawList list;
    const int frames = std::max(1, static_cast<int>(args.number("--frames", 1)));
    const std::string file = args.text("--shot");
    for (int i = 0; i < frames; ++i) {
        const float dt = frames > 1 ? 1 / 30.0f : 0;
        show.advance(dt);
        show.build(size, dt, list);
        ui.begin(size, static_cast<float>(size.y) / 1080);
        hud.onRock = show.onRock();
        if (args.has("--title") || hud.atEnd()) hud.draw(ui, world, cam);
        show.draw(ui, size);
        char tail[16];
        SDL_snprintf(tail, sizeof tail, "-%03d.png", i);
        renderer.draw(list, ui, size, frames > 1 ? file.substr(0, file.rfind(".png")) + tail : file);
    }
    return 0;
}

constexpr const char* kSayNames[kSays] = {"chosen", "yes", "fight", "enough", "sore", "cold", "sleepy", "chat"};

int recite(const Args& args) {              // everything there is to say
    engine::Mixer mixer;
    const Voices voices = buildVoices(mixer);
    std::vector<float> track;
    const auto run = [&](float seconds) {
        const int n = static_cast<int>(seconds * engine::kSampleRate);
        track.resize(track.size() + static_cast<size_t>(n) * 2);
        mixer.mix(track.data() + track.size() - static_cast<size_t>(n) * 2, n);
    };
    mixer.setVolume(1), run(0.5f);
    for (const auto& throat : voices)
        for (int s = 0; s < kSays; ++s)
            for (size_t i = 0; i < throat[static_cast<size_t>(s)].size(); ++i) mixer.play(throat[static_cast<size_t>(s)][i], {.gain = 0.7f, .echo = 0.10f}), run(lasts(phraseOf(static_cast<Say>(s), static_cast<int>(i))) + 0.35f);
    if (engine::saveWav(args.text("--voices"), track)) return 0;
    SDL_Log("cannot write %s", args.text("--voices").c_str());
    return 1;
}

int studio(const Args& args, uint64_t seed, glm::uvec2 size) {
    if (args.has("--title")) return rehearse(args, seed, size, Tableau::Cave);
    if (args.has("--tableau")) {
        for (int i = 0; i < static_cast<int>(Tableau::Count); ++i)
            if (args.text("--tableau") == nameOf(static_cast<Tableau>(i))) return rehearse(args, seed, size, static_cast<Tableau>(i));
        SDL_Log("no such tableau: %s", args.text("--tableau").c_str());
        return 2;
    }
    engine::Gpu gpu(nullptr, false);
    std::optional<sim::Saved> saved;
    if (args.has("--load")) {
        saved = sim::readSave(args.text("--load"));
        if (!saved) { SDL_Log("cannot read %s", args.text("--load").c_str()); return 2; }
    }
    sim::World world = saved ? std::move(saved->world) : sim::World(seed, landOf(args), args.has("--gentle"), std::clamp(static_cast<int>(args.number("--north", 0)), 0, sim::kFarthest));
    const glm::vec2 frame = args.pair("--frame", ',', {1.6f, 0.8f});
    const double nearest = args.has("--portrait") ? frame.x : std::min(args.number("--zoom", Camera{}.height), args.number("--glide", 1e9));
    const Models models = buildModels(size.y / nearest > kPortraitPixels ? Fine::All : args.has("--no-hud") ? Fine::None : Fine::Busts);
    Scene scene(world, models);
    Renderer renderer(gpu, world, models);
    engine::Ui ui(gpu);
    Hud hud(1);
    Likeness likeness(models);
    hud.faceOf = [&](sim::Id who) { return likeness.faceOf(who); };
    sim::Bot one(1), two(2);
    engine::Mixer mixer;
    std::optional<Soundscape> sounds;
    Camera cam;
    cam.screen = size;
    if (saved) two.remember(saved->rival);
    auto step = [&] {
        if (!saved || args.has("--both")) one.think(world);
        two.think(world);
        world.tick();
        scene.onEvents(world);
        hud.onTick(world);
        if (sounds) sounds->onEvents(world, cam);
        if (args.has("--diary"))
            for (const sim::Event& e : world.events()) {
                using E = sim::Event;
                const char* what = e.kind == E::Launch ? "throws" : e.kind == E::Hit ? "hits" : e.kind == E::Clash ? "clash" : e.kind == E::Downed ? "falls" : e.kind == E::Death ? "dies" : e.kind == E::Impaled ? "spitted" :
                                   e.kind == E::Tale ? "tells" : e.kind == E::Gave ? "gives" : e.kind == E::Broke ? "runs" : e.kind == E::FishCaught ? "fish" : nullptr;
                if (what) SDL_Log("tick %u %s %s at %.1f,%.1f", world.now(), what, sim::def(e.type).name, static_cast<double>(e.at.x.toFloat()), static_cast<double>(e.at.y.toFloat()));
            }
        world.clearEvents();
    };
    for (int i = 0; i < static_cast<int>(args.number("--ticks", 0)); ++i) step();
    if (args.has("--diary")) return 0;

    if (args.has("--wav")) sounds.emplace(mixer, 1);
    cam.height = static_cast<float>(args.number("--zoom", Camera{}.height));
    cam.target = campOf(world, 1);
    const std::string kind = args.text("--focus");
    sim::Id star;
    if (args.has("--focus") || args.has("--work")) {
        const glm::vec2 home = args.pair("--look", ',', campOf(world, 1));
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
        if (args.has("--select-tribe")) {
            std::vector<sim::Id> all;
            for (const sim::Entity& e : world.entities()) if (e.owner == 1 && sim::isHuman(e.type)) all.push_back(e.id);
            hud.select(all);
        }
        star = best->id;
    }
    if (!args.has("--follow")) cam.target = args.pair("--look", ',', cam.target);

    if (args.has("--elders")) hud.showElders();
    if (args.has("--wall")) hud.showWall();
    if (args.has("--kin")) hud.showKin(static_cast<int>(args.number("--kin", 0)));
    ViewState view = hud.view();
    view.revealAll = args.has("--reveal");
    view.lineUp = static_cast<int>(args.number("--lineup", 0));
    view.lineUpOnly = static_cast<int>(args.number("--only", -1));
    view.lineUpWork = static_cast<int>(args.number("--acts", 0));
    view.wardrobe = static_cast<int>(args.number("--wardrobe", -1));
    view.facing = glm::radians(static_cast<float>(args.number("--facing", 0)));
    for (int i = 1; i < static_cast<int>(sim::Type::Count); ++i)
        if (args.has("--carry") && sim::def(static_cast<sim::Type>(i)).name == args.text("--carry")) view.load = static_cast<sim::Type>(i);
    if (args.has("--strip"))
        for (int i = 0; i < static_cast<int>(std::size(kActNames)); ++i) if (args.text("--strip") == kActNames[i]) view.strip = i;
    if (args.has("--alone")) view.alone = star;
    view.model = static_cast<int>(args.number("--model", -1));
    if (view.model >= static_cast<int>(M::Count)) { SDL_Log("there are only %d shapes", static_cast<int>(M::Count)); return 2; }
    if (view.model >= 0) view.alone = {~0u};
    if (args.has("--portrait")) {
        const glm::vec2 turn = args.pair("--portrait", ',', {45, 8});
        view.portrait = {glm::radians(turn.x), glm::radians(turn.y), frame.x, frame.y};
    }
    const int frames = std::max(1, static_cast<int>(args.number("--frames", 1)));
    const std::string file = args.text("--shot");
    DrawList list;
    if (args.has("--do")) {
        cam.lift = scene.level(world, cam.target);
        scene.build(world, cam, view, 1, 0.05f, list);
        play(args.text("--do"), hud, world, scene, cam, step, [&] { ui.begin(cam.screen, cam.screen.y / 1080), hud.draw(ui, world, cam); });
        view = hud.view();
        view.revealAll = args.has("--reveal");
    }
    if (!saved) for (int i = 0; i < 140; ++i) scene.build(world, cam, view, 1, 0.05f, list);  // smoke takes a while to rise; the world waits
    for (int i = 0; i < (saved ? 2 : 40); ++i) { step(); scene.build(world, cam, view, 1, 0.05f, list); }
    for (int i = 0; i < 30; ++i) renderer.updateMaps(world, 1, view.revealAll);
    if (args.has("--likeness")) {           // nothing but somebody's portrait
        int who = static_cast<int>(args.number("--likeness", 0));
        const bool each = args.has("--each");
        likeness.turned = glm::radians(static_cast<float>(args.number("--facing", 0)));
        const std::string as = args.text("--as");
        likeness.disguise = [&](sim::Entity& e) {
            if (!sim::isHuman(e.type)) return;
            e.seed = static_cast<uint32_t>(who / 8 + 1) * 100 + static_cast<uint32_t>(who % 8) * 7 + 1;
            e.type = who % 8 < 4 ? sim::Type::Hunter : sim::Type::Gatherer;
            e.grownAt = who % 8 == 5 ? world.now() + 9999 : 0;
            e.name = static_cast<decltype(e.name)>(who % 4 == 3 || who % 8 == 6 ? 1 : 0);
            e.task = as == "asleep" ? sim::Task::Rest : as == "down" ? sim::Task::Down : as == "grieving" ? sim::Task::Mourn : sim::Task::Idle;
            e.within = as == "asleep" ? star : sim::Id{};
            e.hp = sim::def(e.type).hp * (as == "hurt" ? 2 : 10) / 10, e.warmth = as == "cold" ? 200 : sim::kWarm, e.sick = as == "sick" ? 100 : 0;
            e.owner = args.has("--blue") ? 2 : 1;
        };
        for (int i = 0; i < frames; ++i) {
            view.orderAge = as == "talking" ? static_cast<float>(i) / static_cast<float>(frames) * 1.5f + 0.05f : 99.0f, view.orderHostile = args.has("--hostile");
            const std::vector<sim::Id> none;
            if (each && i) ++who;
            for (int s = 0; s < kSays; ++s)
                if (args.text("--say") == kSayNames[s]) view.words = {star.v, static_cast<Say>(s), static_cast<int>(args.number("--line", 0)), 1, args.has("--film") ? static_cast<float>(i) / 30 : 0.15f};
            for (int k = !i || each ? 40 : args.has("--film") ? 1 : 6; k > 0; --k) likeness.paint(world, scene, list, view, star, size, none, 1, static_cast<float>(args.number("--speed", 1)) / (args.has("--film") && i ? 30.0f : 12.0f));
            ui.begin(size, static_cast<float>(size.y) / 226);
            ui.likeness({0, 0}, size, -1, glm::ivec2(size));
            char tail[16];
            SDL_snprintf(tail, sizeof tail, "-%03d.png", i);
            renderer.draw(list, ui, size, frames > 1 ? file.substr(0, file.rfind(".png")) + tail : file, likeness.sittings());
        }
        return 0;
    }
    const bool film = args.has("--film");
    if (args.has("--talk")) {               // sent a few steps towards whoever looks
        const glm::vec2 to = cam.target + glm::vec2(2.6f, 0.4f);
        view.orderAt = {to.x, std::max(scene.height(world, to), 0.0f), to.y}, view.orderHostile = args.has("--hostile");
    }
    std::vector<float> track;
    cam.lift = scene.level(world, cam.target);
    double filmTime = 0;
    const float zoomFrom = cam.height, zoomTo = static_cast<float>(args.number("--glide", cam.height));
    const glm::vec2 from = cam.target, to = args.pair("--pan", ',', cam.target);
    const double speed = args.number("--speed", 1);
    glm::vec2 was = cam.target, is = was;
    for (int i = 0; i < frames; ++i) {
        float alpha = 1;
        if (film) {
            const float t = glm::smoothstep(0.0f, 1.0f, static_cast<float>(i) / static_cast<float>(std::max(1, frames - 1)));
            cam.height = zoomFrom * std::pow(zoomTo / zoomFrom, t);
            filmTime += speed / 30;
            for (; filmTime >= 0.05; filmTime -= 0.05) {
                step();
                was = is;
                if (const sim::Entity* e = world.find(star)) is = {e->pos.x.toFloat(), e->pos.y.toFloat()};
            }
            alpha = static_cast<float>(filmTime / 0.05);
            if (!args.has("--follow")) cam.target = glm::mix(from, to, t);
            else {  // the middle of the picture is where the ground would be at height zero, so look past what stands higher
                const glm::vec2 at = glm::mix(was, is, alpha);
                const glm::vec3 seen = cam.atHeight(glm::vec2(cam.screen) * 0.5f, scene.height(world, at) + (cam.height < 6 ? 0.65f : 0.0f));
                const glm::vec2 want = at + cam.target - glm::vec2(seen.x, seen.z);
                cam.target = i ? glm::mix(cam.target, want, 0.12f) : want;
            }
            scene.build(world, cam, view, alpha, static_cast<float>(std::min(speed, 3.0) / 30), list);
        } else if (i) for (int k = 0; k < 2; ++k) { step(); scene.build(world, cam, view, 1, 0.05f, list); }
        if (film && args.has("--prod")) {
            const sim::Entity* e = world.find(star);
            for (const uint32_t what : {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
                if (i % 30 != 15 || !e) break;
                const glm::vec2 spot(e->pos.x.toFloat(), e->pos.y.toFloat()), at = cam.toScreen({spot.x, scene.height(world, spot) + 0.7f, spot.y});
                SDL_Event click{};
                click.type = what;
                if (what == SDL_EVENT_MOUSE_MOTION) click.motion.x = at.x, click.motion.y = at.y, click.motion.xrel = 9;
                else click.button.x = at.x, click.button.y = at.y, click.button.button = SDL_BUTTON_LEFT, click.button.clicks = 1;
                hud.onEvent(click, world, scene, cam);
            }
            hud.update(world, scene, cam, 1 / 30.0f);
            view.words = hud.view().words, view.selected = hud.view().selected;
            if (hud.takeWords()) {
                SDL_Log("%.1f s: %s, line %d", static_cast<double>(i) / 30, kSayNames[static_cast<int>(view.words.say)], view.words.which);
                if (sounds) sounds->speak(world, view.words, view.selected);
            }
        }
        if (sounds) {
            const float dt = film ? 1 / 30.0f : 0.1f;
            sounds->update(world, cam, dt, false);
            const int n = static_cast<int>(dt * engine::kSampleRate + 0.5f);
            track.resize(track.size() + static_cast<size_t>(n) * 2);
            mixer.mix(track.data() + track.size() - static_cast<size_t>(n) * 2, n);
        }
        if (const sim::Entity* e = args.has("--steps") ? world.find(star) : nullptr) {
            const Person* who = nullptr;
            const glm::vec3 at(e->pos.x.toFloat(), 0, e->pos.y.toFloat());
            for (const Person& p : list.people)
                if (const auto far = [&](const Person& q) { return glm::length(glm::vec2(q.origin.x - at.x, q.origin.z - at.z)); }; !who || far(p) < far(*who)) who = &p;
            if (who) {
                std::string line = "step";
                for (const glm::vec3 p : {glm::vec3(who->origin), moved(*who, FootR, glm::vec3(-0.085f, 0, -0.03f)), moved(*who, ToeR, glm::vec3(-0.085f, 0, 0.075f)), moved(*who, FootL, glm::vec3(0.085f, 0, -0.03f)), moved(*who, ToeL, glm::vec3(0.085f, 0, 0.075f))}) {
                    char text[64];
                    SDL_snprintf(text, sizeof text, " %.4f %.4f %.4f", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
                    line += text;
                }
                SDL_Log("%s", line.c_str());
            }
        }
        if (args.has("--blind")) continue;
        cam.lift += (scene.level(world, cam.target) - cam.lift) * 0.12f;
        renderer.updateMaps(world, 1, view.revealAll);
        view.orderAge = args.has("--talk") ? static_cast<float>(i) * 0.05f + 0.2f : 99.0f;
        if (!film) scene.build(world, cam, view, 1, 0, list);
        ui.begin(cam.screen, cam.screen.y / 1080);
        if (!args.has("--no-hud")) {
            const Hud::Sitter who = hud.sitter(world, ui.scale());
            const std::vector<sim::Id> faces = hud.faces(world);
            likeness.haste = i ? 1 : 64;                                            // in a single picture everybody has a face already
            for (int k = i ? 1 : 24; k > 0; --k) likeness.paint(world, scene, list, view, who.who, who.size, faces, 1, film && i ? 1 / 30.0f : 0.1f);
            hud.draw(ui, world, cam);
        }
        std::string name = file;
        if (frames > 1) {
            char tail[16];
            SDL_snprintf(tail, sizeof tail, "-%03d.png", i);
            name = file.substr(0, file.rfind(".png")) + tail;
        }
        renderer.draw(list, ui, size, name, likeness.sittings());
    }
    if (sounds && !engine::saveWav(args.text("--wav"), track)) SDL_Log("cannot write %s", args.text("--wav").c_str());
    SDL_Log("%s: day %d, tick %u, %d degrees", file.c_str(), world.day(), world.now(), world.temperature());
    return 0;
}

// The saves: the one the player asks for, the one kept on leaving, and the last three mornings: the newest
// may already be the morning of the day on which all went wrong.
struct Shelf {
    static constexpr int kMornings = 3;
    std::filesystem::path base, asked, left, record, settings;
    std::vector<std::string> labels;            // of the mornings, newest first
    Shelf() {
        char* dir = SDL_GetPrefPath("", "ensemble");
        base = dir ? std::filesystem::path(reinterpret_cast<const char8_t*>(dir)) : std::filesystem::path(".");
        SDL_free(dir);
        asked = base / "valley.save";
        left = base / "left.save";
        record = base / "last.match";
        settings = base / "settings";
        for (int i = 0; i < kMornings; ++i)
            if (const auto s = sim::readSave(morning(i))) labels.push_back(label(s->world));
            else break;
    }
    // What the player has chosen for good. Words in a file, so that it can be read and mended by hand.
    static constexpr const char* kWheel[] = {"guess", "slide", "zoom"};
    struct Choices {
        Hud::Wheel wheel = Hud::Wheel::Guess;
        bool scenes = true, gentle = false;
        bool operator==(const Choices&) const = default;
    };
    Choices choices() const {
        Choices c;
        std::ifstream file(settings);
        for (std::string key, word; file >> key >> word;) {
            for (int i = 0; i < 3; ++i) if (key == "wheel" && word == kWheel[i]) c.wheel = static_cast<Hud::Wheel>(i);
            if (key == "scenes") c.scenes = word != "off";
            if (key == "winters") c.gentle = word == "gentle";
        }
        return c;
    }
    void keep(const Choices& c) const { std::ofstream(settings) << "wheel " << kWheel[static_cast<int>(c.wheel)] << "\nscenes " << (c.scenes ? "on" : "off") << "\nwinters " << (c.gentle ? "gentle" : "hard") << '\n'; }
    std::filesystem::path morning(int i) const { return base / ("morning-" + std::to_string(i + 1) + ".save"); }
    static std::string label(const sim::World& w) {
        const bool crossing = w.map().kind == sim::Land::Crossing;
        return "Morning " + std::to_string(w.day() - (crossing ? 1 : 0)) + ", " + std::to_string(w.player(1).pop) + " alive";
    }
    // A new game does not push out the old one's mornings until it has some of its own.
    template <class Keep> void dawn(const sim::World& w, Keep&& keep) {
        std::error_code e;
        const std::filesystem::path fresh = base / "morning-new.save";
        if (!keep(fresh)) return;
        for (int i = kMornings - 1; i > 0; --i) std::filesystem::rename(morning(i - 1), morning(i), e);
        std::filesystem::rename(fresh, morning(0), e);
        labels.insert(labels.begin(), label(w));
        if (labels.size() > kMornings) labels.pop_back();
    }
    // The newest first, or the player's own first.
    std::vector<std::filesystem::path> order(bool newest) const {
        std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> all;
        for (const auto& file : {asked, left, morning(0), morning(1), morning(2)}) {
            std::error_code e;
            if (const auto when = std::filesystem::last_write_time(file, e); !e) all.emplace_back(when, file);
        }
        std::stable_sort(all.begin(), all.end(), [&](const auto& a, const auto& b) {
            if (!newest && (a.second == asked) != (b.second == asked)) return a.second == asked;
            return a.first > b.first;
        });
        std::vector<std::filesystem::path> out;
        for (auto& [when, file] : all) out.push_back(file);
        return out;
    }
};

// Whether a window on any of the screens could show people larger than the middle figures are good for.
bool wantsPortraits() {
    int n = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&n);
    bool out = false;
    for (int i = 0; i < n; ++i)
        if (const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(ids[i])) out |= static_cast<float>(m->h) * m->pixel_density / Camera::kNear > kPortraitPixels;
    SDL_free(ids);
    return out;
}

// Where the player was looking, and which of the great moments have been.
std::vector<uint8_t> packView(const Camera& cam, uint16_t seen) {
    std::vector<uint8_t> out;
    for (float f : {cam.target.x, cam.target.y, cam.height}) {
        const auto v = static_cast<uint32_t>(f * 1000);
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
    }
    for (int i = 0; i < 2; ++i) out.push_back(static_cast<uint8_t>(seen >> (8 * i)));
    return out;
}
void unpackView(const std::vector<uint8_t>& in, Camera& cam) {
    if (in.size() < 12) return;
    auto number = [&](size_t at) { return static_cast<float>(uint32_t{in[at]} | uint32_t{in[at + 1]} << 8 | uint32_t{in[at + 2]} << 16 | uint32_t{in[at + 3]} << 24) / 1000; };
    cam.target = glm::clamp(glm::vec2(number(0), number(4)), 0.0f, 128.0f);
    cam.height = glm::clamp(number(8), Camera::kNear, Camera::kFar);
}

int showPointers(const Args& args) {
    constexpr int kSize = 40, kLarge = 6, kCell = kSize * kLarge, kAll = static_cast<int>(Pointing::Count);
    const int wide = kCell * kAll, high = (kCell + kSize * 2) * 2;
    std::vector<uint8_t> sheet(static_cast<size_t>(wide * high * 4), 255);
    auto put = [&](const std::vector<uint8_t>& from, int size, glm::ivec2 at, int times, glm::vec3 ground) {
        for (int y = 0; y < size * times; ++y)
            for (int x = 0; x < size * times; ++x) {
                const uint8_t* p = &from[static_cast<size_t>((y / times * size + x / times) * 4)];
                for (int i = 0; i < 3; ++i) sheet[static_cast<size_t>(((at.y + y) * wide + at.x + x) * 4 + i)] = static_cast<uint8_t>(glm::mix(ground[i], static_cast<float>(p[i]), static_cast<float>(p[3]) / 255));
            }
    };
    for (int half = 0; half < 2; ++half)
        for (int i = 0; i < kAll; ++i) {
            const glm::vec3 ground = half ? glm::vec3(214, 220, 228) : glm::vec3(28, 34, 30);
            const std::vector<uint8_t> nothing(static_cast<size_t>(kSize * kSize * 4), 0), small = paintPointer(static_cast<Pointing>(i), kSize), large = paintPointer(static_cast<Pointing>(i), kSize * 2);
            const int top = half * high / 2;
            put(large, kSize * 2, {i * kCell, top}, kLarge / 2, ground);
            for (int k = 0; k < kLarge; ++k) put(k == 1 ? small : nothing, kSize, {i * kCell + k * kSize, top + kCell}, 1, ground), put(nothing, kSize, {i * kCell + k * kSize, top + kCell + kSize}, 1, ground);
            put(large, kSize * 2, {i * kCell + kSize * 3, top + kCell}, 1, ground);
        }
    const std::string where = args.text("--pointers");
    if (engine::savePng(where, static_cast<uint32_t>(wide), static_cast<uint32_t>(high), sheet.data())) return 0;
    SDL_Log("cannot write %s", where.c_str());
    return 1;
}

int play(const Args& args, uint64_t seed, glm::uvec2 size) {
    SDL_Window* window = SDL_CreateWindow("Ensemble", static_cast<int>(size.x), static_cast<int>(size.y),
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) engine::fail("Could not open a window.");
    {
        engine::Gpu gpu(window, !args.has("--no-vsync"));
        const Models models = buildModels(engine::kBrowser ? Fine::Heads : wantsPortraits() ? Fine::All : Fine::Busts);      // one thread in a browser: more than the heads would take too long
        engine::Ui ui(gpu);
        engine::Mixer mixer;
        Soundscape sounds(mixer, 1);
        Score score(mixer, sounds.ids());
        std::optional<engine::Speakers> speakers;
        if (!args.has("--no-sound")) speakers.emplace(mixer);
        Shelf shelf;
        const double tick = 1.0 / sim::kTicksPerSecond;
        const uint32_t stopAfter = static_cast<uint32_t>(args.number("--quit-after", 0));  // for automated runs
        const bool keeps = !stopAfter && !args.has("--exhibit");      // one visitor's valley is not the next one's

        std::optional<sim::Saved> next;
        if (args.has("--load")) {
            next = sim::readSave(args.text("--load"));
            if (!next) SDL_Log("cannot read %s", args.text("--load").c_str());
        }
        Exhibit exhibit{.on = args.has("--exhibit"), .patience = args.text("--exhibit").empty() ? 40 : static_cast<float>(args.number("--exhibit", 40))};
        if (exhibit.on) SDL_SetWindowFullscreen(window, true);
        bool title = !next && !args.has("--seed") && !stopAfter, sound = true, leave = false;
        sim::Land land = landOf(args);
        Shelf::Choices choices = shelf.choices();
        Show show(models);
        Pointer pointer;
        const bool scenes = !stopAfter || args.has("--scenes");
        bool introduce = false;             // a new valley deserves a first look
        bool moved = false;                 // the tribe has gone on to the next land

        while (!leave) {  // one turn of this loop is one valley
            const bool resumed = next.has_value();
            sim::World world = next ? std::move(next->world) : sim::World(seed, land, choices.gentle, land == sim::Land::Valley ? std::clamp(static_cast<int>(args.number("--north", 0)), 0, sim::kFarthest) : 0);
            land = world.map().kind;
            sim::Journal journal(world);  // everything that happens, to be played back when something looks wrong
            world.record(&journal);
            Scene scene(world, models);
            Renderer renderer(gpu, world, models);
            Likeness likeness(models);
            Hud hud(1);
            hud.faceOf = [&](sim::Id who) { return likeness.faceOf(who); };
            hud.sound = sound;
            hud.wheel = choices.wheel, hud.scenes = choices.scenes, hud.gentle = choices.gentle;
            sim::Bot rival(2);
            Camera cam;
            cam.target = campOf(world, 1);
            const auto kept = [&](size_t i) { return next && next->extra.size() > i ? next->extra[i] : 0; };       // older saves have only the first byte
            show.newGame(static_cast<uint16_t>(kept(12) | kept(13) << 8), world.north());
            if (next) {
                rival.remember(next->rival);
                if (!moved) unpackView(next->extra, cam), hud.note(world, "Everything is as you left it");
                next.reset();
            }
            hud.mornings = shelf.labels;
            if (moved) {                        // the first thing said in the new land, behind a picture of the way there
                hud.onTick(world), sounds.onEvents(world, cam);
                world.clearEvents();
                if (hud.scenes && scenes) show.begin(Tableau::North, false, true);
            }
            if (title) hud.showTitle(!shelf.order(true).empty());
            else if (!resumed && !moved && !stopAfter && (introduce || land == sim::Land::Crossing)) {
                if (land == sim::Land::Valley && hud.scenes && scenes) show.begin(Tableau::Morning, false, true);
                hud.showElders();                           // when the curtain has fallen
            }
            introduce = moved = false;
            bool begun = !title, over = false, home = false;
            Hud::Wish wish = Hud::Wish::None;
            DrawList list;
            double owed = 0, mapsAge = 1;
            Uint64 last = SDL_GetPerformanceCounter();
            auto keep = [&](const std::filesystem::path& where) { return sim::writeSave(where, world, rival.memory(), packView(cam, show.seen)); };

            // A valley only looked at behind the title is not worth keeping.
            auto keepLeft = [&] { if (keeps && begun && (world.now() > 200 || resumed) && world.player(1).alive) keep(shelf.left); };

            while (!over) {
                engine::nextFrame();
                engine::playing(keeps && begun);
                const Uint64 now = SDL_GetPerformanceCounter();
                const double dt = std::min(static_cast<double>(now - last) / static_cast<double>(SDL_GetPerformanceFrequency()), 0.1);
                last = now;
                int w = 0, h = 0;
                SDL_GetWindowSizeInPixels(window, &w, &h);
                cam.screen = {std::max(w, 1), std::max(h, 1)};

                bool hidden = false;
                for (SDL_Event e; SDL_PollEvent(&e);) {
                    const bool enough = (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                    if (enough || e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_WHEEL) exhibit.touched(show, hud.onTitle());
                    if (enough || e.type == SDL_EVENT_MOUSE_WHEEL || e.type == SDL_EVENT_MOUSE_BUTTON_UP) show.busy();
                    if (!show.speaking()) hud.onEvent(e, world, scene, cam);
                    else if (enough) show.skip();
                    else if (e.type != SDL_EVENT_KEY_DOWN && e.type != SDL_EVENT_MOUSE_WHEEL) hud.onEvent(e, world, scene, cam);
                    hidden |= engine::kBrowser && e.type == SDL_EVENT_WINDOW_HIDDEN;
                }
                if (hidden) keepLeft();                     // the page may be closing
                hud.update(world, scene, cam, static_cast<float>(dt));
                pointer.show(show.on() ? Pointing::Plain : hud.pointing(world));
                cam.lift += (scene.level(world, cam.target) - cam.lift) * std::min(1.0f, static_cast<float>(dt) * 5);
                begun |= !hud.onTitle();
                mixer.setVolume(hud.sound && !hidden ? 0.8f : 0.0f);
                if (const Shelf::Choices c{hud.wheel, hud.scenes, hud.gentle}; c != choices) shelf.keep(choices = c);
                show.wanted = hud.scenes && scenes;

                owed += hud.paused || show.on() ? 0 : dt * hud.pace();
                const bool told = obey(world, hud);
                const Hud::Tap tap = hud.takeTap();
                if (hud.takeWords()) sounds.speak(world, hud.view().words, hud.view().selected);
                else if (tap == Hud::Tap::Refused) sounds.refuse();
                else if (told || tap == Hud::Tap::Light) sounds.tap();
                for (int n = 0; owed >= tick; owed -= tick) {
                    if (++n > 14) { owed = 0; break; }  // slow machine: slow the game down rather than spiral
                    rival.think(world);
                    const int north = world.north();
                    world.tick();
                    if (world.north() != north) {       // another land: everything that looks at it begins anew
                        next = sim::Saved{std::move(world), {}, packView(cam, show.seen)};
                        over = moved = true;
                        break;
                    }
                    scene.onEvents(world);
                    hud.onTick(world);
                    show.onEvents(world, 1);
                    sounds.onEvents(world, cam);
                    world.clearEvents();
                    if (keeps && begun && world.now() % 1200 == 0) {
                        journal.write(shelf.record);
                        if (engine::kBrowser) keepLeft();
                    }
                    if (keeps && world.dayTick() == sim::kDayTicks * 24 / 100 && world.player(1).alive) {
                        shelf.dawn(world, keep);
                        hud.mornings = shelf.labels;
                    }
                }
                if (moved) break;
                if ((mapsAge += dt) > 0.05) {
                    renderer.updateMaps(world, 1, hud.view().revealAll);
                    mapsAge = 0;
                }

                // --- what is on the stage
                if (hud.onTitle() && !show.on()) show.title();
                if (!hud.onTitle() && show.onTitle() && wish == Hud::Wish::None) {     // the valley that waited behind the title
                    if (show.wanted) show.begin(Tableau::Morning);
                    else show.leave();
                    hud.showElders();       // when the curtain has fallen, as in every new valley
                }
                if (show.stays() && !hud.atEnd()) show.leave();
                if (exhibit.update(show, hud.onTitle(), static_cast<float>(dt))) over = home = true, land = sim::Land::Valley, seed = SDL_GetPerformanceCounter();
                show.consider(world, 1, hud.deciding());
                show.advance(static_cast<float>(dt));
                if (show.covers()) sounds.silence();
                else sounds.update(world, cam, static_cast<float>(dt), hud.paused || show.on());
                score.update(show.showing(), show.since(), static_cast<float>(dt), show.ending());
                hud.hush = show.speaking(), hud.onStage = show.stays(), hud.onRock = show.onRock();

                const bool still = hud.paused || show.on();
                if (show.covers()) show.build(cam.screen, static_cast<float>(dt), list);
                else scene.build(world, cam, hud.view(), static_cast<float>(owed / tick), still ? 0 : static_cast<float>(dt) * static_cast<float>(std::min(hud.pace(), 4)), list);
                ui.begin(cam.screen, std::max(cam.screen.y / 1080, 0.6f));
                const Hud::Sitter who = hud.sitter(world, ui.scale());
                likeness.paint(world, scene, list, hud.view(), who.who, who.size, hud.faces(world), 1, static_cast<float>(dt));        // they are alive even while the valley holds its breath
                if (!show.covers() || show.onTitle() || !show.speaking()) hud.draw(ui, world, cam);
                show.draw(ui, cam.screen);
                if (const float dark = 1 - (show.covers() ? show.light() : show.house()); dark > 0 && (!show.covers() || show.onTitle() || show.stays())) ui.rect({0, 0}, cam.screen, {0, 0, 0, dark});
                renderer.draw(list, ui, {}, {}, likeness.sittings());

                if (const Hud::Wish asked = hud.takeWish(); asked != Hud::Wish::None) {
                    wish = asked;
                    if (wish != Hud::Wish::Save) show.leave();
                }
                const Hud::Wish granted = show.covers() ? Hud::Wish::None : std::exchange(wish, Hud::Wish::None);      // first the curtain
                const bool newest = granted == Hud::Wish::Continue;
                switch (granted) {
                    case Hud::Wish::None: break;
                    case Hud::Wish::Save: hud.note(world, world.player(1).alive && keep(shelf.asked) ? "Saved" : "It could not be saved"); break;
                    case Hud::Wish::Load:
                    case Hud::Wish::Continue:
                        for (const auto& file : shelf.order(newest))
                            if (!next) next = sim::readSave(file);
                        if (next) over = true;
                        else hud.note(world, "There is no saved valley");
                        break;
                    case Hud::Wish::Morning:
                        next = sim::readSave(shelf.morning(static_cast<int>(hud.morning)));
                        if (next) over = true;
                        else hud.note(world, "That morning cannot be read");
                        break;
                    case Hud::Wish::NewValley: case Hud::Wish::Crossing: case Hud::Wish::Again:
                        if (granted == Hud::Wish::NewValley) land = sim::Land::Valley, introduce = true;
                        if (granted == Hud::Wish::Crossing) land = sim::Land::Crossing;
                        seed = SDL_GetPerformanceCounter();
                        over = true;
                        break;
                }
                if (hud.quit || (stopAfter && world.now() >= stopAfter)) over = leave = true;
            }
            if (keeps && begun) journal.upTo(moved ? next->world : world), journal.write(shelf.record);      // if they have gone on, the world is in `next`
            if (!next) keepLeft();
            sound = hud.sound;
            title = home;
        }
        engine::playing(false);
    }
    SDL_DestroyWindow(window);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const Args args(argc, argv);
    if (args.has("--help")) { SDL_Log("%s", kHelp); return 0; }
    SDL_SetAppMetadata("Ensemble", sim::kVersion, "ensemble.rts");
    const uint64_t seed = args.has("--seed") ? static_cast<uint64_t>(args.number("--seed", 1)) : args.has("--shot") ? 1 : SDL_GetPerformanceCounter();
    const glm::vec2 s = args.pair("--size", 'x', {1600, 900});
    if (args.has("--voices")) return recite(args);
    if (args.has("--pointers")) return showPointers(args);
    if (args.has("--shot") && !SDL_getenv("SDL_VIDEODRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen,x11,wayland,cocoa,windows");
    SDL_SetHint(SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) engine::fail("SDL could not start.");
    const int code = args.has("--shot") ? studio(args, seed, glm::uvec2(s)) : play(args, seed, glm::uvec2(s));
    SDL_Quit();
    return code;
}
