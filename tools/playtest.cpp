// Ensemble for players without eyes: the real rules, the real rival, the same fog of war, in text.
// Every call loads a saved game, carries out some orders, lets time pass and saves again, so a person or an
// agent can play a whole match from a shell. `balance` plays many matches by itself and counts what happened.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include "leader.h"
#include "serve.h"
#include "text.h"
#include "game/words.h"
#include "sim/journal.h"
#include "sim/savefile.h"
#include "sim/version.h"

using namespace sim;
using namespace text;

namespace {

const char* kHelp = R"(Ensemble playtest

  playtest new GAME [seed] [crossing] [gentle]  start a match, saved in the file GAME; or a journey over the mountains.
  playtest new GAME seed north 1..4 [gentle]    start further north: 58, 66, 72 or 78 degrees
                                    gentle: winter fires eat a fifth less, and people get cold half as fast. until 6: a test that ends with day 6
  playtest GAME "order; order; ..." carry out orders, then report
  playtest orders                   only the orders and what things cost, without a word about how to survive
  playtest serve                    the same game over a pipe, for programs: see tools/serve.h and lab/
  playtest facts MATCH              what happened in a recorded match, in numbers (JSON): last.match of the game, or GAME.match of a playtest
  playtest replay MATCH [tick GAME] play back a recorded match (the game keeps last.match beside its saves) and check
                                    that it goes the same way; or stop at a tick and save that moment as GAME
  playtest north [seeds] [from] [rash]   a computer tribe that goes further north once it is ready for it: how far it
                                    comes. rash: after every winter, ready or not
  playtest balance [seeds] [days] [peaceful|generous]   computer against computer, many matches, statistics
  playtest cross [seeds] [each]     groups led well and badly over the mountains: who arrives, who dies, of what
)";

