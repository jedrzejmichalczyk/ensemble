// Saved games have to outlive the game that wrote them.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include "sim/archive.h"
#include "sim/journal.h"
#include "sim/savefile.h"
#include "sim/version.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

// The same things as an old game knew them and as a new one does.
namespace old {
enum class Beast : uint8_t { None, Deer, Auroch, Wolf, Count };
struct Den { int depth = 0; Beast who{}; };
struct Camp {
    int16_t people = 0;
    bool lit = false;
    Beast near{}, far{}, ate{};
    std::vector<Den> dens;
    std::string name;
    std::optional<Den> best;
    std::array<int, static_cast<size_t>(Beast::Count)> killed{};
    std::vector<std::vector<int>> gone;
    int shrunk[3] = {};
    int last = 0;
};
template <class A> void io(A& a, Den& v) { SAVED(a, v, v.depth, v.who); }
template <class A> void io(A& a, Camp& v) { SAVED(a, v, v.people, v.lit, v.near, v.far, v.ate, v.dens, v.name, v.best, sim::by<Beast>(v.killed), v.gone, v.shrunk, v.last); }
}  // namespace old
namespace now {
enum class Beast : uint8_t { None, Mammoth, Wolf, Stag, Count };          // one is new and first, one is gone, one has another name
struct Den { Beast who{}; int smell = 7, depth = 0; };
struct Camp {
    int last = 0;
    int64_t people = 0;
    int fresh = 42;
    Beast near{}, far{}, ate{};
    std::string title;                                                    // was `name`
    std::vector<Den> dens;
    std::optional<Den> best;
    std::array<int, static_cast<size_t>(Beast::Count)> killed{};
    int shrunk[2] = {5, 5};
    std::string lit = "yes";                                              // the same name for something else
};
template <class A> void io(A& a, Den& v) { SAVED(a, v, v.who, v.smell, v.depth); }
template <class A> void io(A& a, Camp& v) { SAVED(a, v, v.last, v.people, v.fresh, v.near, v.far, v.ate, v.title, v.dens, v.best, sim::by<Beast>(v.killed), v.shrunk, v.lit); }
}  // namespace now

static void namesHoldThingsTogether() {
    old::Camp was{.people = -12, .lit = true, .near = old::Beast::Wolf, .far = old::Beast::Deer, .ate = old::Beast::Auroch, .dens = {{3, old::Beast::Wolf}, {4, old::Beast::Count}}, .name = "Under the rock", .best = old::Den{9, old::Beast::Deer}, .killed = {0, 11, 22, 33}, .gone = {{1, 2}, {}, {3}}, .shrunk = {1, 2, 3}, .last = 77};
    sim::Writer w;
    io(w, was);
    const std::vector<uint8_t> file = sim::sealed(1, w);
    const std::optional<sim::Opened> in = sim::opened(1, file);
    CHECK(in.has_value());
    CHECK(!sim::opened(2, file));
    if (!in) return;
    const sim::Renamed renamed[] = {{"", "old::Beast", "now::Beast"}, {"", "old::Den", "now::Den"}, {"", "old::Camp", "now::Camp"}, {"now::Camp", "name", "title"}, {"now::Beast", "Deer", "Stag"}};
    now::Camp is;
    sim::Reader r(in->rest, in->shapes, renamed);
    r.begin(is);
    CHECK(r.atEnd());
    CHECK(is.people == -12 && is.last == 77 && is.fresh == 42 && is.title == "Under the rock" && is.lit == "yes");
    CHECK(is.near == now::Beast::Wolf && is.far == now::Beast::Stag && is.ate == now::Beast::None && r.lost);
    CHECK(is.dens.size() == 2 && is.dens[0].depth == 3 && is.dens[0].who == now::Beast::Wolf && is.dens[0].smell == 7 && is.dens[1].depth == 4 && is.dens[1].who == now::Beast::Count);
    CHECK(is.best && is.best->depth == 9 && is.best->who == now::Beast::Stag);
    CHECK((is.killed == std::array{0, 0, 33, 11}));
    CHECK(is.shrunk[0] == 1 && is.shrunk[1] == 2);
    // Cut off anywhere it is noticed.
    for (size_t n = 0; n < file.size(); ++n) CHECK(!sim::opened(1, std::span(file).first(n)));
    for (size_t n = 0; n < in->rest.size(); ++n) {
        now::Camp half;
        sim::Reader short_(in->rest.first(n), in->shapes, renamed);
        short_.begin(half);
        CHECK(!short_.atEnd() || !short_.ok);
    }
}

// Whatever older versions have written, kept in tests/saves: at least one game of every release. They load, and life goes on in them.
static void oldGamesLoad() {
    int n = 0;
    for (const auto& file : std::filesystem::directory_iterator(TESTS_DIR "/saves")) {
        if (file.path().extension() != ".save") continue;
        ++n;
        std::printf("  %s\n", file.path().filename().string().c_str());
        std::optional<sim::Saved> s = sim::readSave(file.path());
        CHECK(s.has_value());
        if (!s) continue;
        sim::World& w = s->world;
        const int people = w.player(1).pop;
        CHECK(people > 4 && w.now() > 1000 && w.player(1).lives.size() >= static_cast<size_t>(people));
        sim::Bot one(1), two(2);
        two.remember(s->rival);
        for (int i = 0; i < 1500; ++i) { one.think(w); two.think(w); w.tick(); w.clearEvents(); }
        CHECK(w.player(1).alive && w.player(1).pop >= people - 3);
        if (w.map().kind == sim::Land::Valley && !w.north()) {             // from before there was a stone, a tree or a spring to meet at: it is found there the next time
            CHECK(!w.nextMeeting());
            for (int i = 0; i < 3 * sim::kDayTicks && !w.nextMeeting(); ++i) { one.think(w); two.think(w); w.tick(); w.clearEvents(); }
            CHECK(w.nextMeeting() && w.soonMeeting() && w.reachable(w.meeting().at, *w.campOf(1)));
        }
        const std::vector<uint8_t> bytes = w.save();                      // and from now on it is one of ours
        const std::optional<sim::World> again = sim::World::load(bytes);
        CHECK(again && again->checksum() == w.checksum() && again->save() == bytes);
    }
    CHECK(n >= 3);
}