const char* kOrders = R"(Orders. WHO is a name, #id, several of them with commas, or: all, idle, gatherers, hunters, kids, grown.
  A new order to somebody replaces what they were doing; they do not queue up.
  (hunters can also: gather WHO meat, gather WHO wood at half speed, and they carry home what they hunt)
  gather WHO KIND [x,y]  berries, roots, nuts, snares, wood, flint, fish, meat (nearest to the hearth that you know of, or to x,y), or #id
  build WHO KIND [x,y]   hut, rack, stockpile, campfire, lodge, hearth, frame, workshop, smokehouse,
                         bonehouse, pole, snare; without x,y: a free spot near the hearth. Snares (8 wood, at most 8) want
                         to be 6+ tiles from buildings and 4+ from each other; "gather WHO snares" goes round them all
  build WHO pit|trap|earthhouse [x,y]   a storage pit: 60 raw meat or fish keep in it, hidden from thieves. A trap pit: running deer
                         and beasts fall in; whoever goes round the snares sees to it. An earth house: sleeps six, warm as a cave
  build WHO fence|ditch|palisade x,y x,y   from here to there, up to 24 tiles, with the bank on your side; paid by the tile
  build WHO gate x,y     also into a palisade that stands already: only you and your friends get through
  build WHO level x,y x,y   makes the ground even between two corners, up to 8 by 8. Takes away fences, ditches and pits as well
                         Digging takes four times as long in frozen ground, unless a campfire burns within three tiles
  settle WHO [cave|#id]  move into a cave: shelter for six, food spoils half as fast, and with a campfire at its mouth very warm.
                         Beasts within 8 tiles of it must be gone first. Bears sleep in winter.
  help WHO #id           build, mend, or tend a fallen friend (also: help WHO NAME). Who fell from the cold is carried to a fire: without one that burns nobody can help
  burn WHO x,y           set dry grass alight: the wind drives it, beasts run from it, snow, water and worn ground stop it
  push WHO [#id]         heave a boulder off its brink: it goes the steepest way and crushes what it meets
  hunt WHO KIND|#id      deer, wolf, lion, bear, mammoth (in sight, nearest to the first of WHO)
  move campfire x,y      the nearest of your campfires (or move #id x,y) is to burn over there. Costs nothing; the old one burns until the new one does
  put out campfire|#id   whoever is nearest pulls it apart; what has not burnt goes back to the store. A name at the end: that person does it
  take down WHAT|#id     a building of yours is taken apart, three times as fast as it was built: hides, bones and flint come back, and two
                         thirds of the wood (less if it is damaged). `take down line #id`: a whole fence or palisade. `leave #id`: it stays after all
  move WHO x,y           march WHO x,y = attack-move
                         hunters who march into the rival camp fight, then fill their arms from its
                         stores (up to 120 each; march on a rack for food, a stockpile for wood and
                         flint, the hearth for anything) and run home. Loot counts once it is home.
                         hunt WHO #id tears a building down instead: slow, but it hides nothing
  rest WHO               stop WHO
  hold WHO               stand together, spears planted: beasts think twice, and a charging one runs onto the points
  child                  raise a child at the hearth. Needs a couple whose youngest is no longer in arms; couples find each other
                         in the evening by the fire, never among their own kin
  life NAME              who somebody is and what they have been through, the dead too
  beads                  somebody strings a strand of beads in the workshop (4 bones, 40 s, faster in winter)
  lay beads|spear        puts something into the grave of the next of your dead before it is closed: less grief, braver mourners
  give beads|furs|food   somebody carries a gift to the rivals (1 strand, 6 furs or 60 food). Friends do not raid and help in hunger; it fades by 3 of 100 a day
  call                   everybody to the fire this evening, to eat and hear stories (in autumn and winter they come anyway); again: take it back
  paint                  somebody paints the greatest deed not painted yet, in your cave or on the spirit pole (5 fat)
  hunter                 teach a gatherer the spear at the lodge: whoever is nearest goes. Any other order calls them away from it
  learn TECH             axe, baskets, hooks, furs, atlatl, toolage, coats, boots, shields, picks, harpoons, flute, figures, grindstone, boiling, palisades,
                         lamps
  north food|wood        leave for the next land, colder and barer: after a winter lived through here, in the thaw or in summer.
                         All come along with what they can carry. Then: build all hearth x,y. "north" alone says what fits and what it costs
  lamps                  whether the stone lamps may burn the fat, or it is kept for eating; again: the other way round
  pack food|wood|light   in a crossing: break camp and march. Stores are on people's backs then: loads slow and tire them, and
                         only a campfire or a new hearth can be built. Everybody must reach the good land
  rally x,y              where the hearth and the lodge send new people
  meet all|NAME,NAME|nobody   who of those without a partner goes to the meeting. The tribes meet in the thaw and in autumn (days 3, 6, 9 ...) at the
                         stone, tree or spring between the camps. You are told the day before; say it then, and they set out by themselves
                         in the morning, or on the day itself. They are away until the evening
  wed here|there|no      when two want to live together: the other comes to us, ours goes to them, or they may not
  seals WHO [x,y]        wait at a hole in the ice, in the last land
  wait SECONDS           let time pass (20 ticks a second, a day is 300 s). Stops early on an alarm.
  wait! SECONDS          the same, but do not stop for alarms
  look                   everything you know (also printed after the last order)
  map                    the valley as characters
)";

const char* kFood = R"(
Food: a year is six days: thaw, 2 summer, autumn, 2 winter. Berries in summer and autumn, hazelnuts in autumn only, cattail
  roots always but in winter, fish best in the thaw, fat herds pass in autumn. Fires cook only what the evening takes; raw meat
  rots by the hour unless racks (by day, not in winter) or a smokehouse (needs a little wood) make it last. Half of the cooked
  meat and a quarter of the berries are stale by morning. A third of every meal has to be plants, nuts or fat, or bones are
  cracked for marrow; two evenings without and people fall ill.
)";

const char* kCosts = R"(
Costs: child 100 food | hunter 20 wood 10 flint | hut 40 wood 4 hides | rack 60 wood | stockpile 60 wood | campfire 20 wood,
  and then nearly half of what the hearth burns, as long as it stands
  lodge 110 wood 20 flint | hearth 300 wood 100 flint
  techs (food/wood/flint), after each group the building that teaches them, which has to stand first:
    axe 60/40/20, baskets 80/60/0 (stockpile) | hooks 40/20/0 + 4 bones (rack)
    atlatl 60/50/20 + 8 bones, shields 40/50/0 + 18 hides (lodge) | toolage 250/100/60 + 10 hides 15 bones, after furs (hearth)
    furs 40/0/0 + 10 hides 3 bones, coats 40/0/0 + 16 furs 6 hides 3 bones, boots 40/0/0 + 14 hides 2 bones, boiling 30/30/0 + 6 hides (frame; the last two after furs)
    picks 40/30/0 + 8 bones, harpoons 60/30/0 + 12 bones after hooks, flute 40/0/0 + 6 bones, grindstone 30/0/40, figures 80/0/20 + 6 ivory after toolage, lamps 40/0/30 + 6 fat (workshop)
  tanning frame 40 wood 2 bones | workshop 50 wood 20 flint | smokehouse 70 wood 8 hides: smokes 1 raw a second, day and night
  bonehouse 60 wood 40 bones 16 hides after toolage: sleeps 10, warm as a cave | snare 8 wood | pole 40 wood 6 bones 3 furs: mourning is half as long
  storage pit 20 wood | trap pit 8 wood | roasting pit 20 wood 10 flint | fence 3 wood a tile | earthhouse 70 wood 8 hides 6 bones, ditch 0: both after picks | palisade 8 wood a tile, gate 20 wood: after palisades
    palisades 80/100/40 after toolage (lodge)
Hides, furs, bones and ivory come home with the meat: skins first, then bones, then the ivory of mammoths. Deer give hides, beasts give furs.
An alarm ends the waiting and drops the orders after it, so that you can react.
)";

const char* kPictures = R"(
For experiments, not for playing: lead SECONDS [calm|generous|north|rash]   the computer leads your tribe for so long
Pictures: ensemble --load GAME --shot picture.png [--look x,y] [--zoom 17]
)";

// --- many matches ----------------------------------------------------------------------------------

struct Match {
    std::map<std::string, int> causes;      // of death
    std::map<std::string, int> brought;
    int lean = 0, wasted = 0, marrow = 0, robbed = 0, gifts = 0, back = 0, friendly = 0, buried = 0, left = 0;     // of the first tribe
    int dead[3] = {}, loot[3] = {}, hungry[3] = {}, peak[3] = {}, pop[3] = {}, births[3] = {}, food[3] = {}, wood[3] = {};
    double age[3] = {}, fell[3] = {};       // minutes
};

Match match(uint64_t seed, int days, bool peaceful, bool generous) {
    Match m;
    World w(seed);
    Bot a(1, !peaceful, generous), b(2);
    std::map<uint32_t, std::string> lastHit;
    while (w.day() <= days) {
        a.think(w);
        b.think(w);
        w.tick();
        for (const Event& e : w.events()) {
            if (e.kind == Event::Hit) if (const Entity* by = w.find(e.who)) lastHit[e.target.v] = by->owner ? "the other tribe" : def(by->type == Type::Carcass ? by->was : by->type).name;
            if (e.kind == Event::Saved) lastHit.erase(e.target.v);
            if (e.kind == Event::Death && isHuman(e.type)) {
                ++m.dead[e.player];
                ++m.causes[lastHit.contains(e.target.v) ? lastHit[e.target.v] : "cold or illness"];
            }
            if (e.kind == Event::Deposit) m.brought[def(e.type).name] += e.value;
            m.robbed += e.kind == Event::Robbed && e.player == 1;
            m.gifts += e.kind == Event::Gave && e.player == 1;
            m.back += e.kind == Event::Given && e.player == 1;
            m.buried += e.kind == Event::Buried;
            m.left += e.kind == Event::Unburied;
            if (e.kind == Event::Lean) m.lean += e.value > 1;
            if (e.kind == Event::Marrow) m.marrow += e.value;
            if (e.kind == Event::Spoiled) m.wasted += e.value;
            if (e.kind == Event::Looted) m.loot[e.player] += e.value;
            if (e.kind == Event::Hungry) ++m.hungry[e.player];
            if (e.kind == Event::Researched && e.tech == Tech::ToolAge) m.age[e.player] = w.now() / 1200.0;
            if (e.kind == Event::PlayerFallen) m.fell[e.player] = w.now() / 1200.0;
        }
        w.clearEvents();
        m.friendly += w.now() % kDayTicks == 0 && w.player(2).friends;
        for (int p = 1; p < kPlayers; ++p) m.peak[p] = std::max(m.peak[p], w.player(p).pop);
    }
    for (int p = 1; p < kPlayers; ++p) {
        const Player& pl = w.player(p);
        m.pop[p] = pl.pop;
        m.births[p] = pl.births;
        m.food[p] = pl.eats();
        m.wood[p] = pl.wood;
    }
    return m;
}