static std::vector<uint8_t> resealed(std::vector<uint8_t> bytes) {
    const uint64_t sum = sim::hash(std::span(bytes).first(bytes.size() - 8));
    for (size_t i = 0; i < 8; ++i) bytes[bytes.size() - 8 + i] = static_cast<uint8_t>(sum >> (8 * i));
    return bytes;
}

// A game from a version that did not have this field yet, or had that beast: each in turn gets a name nobody knows.
static void unknownThingsAreSkipped() {
    sim::World w(5, sim::Land::Valley, false, 2);
    sim::Bot one(1);
    for (int i = 0; i < 3000; ++i) { one.think(w); w.tick(); w.clearEvents(); }
    const std::vector<uint8_t> bytes = w.save();
    const size_t length = bytes[8] | static_cast<size_t>(bytes[9]) << 8;
    const std::string text(bytes.begin() + 12, bytes.begin() + 12 + static_cast<std::ptrdiff_t>(length));
    const auto without = [&](size_t at) {                                 // the word that begins there, with its first letter changed
        std::vector<uint8_t> other = bytes;
        other[12 + at] = '_';
        return sim::World::load(resealed(std::move(other)));
    };
    int loaded = 0, refused = 0;
    std::string which;
    size_t line = 0;
    for (size_t end; line < text.size(); line = end + 1) {
        end = text.find('\n', line);
        if (text[line] == '=') continue;
        size_t at = text.find(' ', line);
        const std::string record = text.substr(line, at - line);
        for (bool name = true; at < end; name = !name) {
            const size_t next = std::min(text.find(' ', at + 1), end);
            if (name) {
                std::optional<sim::World> other = without(at + 1);
                if (other) { ++loaded; for (int i = 0; i < 20; ++i) other->tick(); }
                else ++refused, which += ' ' + record + '.' + text.substr(at + 1, next - at - 1);
            }
            at = next;
        }
    }
    std::printf("  without one field: %d times loaded, %d times refused:%s\n", loaded, refused, which.c_str());
    CHECK(loaded > 180 && refused < 12);
    const auto count = [](const sim::World& x, sim::Type t) { return std::count_if(x.entities().begin(), x.entities().end(), [&](const sim::Entity& e) { return e.type == t; }); };
    const size_t types = text.find("\n= Type ");
    CHECK(count(w, sim::Type::Tree) > 100 && types != std::string::npos);
    std::optional<sim::World> bare = without(text.find(" Tree ", types) + 1);     // no trees any more
    CHECK(bare && count(*bare, sim::Type::Tree) == 0 && count(*bare, sim::Type::Gatherer) == count(w, sim::Type::Gatherer));
    if (!bare) return;
    for (const sim::Entity& e : w.entities()) if (e.type == sim::Type::Tree) CHECK(bare->walkable(sim::tileOf(e.pos)));
    for (int i = 0; i < 1500; ++i) { one.think(*bare); bare->tick(); bare->clearEvents(); }
    CHECK(bare->player(1).pop > 0);
}

static void filesKnowTheirVersion() {
    const auto dir = std::filesystem::temp_directory_path();
    const sim::World w(4);
    const sim::Bot::Memory rival{11, 22, 1, 44};
    CHECK(sim::writeSave(dir / "ensemble-version.save", w, rival, {1, 2, 3}));
    const std::optional<sim::Saved> s = sim::readSave(dir / "ensemble-version.save");
    CHECK(s && s->version == sim::kVersion && s->extra == std::vector<uint8_t>({1, 2, 3}) && s->rival.since == 11 && s->rival.raids == 22 && s->rival.stage == 1 && s->rival.place == 44);
    CHECK(s && s->world.checksum() == w.checksum());
    sim::Journal j(w);
    CHECK(j.mine() && j.version == sim::kVersion && std::strlen(sim::kRules) == 12);
    j.rules = "other rules";
    CHECK(j.write(dir / "ensemble-version.match"));
    const std::optional<sim::Journal> read = sim::Journal::read(dir / "ensemble-version.match");
    CHECK(read && !read->mine() && read->rules == "other rules");
    CHECK(!sim::Journal::read(dir / "ensemble-version.save") && !sim::readSave(dir / "ensemble-version.match") && !sim::readSave(dir / "there is no such file"));
    std::filesystem::remove(dir / "ensemble-version.save"), std::filesystem::remove(dir / "ensemble-version.match");
}

int main(int argc, char** argv) {
    const std::pair<const char*, void (*)()> tests[] = {{"names", namesHoldThingsTogether}, {"old", oldGamesLoad}, {"unknown", unknownThingsAreSkipped}, {"version", filesKnowTheirVersion}};
    for (const auto& [name, fn] : tests) {
        if (argc > 1 && std::string(argv[1]) != name) continue;
        std::printf("%s\n", name);
        fn();
    }
    std::printf(failures ? "%d check(s) failed\n" : "all good\n", failures);
    return failures ? 1 : 0;
}