// Runs `job(0)` ... `job(n - 1)` on all cores.
template <class F> void crew(int n, F&& job) {
    std::atomic<int> next{0};
    std::vector<std::thread> hands;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i) hands.emplace_back([&] { for (int k; (k = next++) < n;) job(k); });
    for (std::thread& t : hands) t.join();
}

// --- many crossings ---------------------------------------------------------------------------------

struct Trip { int left = 0, came = 0, born = 0, far = 0, camps = 0, food = 0, wood = 0; double minutes = 0; std::vector<Cause> ends; };

Trip trip(uint64_t seed, Leader leader) {
    World w(seed, Land::Crossing);
    Trip t;
    const uint32_t from = w.now();
    t.left = w.player(1).pop;
    while (w.player(1).alive && !w.player(1).arrived && w.now() < from + 6 * kDayTicks) {
        leader.think(w);
        w.tick();
        w.clearEvents();
    }
    const Player& p = w.player(1);
    t.came = p.arrived ? p.pop : 0;
    t.far = p.farthest;
    t.minutes = (w.now() - from) / 1200.0;
    for (int i : p.fallen) t.ends.push_back(p.lives[static_cast<size_t>(i)].end);
    t.camps = leader.camps;
    t.food = p.eats();
    t.wood = p.wood;
    return t;
}

int cross(int seeds, bool each) {
    const int kinds = static_cast<int>(std::size(kLeaders));
    std::vector<Trip> all(static_cast<size_t>(seeds * kinds));
    crew(seeds * kinds, [&](int k) { all[static_cast<size_t>(k)] = trip(static_cast<uint64_t>(k % seeds) + 1, kLeaders[k / seeds]); });
    std::printf("%-27s arrived  of them alive  nobody lost  minutes  camps  furthest(lost)  food wood  killed by\n", "leader");
    for (int l = 0; l < kinds; ++l) {
        int arrived = 0, alive = 0, left = 0, whole = 0, far = 0, camps = 0, food = 0, wood = 0;
        double minutes = 0;
        std::map<std::string, int> ends;
        for (int s = 0; s < seeds; ++s) {
            const Trip& t = all[static_cast<size_t>(l * seeds + s)];
            for (Cause c : t.ends) ++ends[fate(c)];
            camps += t.camps;
            if (each) std::printf("   valley %2d: %d of %d came through, %.1f min, reached %d%%, %d camps\n", s + 1, t.came, t.left, t.minutes, t.far, t.camps);
            if (!t.came) { far += t.far; continue; }
            ++arrived;
            alive += t.came;
            left += t.left;
            whole += t.came >= t.left;
            minutes += t.minutes;
            food += t.food;
            wood += t.wood;
        }
        const int n = std::max(1, arrived);
        std::printf("%-27s %3d/%-3d %11d%% %12d %9.1f %6.1f %13d%% %6d %4d ", kLeaders[l].name, arrived, seeds, left ? alive * 100 / left : 0, whole, minutes / n, double(camps) / seeds,
                    arrived < seeds ? far / (seeds - arrived) : 100, food / n, wood / n);
        for (const auto& [why, k] : ends) std::printf(" %s %d", why.c_str(), k);
        std::printf("\n");
    }
    return 0;
}

int balance(int seeds, int days, bool peaceful, bool generous) {
    std::vector<Match> all(static_cast<size_t>(seeds));
    crew(seeds, [&](int s) { all[static_cast<size_t>(s)] = match(static_cast<uint64_t>(s) + 1, days, peaceful, generous); });

    std::map<std::string, int> causes, brought;
    int lean = 0, wasted = 0, marrow = 0, robbed = 0, gifts = 0, back = 0, friendly = 0, buried = 0, left = 0;
    int deaths = 0, born = 0, lost = 0, reached = 0;
    double toolAge = 0;
    std::printf("seed tribe  people peak dead born loot hungry-nights  food wood  tool-age(min)  fate\n");
    for (int s = 0; s < seeds; ++s) {
        const Match& m = all[static_cast<size_t>(s)];
        for (int p = 1; p < kPlayers; ++p) {
            std::printf("%4d %5d %7d %4d %4d %4d %4d %13d %5d %4d %14.1f  %s\n", s + 1, p, m.pop[p], m.peak[p], m.dead[p], m.births[p], m.loot[p], m.hungry[p], m.food[p], m.wood[p],
                        m.age[p], m.fell[p] > 0 ? ("fell at " + std::to_string(static_cast<int>(m.fell[p])) + " min").c_str() : "alive");
            deaths += m.dead[p];
            born += m.births[p];
            lost += m.fell[p] > 0;
            reached += m.age[p] > 0;
            toolAge += m.age[p];
        }
        for (const auto& [who, n] : m.causes) causes[who] += n;
        for (const auto& [what, n] : m.brought) brought[what] += n;
        robbed += m.robbed, gifts += m.gifts, back += m.back, friendly += m.friendly, buried += m.buried, left += m.left;
        lean += m.lean;
        wasted += m.wasted;
        marrow += m.marrow;
    }
    const int tribes = std::max(1, seeds * 2);
    std::printf("\n%d tribes, %d days each: %.1f deaths and %.1f births per tribe, %d tribes fell, %d reached the Tool Age, on average after %.1f min\n",
                tribes, days, double(deaths) / tribes, double(born) / tribes, lost, reached, reached ? toolAge / reached : 0.0);
    std::printf("killed by:");
    for (const auto& [who, n] : causes) std::printf("  %s %d", who.c_str(), n);
    std::printf("\nbrought home per tribe:");
    for (const auto& [what, n] : brought) std::printf("  %s %d", what.c_str(), n / tribes);
    std::printf("\nper tribe: %d food spoiled, %d bones cracked, %.1f evenings of illness from lean meat\n", wasted / tribes, marrow / tribes, double(lean) / tribes);
    std::printf("of the dead %d were buried, %d left lying\n", buried, left);
    int loot = 0;
    for (const Match& m : all) loot += m.loot[2];
    std::printf("the first tribe lost %d of its stores and was robbed %d times in %d matches, gave %d gifts, got %d, and had friends on %.0f%% of the days\n", loot, robbed, seeds, gifts, back, 100.0 * friendly / std::max(1, seeds * days));
    return 0;
}

// --- further and further north --------------------------------------------------------------------------

// Tribes that go on whenever they can: how many reach each land, and how many are left when its winter is over.
int north(int seeds, int from, bool rash) {
    struct Land_ { int came = 0, people = 0, through = 0, left = 0, years = 0, wood = 0, food = 0, fat = 0; std::map<std::string, int> ends; };
    std::vector<std::array<Land_, kFarthest + 1>> all(static_cast<size_t>(seeds));
    crew(seeds, [&](int s) {
        World w(static_cast<uint64_t>(s) + 1, Land::Valley, false, from);
        Bot us(1, false, true, rash ? 2 : 1), them(2);
        auto& lands = all[static_cast<size_t>(s)];
        int at = -1;
        size_t dead = 0;
        while (w.player(1).alive && w.day() < 6 * 10) {
            us.think(w);
            if (w.player(2).alive) them.think(w);
            const int is = w.north();
            const Player& p = w.player(1);
            if (is != at) { at = is, them = Bot(2); ++lands[static_cast<size_t>(is)].came, lands[static_cast<size_t>(is)].people += p.pop; }
            Land_& l = lands[static_cast<size_t>(is)];
            for (; dead < p.fallen.size(); ++dead) ++l.ends[fate(p.lives[static_cast<size_t>(p.fallen[dead])].end)];
            if (w.wintersHere() == 0 && w.day() % 6 == 4 && w.dayTick() == kDayTicks * 3 / 10) l.wood += p.wood, l.food += p.eats(), l.fat += p.parts.fat;
            if (w.wintersHere() == 1 && !l.through) l.through = 1, l.left = p.pop;
            l.years = w.wintersHere();
            if (is == kFarthest && w.wintersHere() > 0) break;
            w.tick();
            w.clearEvents();
        }
    });
    std::printf("%-20s %5s  %6s  %7s  %6s  years  when winter came: %5s %5s %4s  killed by\n", "land", "lat.", "came", "people", "lived", "wood", "food", "fat");
    for (int n = from; n <= kFarthest; ++n) {
        Land_ t;
        for (const auto& s : all) {
            const Land_& l = s[static_cast<size_t>(n)];
            t.came += l.came, t.people += l.people, t.through += l.through, t.left += l.left, t.years += l.years, t.wood += l.wood, t.food += l.food, t.fat += l.fat;
            for (const auto& [why, k] : l.ends) t.ends[why] += k;
        }
        const int c = std::max(1, t.came);
        std::printf("%-20s %4d   %3d/%-3d %6.1f   %3d with %4.1f %6.1f %14d %5d %4d ", kNorth[n].name, kNorth[n].latitude, t.came, seeds, double(t.people) / c, t.through, double(t.left) / std::max(1, t.through), double(t.years) / c, t.wood / c, t.food / c, t.fat / c);
        for (const auto& [why, k] : t.ends) std::printf(" %s %d", why.c_str(), k);
        std::printf("\n");
    }
    return 0;
}

// The same numbers for every kind of match: from the recording that the game keeps (last.match), or that a playtest keeps (GAME.match).
int facts(const char* file) {
    const std::optional<Journal> j = Journal::read(file);
    if (!j) { std::printf("cannot read %s: it is damaged, or older than version 0.2.0\n", file); return 1; }
    Facts f;
    size_t next = 0;
    const Journal::Replay r = j->replay(UINT32_MAX, [&](const World& w) {
        for (; next < j->orders.size() && j->orders[next].tick < w.now(); ++next) if (j->orders[next].command.player == kMe) f.order();
        f.see(w);
    });
    if (!r.world) { std::printf("cannot read how %s begins\n", file); return 1; }
    std::printf("%s\n", f.json(*r.world).c_str());
    if (r.strayed) std::fprintf(stderr, "! It went another way before tick %u, so these numbers are not those of the match. It was recorded with version %s, rules %s; these are %s.\n", r.strayed, j->version.c_str(), j->rules.c_str(), kRules);
    return r.strayed ? 2 : 0;
}

int replay(const char* file, uint32_t until, const char* to) {
    const std::optional<Journal> j = Journal::read(file);
    if (!j) { std::printf("cannot read %s: it is damaged, or older than version 0.2.0\n", file); return 1; }
    const Journal::Replay r = j->replay(until);
    if (!r.world) { std::printf("cannot read how %s begins\n", file); return 1; }
    std::printf("recorded with version %s, rules %s\n", j->version.c_str(), j->rules.c_str());
    if (!j->mine()) std::printf("! The rules have changed since: here they are %s. It may go another way. For the very same match build the version that recorded it.\n", kRules);
    std::printf("%zu orders, up to tick %u, day %d: %s\n", j->orders.size(), r.world->now(), r.world->day(),
                r.strayed ? ("went another way before tick " + std::to_string(r.strayed)).c_str() : "the same match again");
    if (to && !writeSave(to, *r.world, {})) { std::printf("cannot write %s\n", to); return 1; }
    return r.strayed ? 2 : 0;
}

// Words after `new`, in any order: a number is the valley.
Game begin(const std::vector<std::string>& words) {
    uint64_t seed = 1;
    int north = 0, until = 0;
    std::map<int, std::string> asOf;
    bool crossing = false, gentle = false;
    for (size_t i = 0; i < words.size(); ++i) {
        const auto number = [&](int from, int to) { return i + 1 < words.size() ? std::clamp(std::atoi(words[++i].c_str()), from, to) : from; };
        if (words[i] == "crossing") crossing = true;
        else if (words[i] == "gentle") gentle = true;
        else if (words[i] == "north") north = number(1, kFarthest);
        else if (words[i] == "until") until = number(1, 9999);
        else if (words[i] == "note") asOf[number(1, 9999)];
        else seed = std::strtoull(words[i].c_str(), nullptr, 10);
    }
    Game g{World(seed, crossing ? Land::Crossing : Land::Valley, gentle, north)};
    g.until = until;
    g.asOf = asOf;
    return g;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]) == "--help") { for (const char* part : {kHelp, kOrders, kFood, kCosts, kPictures}) std::fputs(part, stdout); return argc < 2; }
    if (std::string(argv[1]) == "orders") { std::fputs(kOrders, stdout), std::fputs(kCosts, stdout); return 0; }
    const std::string first = argv[1];
    if (first == "serve") return serve(begin);
    if (first == "facts" && argc > 2) return facts(argv[2]);
    if (first == "replay" && argc > 2) return replay(argv[2], argc > 4 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : UINT32_MAX, argc > 4 ? argv[4] : nullptr);
    if (first == "cross") return cross(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3);
    if (first == "north") return north(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3 ? std::clamp(std::atoi(argv[3]), 0, kFarthest) : 0, argc > 4);
    if (first == "balance") return balance(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3 ? std::atoi(argv[3]) : 6, argc > 4, argc > 4 && std::string(argv[4]) == "generous");
    const bool fresh = first == "new";
    if (argc < 3) { std::fputs(kHelp, stdout); return 1; }
    const std::string file = fresh ? argv[2] : argv[1], record = file + ".match";
    std::optional<Game> g;
    std::optional<Journal> journal;
    if (fresh) g.emplace(begin({argv + 3, argv + argc}));
    else {
        std::optional<Saved> s = readSave(file);
        if (!s) { std::printf("cannot read %s\n", file.c_str()); return 1; }
        g.emplace(Game{std::move(s->world)});
        unpackTable(s->extra, *g);
        g->rival.remember(s->rival);
        journal = Journal::read(record);
    }
    if (!journal || !journal->mine() || (!journal->marks.empty() && journal->marks.back().tick > g->w.now())) journal.emplace(g->w);     // else it goes on where it stopped
    g->journal = &*journal;
    g->w.record(&*journal);
    const std::string orders = fresh ? "" : argv[2];
    if (fresh) for (const std::string& line : game::eldersSay(g->w)) g->news += "  " + line + "\n";
    g->orders(orders);
    std::string said = std::exchange(g->news, "");
    if (orders.find("look") == std::string::npos && orders.find("map") == std::string::npos) {
        g->report();
        said += '\n' + g->news;
    }
    std::fputs(said.c_str(), stdout);
    std::ofstream(file + ".log", std::ios::app) << "> " << orders << '\n' << said << '\n';
    journal->upTo(g->w);
    if (!writeSave(file, g->w, g->rival.memory(), packTable(*g)) || !journal->write(record)) { std::printf("cannot write %s\n", file.c_str()); return 1; }
    return 0;
}
