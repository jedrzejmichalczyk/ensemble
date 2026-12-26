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
#include "sim/journal.h"
#include "sim/savefile.h"
#include "sim/version.h"

using namespace sim;

namespace {

const char* kHelp = R"(Ensemble playtest

  playtest new GAME [seed] [crossing] [gentle]  start a match, saved in the file GAME; or a journey over the mountains.
  playtest new GAME seed north 1..4 [gentle]    start further north: 58, 66, 72 or 78 degrees
                                    gentle: winter fires eat a third of the wood
  playtest GAME "order; order; ..." carry out orders, then report
  playtest replay MATCH [tick GAME] play back a recorded match (the game keeps last.match beside its saves) and check
                                    that it goes the same way; or stop at a tick and save that moment as GAME
  playtest north [seeds] [from] [rash]   a computer tribe that goes further north once it is ready for it: how far it
                                    comes. rash: after every winter, ready or not
  playtest balance [seeds] [days] [peaceful|generous]   computer against computer, many matches, statistics
  playtest cross [seeds] [each]     groups led well and badly over the mountains: who arrives, who dies, of what

Orders. WHO is a name, several names with commas, or: all, idle, gatherers, hunters, kids, grown.
  (hunters can also: gather WHO meat, gather WHO wood at half speed, and they carry home what they hunt)
  gather WHO KIND        berries, roots, nuts, snares, wood, flint, fish, meat (nearest you know of), or #id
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
  help WHO #id           build, mend, or tend a fallen friend (also: help WHO NAME)
  burn WHO x,y           set dry grass alight: the wind drives it, beasts run from it, snow, water and worn ground stop it
  push WHO [#id]         heave a boulder off its brink: it goes the steepest way and crushes what it meets
  hunt WHO KIND|#id      deer, wolf, lion, bear, mammoth (nearest in sight)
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
  call                   everybody to the fire this evening, to eat and hear stories (in autumn and winter they come anyway)
  paint                  somebody paints the greatest deed not painted yet, in your cave or on the spirit pole (5 fat)
  hunter                 teach a gatherer the spear at the lodge
  learn TECH             axe, baskets, hooks, furs, atlatl, toolage, coats, boots, shields, picks, harpoons, flute, figures, grindstone, boiling, palisades
  north food|wood        leave for the next land, colder and barer: after a winter lived through here, in the thaw or in summer.
                         All come along with what they can carry. Then: build all hearth x,y
  lamps                  whether the stone lamps may burn the fat, or it is kept for eating; again: the other way round
  pack food|wood|light   in a crossing: break camp and march. Stores are on people's backs then: loads slow and tire them, and
                         only a campfire or a new hearth can be built. Everybody must reach the good land
  rally x,y              where the hearth and the lodge send new people
  wait SECONDS           let time pass (20 ticks a second, a day is 300 s). Stops early on an alarm.
  wait! SECONDS          the same, but do not stop for alarms
  look                   everything you know (also printed after the last order)
  map                    the valley as characters

Food: a year is six days: thaw, 2 summer, autumn, 2 winter. Berries in summer and autumn, hazelnuts in autumn only, cattail
  roots always but in winter, fish best in the thaw, fat herds pass in autumn. Fires cook only what the evening takes; raw meat
  rots by the hour unless racks (by day, not in winter) or a smokehouse (needs a little wood) make it last. Half of the cooked
  meat and a quarter of the berries are stale by morning. A third of every meal has to be plants, nuts or fat, or bones are
  cracked for marrow; two evenings without and people fall ill.
Costs: child 100 food | hunter 20 wood 10 flint | hut 40 wood 4 hides | rack 60 wood | stockpile 60 wood | campfire 20 wood
  lodge 110 wood 20 flint | hearth 300 wood 100 flint
  techs (food/wood/flint): axe 60/40/20, baskets 80/60/0 (stockpile) | hooks 40/20/0 + 4 bones (rack)
    atlatl 60/50/20 + 8 bones, shields 40/50/0 + 18 hides (lodge) | toolage 250/100/60 + 10 hides 15 bones, after furs (hearth)
    furs 40/0/0 + 10 hides 3 bones, coats 40/0/0 + 16 furs 6 hides 3 bones, boots 40/0/0 + 14 hides 2 bones, boiling 30/30/0 + 6 hides (frame; the last two after furs)
    picks 40/30/0 + 8 bones, harpoons 60/30/0 + 12 bones after hooks, flute 40/0/0 + 6 bones, grindstone 30/0/40, figures 80/0/20 + 6 ivory after toolage (workshop)
  tanning frame 40 wood 2 bones | workshop 50 wood 20 flint | smokehouse 70 wood 8 hides: smokes 1 raw a second, day and night
  bonehouse 60 wood 40 bones 16 hides after toolage: sleeps 10, warm as a cave | snare 8 wood | pole 40 wood 6 bones 3 furs: mourning is half as long
  storage pit 20 wood | trap pit 8 wood | roasting pit 20 wood 10 flint | fence 3 wood a tile | earthhouse 70 wood 8 hides 6 bones, ditch 0: both after picks | palisade 8 wood a tile, gate 20 wood: after palisades
    palisades 80/100/40 after toolage (lodge)
Hides, furs, bones and ivory come home with the meat: skins first, then bones, then the ivory of mammoths. Deer give hides, beasts give furs.
An alarm ends the waiting and drops the orders after it, so that you can react.

Pictures: ensemble --load GAME --shot picture.png [--look x,y] [--zoom 17]
)";

constexpr int kMe = 1;
std::string goods(Type sign) { return sign == Type::Tree ? " wood" : sign == Type::Flint ? " flint" : " food"; }

struct Named { const char* word; Type type; };
constexpr Named kThings[] = {
    {"berries", Type::BerryBush}, {"berry", Type::BerryBush}, {"bush", Type::BerryBush}, {"wood", Type::Tree}, {"tree", Type::Tree}, {"trees", Type::Tree},
    {"flint", Type::Flint}, {"stone", Type::Flint}, {"fish", Type::Shoal}, {"shoal", Type::Shoal}, {"roots", Type::Reeds}, {"cattails", Type::Reeds}, {"nuts", Type::Hazel}, {"hazel", Type::Hazel}, {"snare", Type::Snare}, {"snares", Type::Snare}, {"meat", Type::Carcass}, {"carcass", Type::Carcass},
    {"hut", Type::Hut}, {"rack", Type::DryingRack}, {"stockpile", Type::Stockpile}, {"campfire", Type::Campfire}, {"lodge", Type::Lodge}, {"hearth", Type::Hearth}, {"cave", Type::Cave},
    {"frame", Type::HideFrame}, {"workshop", Type::Workshop}, {"smokehouse", Type::Smokehouse}, {"bonehouse", Type::BoneHouse}, {"pole", Type::SpiritPole},
    {"pit", Type::StoragePit}, {"trap", Type::TrapPit}, {"roast", Type::RoastPit}, {"earthhouse", Type::EarthHouse}, {"fence", Type::Fence}, {"palisade", Type::Palisade}, {"gate", Type::Gate}, {"ditch", Type::Ditch}, {"level", Type::Level},
    {"deer", Type::Deer}, {"wolf", Type::Wolf}, {"lion", Type::Lion}, {"bear", Type::Bear}, {"mammoth", Type::Mammoth}, {"seal", Type::Seal}, {"boulder", Type::Boulder}};
constexpr const char* kTechWords[] = {"axe", "baskets", "hooks", "furs", "atlatl", "toolage", "coats", "boots", "shields", "picks", "harpoons", "flute", "figures", "grindstone", "boiling", "palisades", "lamps"};

Type typeNamed(const std::string& s) {
    for (const Named& n : kThings) if (s == n.word) return n.type;
    return Type::None;
}
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string at(Vec2 p) {
    char b[32];
    std::snprintf(b, sizeof b, "%d,%d", p.x.floor(), p.y.floor());
    return b;
}
std::string hour(const World& w) {
    const int minutes = static_cast<int>(int64_t{w.dayTick()} * 1440 / kDayTicks);
    char b[48];
    std::snprintf(b, sizeof b, "day %d %02d:%02d", w.day(), minutes / 60, minutes % 60);
    return b;
}
const char* taskName(Task t) {
    constexpr const char* names[] = {"idle", "walking", "gathering", "carrying home", "building", "attacking", "fleeing", "warming up", "resting", "tending", "learning", "DOWN, bleeding", "heaving a boulder", "setting a fire", "at the evening meal", "painting", "stringing beads", "carrying a gift to the rivals", "burying the dead", "standing by a grave", "standing together", "threatening"};
    return names[static_cast<size_t>(t)];
}
bool knows(const World& w, const Entity& e) {   // what the screen would show
    const Tile t = tileOf(e.pos);
    if (e.type == Type::None || !Map::inside(t)) return false;
    const bool moves = isMobile(e.type) || e.type == Type::Carcass;
    return e.owner == kMe || (w.explored(kMe, t) && (!moves || w.visible(kMe, t)));
}

struct Game {
    World w;
    Bot rival{2};
    std::string news;
    bool alarm = false;
    bool dropped = false;           // an alarm cut the list of orders short

    std::string nameOf(Id id) const {
        const Entity* e = w.find(id);
        return !e ? "someone" : isHuman(e->type) ? kNames[e->name] : def(e->type).name;
    }
    const Entity* mine(Type t) const {
        for (const Entity& e : w.entities()) if (e.owner == kMe && e.type == t && e.built()) return &e;
        return nullptr;
    }
    Vec2 home() const {
        const Entity* h = mine(Type::Hearth);
        if (h) return h->pos;
        Vec2 sum;
        int n = 0;
        for (const Entity& e : w.entities()) if (e.owner == kMe && isHuman(e.type)) { sum += e.pos; ++n; }
        return n ? sum * (Fixed(1) / n) : center(w.map().start[kMe]);
    }

    void hear() {
        for (const Event& e : w.events()) {
            std::string s;
            bool bad = false;
            if (e.kind == Event::PlayerFallen) s = e.player == kMe ? "*** YOUR TRIBE HAS FALLEN *** " + whatEndedThem(w.player(kMe)) : "*** THE RIVAL TRIBE HAS FALLEN. YOU WIN ***", bad = true;
            else if (e.player != kMe) continue;
            else switch (e.kind) {
                case Event::Born: s = nameOf(e.target) + " is born, " + kinOf(w.player(kMe), w.find(e.target)->life); break;
                case Event::Paired: s = nameOf(e.who) + " and " + nameOf(e.target) + " are a couple now"; break;
                case Event::Grown: s = nameOf(e.target) + " is grown"; break;
                case Event::Trained: s = nameOf(e.who) + " is now a hunter"; break;
                case Event::Downed: s = "! " + nameOf(e.target) + " has fallen at " + at(e.at) + " (" + (w.find(e.who) ? nameOf(e.who) : e.value ? "HUNGER" : e.cause == Cause::Trunk ? "a FALLING TREE" : e.cause == Cause::Rock ? "a BOULDER" : e.cause == Cause::Fire ? "FIRE" : e.cause == Cause::Fall ? "A FALL" : "cold or illness") + "), 45 s to save them"; bad = true; break;
                case Event::Saved: s = nameOf(e.target) + " is saved"; break;
                case Event::Pitfall: s = isHuman(e.type) ? "a rival has fallen into your trap pit at " + at(e.at) : e.value ? "a mammoth has broken through your trap pit at " + at(e.at) : "a " + lower(def(e.type).name) + " is in your trap pit at " + at(e.at) + ": gather WHO snares, and it is seen to"; break;
                case Event::Escaped: s = "the " + (isHuman(e.type) ? "rival" : lower(def(e.type).name)) + " has got out of the pit at " + at(e.at); break;
                case Event::Unearthed: s = "the roasting pit is opened: " + std::to_string(e.value) + " food"; break;
                case Event::Breached: s = "! your " + lower(def(e.type).name) + " is broken through at " + at(e.at); bad = e.type != Type::Fence; break;
                case Event::Death: if (isBarrier(e.type)) break; s = isHuman(e.type) ? "! " + std::string(kNames[e.value]) + " is dead" : "! " + std::string(def(e.type).name) + " destroyed"; bad = true; break;
                case Event::Sick: s = nameOf(e.target) + (w.find(e.target) && w.child(*w.find(e.target)) ? " (child) has a fever: " + (e.who ? nameOf(e.who) + " goes to sit with them" : std::string("send an adult to sit with them by the fire (help WHO NAME)")) : " is ill"); bad |= w.find(e.target) && w.child(*w.find(e.target)); break;
                case Event::Freezing: if (quiet(e, 600)) s = "! " + nameOf(e.target) + " is freezing", bad = true; break;
                case Event::FireOut: s = "! a fire went out at " + at(e.at); bad = true; break;
                case Event::FireLit: s = "fire lit at " + at(e.at); break;
                case Event::LowFire: s = "! no wood left, the fire at " + at(e.at) + " is burning down" + (w.player(kMe).parts.bone ? ", soon it will burn your bones" : ""); bad = true; break;
                case Event::NoWork: s = nameOf(e.target) + " finds no more " + lower(def(e.type).name) + " nearby"; break;
                case Event::Hungry: s = "! evening meal: NOT ENOUGH FOOD, " + std::to_string(w.player(kMe).owed) + " short" + (e.value > 1 ? ", people are wasting away" : ", people are weak"); bad = true; break;
                case Event::Meal: s = "evening meal: ate " + std::to_string(e.value); break;
                case Event::Built: s = std::string(def(e.type).name) + " finished at " + at(e.at); break;
                case Event::Researched: s = "learned: " + std::string(def(e.tech).name); break;
                case Event::UnderAttack: if (quietAll(e, 400)) s = "! " + nameOf(e.target) + " is under attack at " + at(e.at) + " by " + attacker(e.target), bad = true; break;
                case Event::Strangers: s = "! smoke to the " + std::string(bearing(home(), e.at)) + ": " + std::to_string(e.value) + " strangers have camped at " + at(e.at); bad = true; break;
                case Event::Spotted: s = "! " + nameOf(e.who) + " shouts: a rival with a spear at " + at(e.at); bad = true; break;
                case Event::Ambushed: s = "! " + nameOf(e.target) + " is struck by somebody nobody had seen, at " + at(e.at); bad = true; break;
                case Event::Stalked: if (quiet(e, 200)) s = "! a " + lower(def(e.type).name) + " at " + at(e.at) + " threatens " + nameOf(e.target) + (e.type == Type::Bear ? ": back away, or hold with 3 hunters" : ": do not run, hold together"), bad = true; break;
                case Event::DrivenOff: s = "a " + lower(def(e.type).name) + " has had enough and slinks away"; break;
                case Event::Impaled: s = "a " + lower(def(e.type).name) + " has run onto the spear of " + nameOf(e.who); break;
                case Event::Smoke: s = "smoke to the " + std::string(bearing(home(), e.at)) + ": the rivals live at " + at(e.at) + ", and you can send them gifts now"; break;
                case Event::Beaded: s = nameOf(e.who) + " has strung a strand of beads"; break;
                case Event::Buried: s = nameOf(e.who) + " has laid " + std::string(kNames[e.value]) + " in the earth"; break;
                case Event::Unburied: s = "! nobody buried " + std::string(kNames[e.value]) + ", the tribe grieves the more"; bad = true; break;
                case Event::Gave: s = nameOf(e.who) + " has handed over the gift, the rivals think better of you by " + std::to_string(e.value); break;
                case Event::Given: s = nameOf(e.who) + " of the rivals brings a gift" + (w.player(kMe).owes ? "; they expect one in return by day " + std::to_string(w.player(kMe).owes + 3) : ""); break;
                case Event::Befriended: s = e.value ? "the rivals are your FRIENDS now and will not raid" : "! the friendship with the rivals is over"; bad = !e.value; break;
                case Event::Slighted: s = "the rivals have waited in vain for a gift in return"; break;
                case Event::Asks: s = "your friends, the rivals, are hungry and ask for food"; break;
                case Event::Tale: s = nameOf(e.who) + " tells: " + told(w.player(kMe).deeds[static_cast<size_t>(e.value)]); break;
                case Event::Painted: s = nameOf(e.who) + " has painted it: " + told(w.player(kMe).deeds[static_cast<size_t>(e.value)]); break;
                case Event::Broke: s = e.value ? "a rival has lost heart and runs, at " + at(e.at) : "! " + nameOf(e.target) + " has lost heart and runs; until they recover they obey only move and rest"; bad = !e.value; break;
                case Event::Robbed: s = "! " + nameOf(e.who) + " of the rival tribe is plundering your " + lower(nameOf(e.target)) + " at " + at(e.at) + ": bring the thief down before they are home, and you get it back"; bad = true; break;
                case Event::Recovered: s = "a thief is down, " + std::to_string(e.value) + goods(e.type) + " recovered"; break;
                case Event::Looted: s = "LOOT: " + std::to_string(e.value) + goods(e.type) + listed(e.parts) + " brought home"; break;
                case Event::Stolen: s = "the raiders got away with " + std::to_string(e.value) + goods(e.type) + listed(e.parts); break;
                case Event::Spoiled: s = std::to_string(e.value) + " food went bad: fires leave cooked meat and berries no longer than a day; dry or smoke meat"; break;
                case Event::Marrow: s = std::to_string(e.value) + " bones cracked for marrow: no plants or fat in the larder"; break;
                case Event::Lean: s = e.value > 1 ? "! only lean meat again, people fall ill: they need plants, nuts, fat or bones" : "only lean meat tonight; a second such evening makes people ill"; bad = e.value > 1; break;
                case Event::Snared: s = "a hare hangs in the snare at " + at(e.at); break;
                case Event::Herds: s = "the autumn herds pass at " + at(e.at) + ": fat deer, today only"; break;
                case Event::Joined: s = nameOf(e.target) + ", a wanderer, joins the tribe at " + at(e.at); break;
                case Event::Kindled: s = "the grass burns at " + at(e.at); break;
                case Event::Lightning: s = "lightning has set the grass alight at " + at(e.at); break;
                case Event::Wildfire: if (quietAll(e, 600)) s = "! a grass fire is close to your camp, at " + at(e.at), bad = true; break;
                case Event::Heaved: s = "the boulder at " + at(e.at) + " is rolling"; break;
                case Event::Rockfall: s = "! rocks are coming down at " + at(e.at); bad = true; break;
                case Event::Rumour: s = "the elders say: " + std::string(e.type == Type::Bear ? "a cave with a bear in it" : e.type == Type::Hearth ? "the rival camp" : "mammoths") + " to the " + bearing(home(), e.at) + ", about " + std::to_string(distance(home(), e.at).floor()) + " tiles away"; break;
                case Event::Deposit: income[def(e.type).name] += e.value; break;
                case Event::Packed: s = "the camp is packed, " + std::to_string(e.value) + " goods stay behind"; break;
                case Event::Slipped: s = "! " + nameOf(e.target) + " slips at " + at(e.at); break;
                case Event::Tumbled: if (e.value > 0) s = nameOf(e.target) + " falls and is hurt by " + std::to_string(e.value); break;
                case Event::StormComing: s = "! clouds gather over the heights: a storm until late evening"; bad = true; break;
                case Event::ColdEmbers: s = "! the embers have died, a new fire takes five times as long"; bad = true; break;
                case Event::North: s = "*** you have walked to " + landName(e.value) + ", " + std::to_string(kNorth[e.value].latitude) + " degrees north. Build a hearth: the elders point to " + at(e.at); bad = true; break;
                case Event::Endured: s = "*** THE SUN IS BACK OVER THE END OF THE LAND. " + std::to_string(e.value) + " PEOPLE HAVE LIVED THROUGH THE LONG NIGHT ***"; bad = true; break;
                case Event::NoFat: if (quietAll(e, 600)) s = "! the last fat is in the lamps"; bad = true; break;
                case Event::Arrived: s = "*** ALL " + std::to_string(e.value) + " HAVE REACHED THE GOOD LAND ***"; bad = true; break;
                case Event::Denied: {
                    constexpr const char* why[] = {"", "cannot pay for it", "no room to sleep, build a hut", "cannot be built there", "not possible now", "needs a grown, healthy gatherer", "nothing to gather there at this time of year", "a beast lives in that cave, drive it out first", "forest bars the direct way, they are taking a VERY long way round", "something else must be learned first (see --help)", "they cannot get there", "nothing dry enough to burn there", "eight snares and eight trap pits are the most a tribe can look after", "no hare comes there: 6 tiles from buildings, 4 from other snares", "they have lost heart; until they recover they obey only move and rest", "everything worth telling is painted already", "too late for this evening", "nobody knows where the rivals live: explore, or wait for the morning of day 4", "the ground is frozen, digging takes four times as long unless a campfire burns close by", "no mother for a child now: each has a small one in her arms, or there is no couple", "first live through a winter here", "too late in the year, leave in the thaw or in summer", "somebody cannot walk, or a child is ill"};
                    static_assert(std::size(why) == static_cast<size_t>(Deny::Helpless) + 1);
                    s = std::string(e.value == static_cast<int>(Deny::Far) || e.value == static_cast<int>(Deny::Frozen) ? "careful: " : "refused: ") + why[e.value];
                    break;
                }
                default: break;
            }
            if (!s.empty()) news += "  [" + hour(w) + "] " + s + "\n";
            alarm |= bad;
        }
        w.clearEvents();
    }
    std::string attacker(Id victim) const {
        for (const Entity& e : w.entities()) if (e.target == victim && e.task == Task::Attack && e.owner != kMe) return (e.owner ? "a rival " : "a ") + lower(def(e.type).name);
        return "something";
    }
    std::map<std::string, int> income;      // brought home during this call
    std::map<uint64_t, uint32_t> said;
    bool quiet(const Event& e, uint32_t ticks) {
        uint32_t& last = said[uint64_t{e.kind} << 32 | e.target.v];
        if (last && w.now() - last < ticks) return false;
        last = w.now();
        return true;
    }

    bool quietAll(const Event& e, uint32_t ticks) {     // one alarm per fight: every further blow keeps it quiet
        uint32_t& last = said[uint64_t{e.kind} << 32];
        const bool fresh = !last || w.now() - last > ticks;
        last = w.now();
        return fresh;
    }

    void wait(int s, bool stubborn) {
        alarm = false;
        for (int i = 0; i < s * kTicksPerSecond; ++i) {
            if (w.day() % 6 == 3 && w.dayTick() == kDayTicks / 2)
                news += "  [" + hour(w) + "] winter comes tomorrow: no plants for two days, hazelnuts are ripe today only, the tribe will need " + std::to_string(w.player(kMe).pop * kWinterMeal * 2) + " food, and the fires " + std::to_string(w.burns(kMe) * 2) + " wood\n";
            rival.think(w);
            w.tick();
            hear();
            if (alarm && !stubborn) { news += "  (stopped waiting after " + std::to_string(i / kTicksPerSecond) + " s)\n"; dropped = true; return; }
        }
    }

    std::vector<Id> people(const std::string& who) {
        std::vector<Id> out;
        std::stringstream in(lower(who));
        for (std::string one; std::getline(in, one, ',');) {
            bool any = false;
            for (const Entity& e : w.entities()) {
                if (e.owner != kMe || !isHuman(e.type)) continue;
                const bool hit = one == "all" || lower(kNames[e.name]) == one || (one == "idle" && e.task == Task::Idle) ||
                                 (one == "gatherers" && e.type == Type::Gatherer) || (one == "hunters" && e.type == Type::Hunter) ||
                                 (one == "kids" && w.child(e)) || (one == "grown" && !w.child(e));
                if (hit) { out.push_back(e.id); any = true; }
            }
            if (!any) news += "  ? nobody called '" + one + "'\n";
        }
        return out;
    }
    const Entity* thing(const std::string& s, bool hunted) {
        if (s[0] == '#') {
            const Entity* e = w.find(Id{static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 10))});
            return e && knows(w, *e) ? e : nullptr;
        }
        for (const Entity& e : w.entities()) if (e.owner == kMe && isHuman(e.type) && lower(kNames[e.name]) == s) return &e;
        const Type t = typeNamed(s);
        if (t == Type::None || isAnimal(t) != hunted) return nullptr;
        const Entity* best = nullptr;
        for (const Entity& e : w.entities())
            if ((isTrap(t) ? isTrap(e.type) && e.owner == kMe && e.built() : e.type == t) && knows(w, e) && (e.amount > 0 || isTrap(t) || isAnimal(t) || t == Type::Cave || t == Type::Boulder) && (!best || distance(e.pos, home()) < distance(best->pos, home()))) best = &e;
        return best;
    }

    void order(const std::string& text) {
        std::stringstream in(text);
        std::string verb, who, what, where;
        in >> verb;
        verb = lower(verb);
        if (verb.empty()) return;
        const size_t before = news.size();
        Command c;
        c.player = kMe;
        auto point = [&](const std::string& s) {
            int x = 0, y = 0;
            if (std::sscanf(s.c_str(), "%d,%d", &x, &y) != 2) return false;
            c.at = center({x, y});
            return true;
        };
        auto fail = [&](const std::string& why) { news += "  ? " + text + ": " + why + "\n"; };
        if (verb == "wait" || verb == "wait!") {
            int s = 0;
            in >> s;
            wait(std::clamp(s, 0, 1200), verb == "wait!");
            return;
        }
        if (verb == "look") { report(); return; }
        if (verb == "map") { chart(); return; }
        if (verb == "pack") {
            in >> what;
            const Entity* b = mine(Type::Hearth);
            if (!b) return fail("there is no hearth to pack up");
            if (w.map().kind != Land::Crossing) return fail("nobody wants to leave this valley");
            if (what != "food" && what != "wood" && what != "light") return fail("pack food, wood or light");
            w.apply({.kind = Command::Pack, .player = kMe, .units = {b->id}, .type = what == "food" ? Type::BerryBush : what == "wood" ? Type::Tree : Type::None});
            hear();
            return;
        }
        if (verb == "north") {
            in >> what;
            const Entity* b = mine(Type::Hearth);
            if (!b) return fail("there is no hearth to leave");
            if (what != "food" && what != "wood") return fail("north food, or north wood: that is what the packs are filled with");
            w.apply({.kind = Command::North, .player = kMe, .units = {b->id}, .type = what == "food" ? Type::BerryBush : Type::Tree});
            hear();
            return;
        }
        if (verb == "lamps") {
            w.apply({.kind = Command::Lamps, .player = kMe});
            news += w.player(kMe).saveFat ? "  the fat is kept for eating\n" : "  the lamps may burn fat\n";
            return;
        }
        if (verb == "life") {                                       // LIFE NAME: what they have been through
            in >> what;
            const Player& p = w.player(kMe);
            for (size_t i = 0; i < p.lives.size(); ++i) {
                if (lower(kNames[p.lives[i].name]) != lower(what)) continue;
                news += "  " + std::string(kNames[p.lives[i].name]) + ": " + kinOf(p, static_cast<int>(i)) + "\n";
                for (const Moment& m : p.lives[i].story) news += "    day " + std::to_string(m.day) + ": " + told(p, static_cast<int>(i), m) + "\n";
                return;
            }
            return fail("nobody of that name ever lived here");
        }
        if (verb == "beads" || verb == "give") {
            in >> what;
            const Entity* b = mine(verb == "beads" ? Type::Workshop : Type::Hearth);
            if (!b) return fail(verb == "beads" ? "you need a workshop" : "there is no hearth");
            if (verb == "give" && what != "beads" && what != "furs" && what != "food") return fail("give beads, furs or food");
            w.apply({.kind = verb == "beads" ? Command::Beads : Command::Give, .player = kMe, .units = {b->id}, .type = signOf(what == "furs" ? Gift::Furs : what == "food" ? Gift::Food : Gift::Beads)});
            hear();
            if (news.size() == before) news += "  ok: " + text + "\n";
            return;
        }
        if (verb == "lay") {
            in >> what;
            if (what != "beads" && what != "spear") return fail("lay beads or spear");
            for (const Entity& g : w.entities())
                if (g.type == Type::Grave && g.owner == kMe && g.unburied()) {
                    w.apply({.kind = Command::Lay, .player = kMe, .units = {g.id}, .type = what == "spear" ? Type::Hunter : Type::None});
                    hear();
                    if (news.size() == before) news += "  ok: " + text + "\n";
                    return;
                }
            return fail("nobody waits for a grave");
        }
        if (verb == "call" || verb == "paint") {
            const Entity* b = verb == "call" ? mine(Type::Hearth) : mine(Type::Cave) ? mine(Type::Cave) : mine(Type::SpiritPole);
            if (!b) return fail(verb == "call" ? "there is no hearth" : "you need a cave of your own, or a spirit pole");
            w.apply({.kind = verb == "call" ? Command::Call : Command::Paint, .player = kMe, .units = {b->id}});
            hear();
            if (news.size() == before) news += "  ok: " + text + "\n";
            return;
        }
        if (verb == "child" || verb == "hunter" || verb == "learn" || verb == "rally") {
            in >> what;
            what = lower(what);
            if (verb == "hunter" && !what.empty()) news += "  note: hunter takes no name, the nearest free gatherer to the lodge goes\n";
            Type place = verb == "hunter" ? Type::Lodge : Type::Hearth;
            if (verb == "learn") {
                const auto it = std::find_if(std::begin(kTechWords), std::end(kTechWords), [&](const char* t) { return what == t; });
                if (it == std::end(kTechWords)) return fail("no such knowledge");
                c.kind = Command::Research;
                c.tech = static_cast<Tech>(it - std::begin(kTechWords));
                place = def(c.tech).at;
            } else if (verb == "rally") {
                if (!point(what)) return fail("where? x,y");
                c.kind = Command::Rally;
                if (const Entity* l = mine(Type::Lodge)) c.units.push_back(l->id);
            } else {
                c.kind = Command::Train;
                c.type = verb == "child" ? Type::Gatherer : Type::Hunter;
            }
            const Entity* b = mine(place);
            if (!b) return fail(std::string("needs a finished ") + def(place).name);
            c.units.insert(c.units.begin(), b->id);
            w.apply(c);
            hear();
            if (news.size() == before) news += "  ok: " + text + "\n";
            return;
        }
        std::string far;
        in >> who >> what >> where >> far;
        c.units = people(who);
        if (c.units.empty()) return;
        what = lower(what);
        if (verb == "gather" || verb == "help" || verb == "settle" || verb == "hunt" || verb == "push") {
            if (what.empty() && verb == "push") what = "boulder";
            if (what.empty() && verb == "settle") what = "cave";
            const Entity* t = thing(what, verb == "hunt");
            if (!t) return fail("you know of no such thing");
            c.kind = Command::Target;
            c.target = t->id;
            if (verb == "settle" && t->owner == kMe) { c.kind = Command::Move; c.at = t->pos + Vec2{2, 2}; news += "  the cave is yours already, they go to it\n"; }
            news += "  " + who + " -> " + nameOf(t->id) + " at " + at(t->pos) + "\n";
        } else if (verb == "build") {
            c.kind = Command::Build;
            c.type = typeNamed(what);
            if (!isBuilding(c.type)) return fail("build what?");
            if (isLine(c.type) || c.type == Type::Level) {
                if (!point(far)) return fail("from where to where? x,y x,y");
                c.to = c.at;
                if (!point(where)) return fail("from where to where? x,y x,y");
                const std::vector<Tile> sites = w.plan(kMe, c.type, c.at, c.to);
                if (sites.empty()) return fail("nothing to do there, or too steep, wet, occupied or unexplored");
                news += "  " + std::to_string(sites.size()) + " of " + std::to_string(World::layout(c.type, c.at, c.to).size()) + " tiles\n";
                w.apply(c);
                hear();
                return;
            }
            if (where.empty()) {
                const Tile h = tileOf(home());
                Fixed best = 1000;
                for (int y = -12; y <= 12; ++y)
                    for (int x = -12; x <= 12; ++x) {
                        const Tile t{h.x + x, h.y + y};
                        const Fixed d = length({x, y});
                        if (d < 3 || d >= best || !Map::inside(t) || !w.canPlace(kMe, c.type, World::cornerFor(c.type, center(t)))) continue;
                        best = d;
                        c.at = center(t);
                    }
                if (best == Fixed(1000)) return fail("no free spot near the hearth");
            } else if (!point(where)) return fail("where? x,y");
            if (!w.canPlace(kMe, c.type, World::cornerFor(c.type, c.at))) {
                Fixed best = 6;
                Vec2 spot;
                for (int y = -5; y <= 5; ++y)
                    for (int x = -5; x <= 5; ++x)
                        if (const Vec2 p = c.at + Vec2{x, y}; length({x, y}) < best && w.canPlace(kMe, c.type, World::cornerFor(c.type, p))) { best = length({x, y}); spot = p; }
                if (best == Fixed(6)) return fail("too steep, wet, occupied or unexplored, and nowhere better close by");
                c.at = spot;
            }
            if (!w.player(kMe).canPay(w.costOf(kMe, c.type))) return fail("cannot pay for it");
            news += "  building a " + what + " at " + at(c.at) + "\n";
        } else if (verb == "move" || verb == "march") {
            if (!point(what)) return fail("where? x,y");
            c.kind = verb == "move" ? Command::Move : Command::AttackMove;
        } else if (verb == "burn") {
            if (!point(what)) return fail("where? x,y");
            c.kind = Command::Kindle;
            const char* to = bearing({}, w.wind());
            news += std::string("  the wind blows to the ") + to + "\n";
        } else if (verb == "rest") c.kind = Command::Rest;
        else if (verb == "stop") c.kind = Command::Stop;
        else if (verb == "hold") c.kind = Command::Hold;
        else return fail("no such order, see playtest --help");
        w.apply(c);
        hear();
        if (news.size() == before) news += "  ok: " + text + "\n";
    }

    void report() {
        const Player& p = w.player(kMe);
        std::ostringstream o;
        o << hour(w) << (w.night() ? " NIGHT" : "") << (w.winter() ? " WINTER" : "") << ", " << w.temperature(home()) << " degrees where your people are. Played "
          << w.now() / kTicksPerSecond / 60 << " min.\n";
        o << "food " << p.eats() << " (cooked " << p.food << ", berries " << p.berries << ", roots " << p.roots << ", nuts " << p.nuts << ", dried " << p.dried << ", fat " << p.parts.fat << ")  raw meat " << p.raw << (w.cold(kMe) ? " (" + std::to_string(w.cold(kMe)) + " of it in pits)" : "") << "  wood " << p.wood << " (a winter day burns " << w.burns(kMe) << ")  flint " << p.stone << "  people " << p.pop << "/" << p.popCap
          << "  (the evening meal at 17:45 takes " << w.mealFor(kMe) << " food)\n";
        o << "hides " << p.parts.hide << "  furs " << p.parts.fur << "  bones " << p.parts.bone << "  ivory " << p.parts.ivory << "  beads " << p.beads << "  the rivals think of you: " << w.player(2).regard << (w.player(2).friends ? " (friends)" : "") << "\n";
        if (w.map().kind == Land::Crossing) {
            const Vec2 to = center(w.map().start[2]);
            o << "JOURNEY: the good land lies to the " << bearing(home(), to) << ", " << distance(home(), to).floor() << " tiles away. " << p.farthest << "% of the way, " << p.there << " of " << p.pop << " there";
            if (p.marching) o << ". On the march: load " << (w.laden(kMe) * 100).floor() << "%, embers live " << p.embers / kTicksPerSecond << " s";
            o << (w.storm() > 0 ? ". STORM on the heights" : "") << "\n";
            if (!p.marching && !p.arrived && p.farthest < 5) o << "The elders: over the high pass it is short, but nothing burns there and storms come from noon to late evening; sleep below it,\n  leave at first light. Through the gorge by the water it is warmer and longer, and wolves, bears and lions live there.\n";
        }
        if (!income.empty()) {
            o << "brought home just now:";
            for (const auto& [from, n] : income) o << "  " << lower(from) << " " << n;
            o << "\n";
        }
        if (p.owed) o << "HUNGRY: owes " << p.owed << " food, " << (p.hungry > 1 ? "people are STARVING: they lose health until half a meal is paid off" : "people are weak; a second evening like this and they waste away") << "\n";
        if (p.unburied) o << "UNBURIED DEAD: " << p.unburied << " (somebody goes by daylight if they lie near), grief does not fade before\n";
        if (p.grief) o << "MOURNING for " << p.grief / kTicksPerSecond << " s more: slower work\n";
        if (!p.fallen.empty()) {
            o << "the dead:";
            for (int i : p.fallen) o << ' ' << kNames[p.lives[static_cast<size_t>(i)].name] << " (" << fate(p.lives[static_cast<size_t>(i)].end) << (farewell(p, i).empty() ? "" : "; ") << farewell(p, i) << ')';
            o << '\n';
        }
        o << "known:";
        for (size_t i = 0; i < p.tech.size(); ++i) if (p.tech[i]) o << ' ' << kTechWords[i];
        o << "\n\nPEOPLE\n";
        for (const Entity& e : w.entities()) {
            if (e.owner != kMe || !isHuman(e.type)) continue;
            o << "  " << kNames[e.name] << (w.child(e) ? " (child)" : e.type == Type::Hunter ? " (hunter)" : "") << " at " << at(e.pos) << ": " << taskName(e.task);
            if (const Entity* t = w.find(e.target)) o << " -> " << nameOf(t->id);
            o << ", hp " << e.hp << "/" << def(e.type).hp;
            if (const std::string kin = kinOf(p, e.life); !kin.empty()) o << ", " << kin;
            if (e.missing > w.now()) o << ", MOURNS, works half as fast";
            if (e.warmth < 700) o << ", warmth " << e.warmth / 10 << "%";
            if (e.tired > 250) o << (e.tired > 850 ? ", SPENT" : e.tired > 550 ? ", weary" : ", tired");
            if (e.sick) o << ", ILL " << e.sick / kTicksPerSecond << " s";
            if (e.cargo) o << ", carries " << e.cargo << (e.hasLoot() ? " stolen" : "") << (e.cargoRes == Res::Wood ? " wood" : e.cargoRes == Res::Stone ? " flint" : " food");
            if (e.downed()) o << ", dies in " << (static_cast<int>(e.diesAt()) - static_cast<int>(w.now())) / kTicksPerSecond << " s";
            o << '\n';
        }
        o << "BUILDINGS\n";
        std::map<std::pair<Type, bool>, int> lines;
        std::set<Type> open;
        for (const Entity& e : w.entities()) {
            if (e.owner != kMe || !isBuilding(e.type)) continue;
            if (isBarrier(e.type) || isEarthwork(e.type)) {
                ++lines[{e.type, e.built()}];
                if (isBarrier(e.type) && e.built()) if (const auto way = w.wayRound(e); way && !way->empty()) open.insert(e.type);
                continue;
            }
            o << "  #" << e.id.v << ' ' << def(e.type).name << " at " << at(e.pos);
            if (!e.built()) o << ", " << std::max(e.progress, 0) * 100 / def(e.type).makeTicks << "% built";
            if (e.type == Type::TrapPit && e.built()) o << (e.amount ? ", OPEN" : ", covered");
            if (e.type == Type::RoastPit && e.built()) o << (e.amount ? ", " + std::to_string(e.amount) + " meat under the earth" : e.fuel ? ", heating its stones" : "");
            if (e.hp < def(e.type).hp) o << ", hp " << e.hp << "/" << def(e.type).hp;
            if (e.type == Type::Hearth || e.type == Type::Campfire) o << (e.lit() ? ", fire has " + std::to_string(e.fuel) + "/" + std::to_string(fuelRoom(e.type)) + " wood" : ", FIRE IS OUT");
            for (const Job& j : e.queue) o << ", making " << (j.unit != Type::None ? (j.unit == Type::Hunter ? "hunter" : "child") : def(j.tech).name);
            if (!e.queue.empty()) o << " (first: " << e.queue[0].ticks / kTicksPerSecond << " s done)";
            o << '\n';
        }
        for (const auto& [what, n] : lines)
            o << "  " << n << " tiles of " << lower(def(what.first).name) << (!what.second ? ", not finished" : !isBarrier(what.first) ? "" : open.contains(what.first) ? (what.first == Type::Fence ? ", herds can walk round it" : ", strangers can walk round it") : ", closed") << '\n';
        o << "IN SIGHT OR REMEMBERED (nearest to the hearth first, distance in tiles)\n";
        std::map<std::pair<int, bool>, std::vector<const Entity*>> seen;
        for (const Entity& e : w.entities())
            if (e.owner != kMe && knows(w, e)) seen[{index(e.type), e.owner != 0}].push_back(&e);
        for (auto& [key, list] : seen) {
            std::sort(list.begin(), list.end(), [&](const Entity* a, const Entity* b) { return distance(a->pos, home()) < distance(b->pos, home()); });
            o << "  " << (key.second ? "RIVAL " : "") << def(static_cast<Type>(key.first)).name << " x" << list.size() << ":";
            for (size_t i = 0; i < list.size() && i < 4; ++i) {
                const Entity& e = *list[i];
                o << "  #" << e.id.v << " at " << at(e.pos) << " (" << distance(e.pos, home()).floor() << " away";
                if (isResource(e.type)) o << ", " << e.amount << " left";
                else if (e.type == Type::Cave) o << (w.denned(e) && w.visible(kMe, tileOf(e.pos)) ? ", something lives in it" : e.owner ? "" : ", free or unknown");
                else if (def(e.type).hp) o << ", hp " << e.hp;
                if (isAnimal(e.type) && e.task == Task::Attack) o << ", ATTACKING";
                if (isAnimal(e.type) && e.task == Task::Menace) o << ", THREATENING";
                o << ")";
            }
            o << '\n';
        }
        news += o.str();
    }

    void chart() {
        // One character is two by two tiles; the most telling thing in it wins.
        news += "each character is 2x2 tiles; column c, row r is x=2c, y=2r. H hearth, B building, R rival, @ people, # fence, T forest, b berries, f flint, s fish, r cattails, n hazel, A animal, ~ water, . open, blank unknown\n";
        for (int r = 0; r < Map::N; r += 2) {
            std::string line;
            for (int q = 0; q < Map::N; q += 2) {
                const Tile t{q, r};
                line += !w.explored(kMe, t) ? ' ' : w.map().water(t) ? '~' : '.';
            }
            for (const Entity& e : w.entities()) {
                if (!knows(w, e) || tileOf(e.pos).y / 2 * 2 != r) continue;
                char& c = line[static_cast<size_t>(tileOf(e.pos).x / 2)];
                const char n = e.owner == 2 ? 'R' : isHuman(e.type) ? '@' : e.type == Type::Hearth ? 'H' : isBarrier(e.type) ? '#' : isBuilding(e.type) ? 'B' : isAnimal(e.type) ? 'A' :
                               e.type == Type::Tree ? 'T' : e.type == Type::BerryBush ? 'b' : e.type == Type::Flint ? 'f' : e.type == Type::Shoal ? 's' : e.type == Type::Reeds ? 'r' : e.type == Type::Hazel ? 'n' : c;
                const std::string rank = " .~#TbfsAB@HR";
                if (rank.find(n) > rank.find(c)) c = n;
            }
            line.erase(line.find_last_not_of(' ') + 1);
            if (!line.empty()) news += (r < 10 ? "  " : r < 100 ? " " : "") + std::to_string(r) + " " + line + "\n";
        }
    }
};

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

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]) == "--help") { std::fputs(kHelp, stdout); return argc < 2; }
    const std::string first = argv[1];
    if (first == "replay" && argc > 2) return replay(argv[2], argc > 4 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : UINT32_MAX, argc > 4 ? argv[4] : nullptr);
    if (first == "cross") return cross(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3);
    if (first == "north") return north(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3 ? std::clamp(std::atoi(argv[3]), 0, kFarthest) : 0, argc > 4);
    if (first == "balance") return balance(argc > 2 ? std::atoi(argv[2]) : 8, argc > 3 ? std::atoi(argv[3]) : 6, argc > 4, argc > 4 && std::string(argv[4]) == "generous");
    const bool fresh = first == "new";
    if (argc < 3) { std::fputs(kHelp, stdout); return 1; }
    const std::string file = fresh ? argv[2] : argv[1];
    std::optional<Game> g;
    if (fresh) g.emplace(Game{World(argc > 3 ? std::strtoull(argv[3], nullptr, 10) : 1, argc > 4 && std::string(argv[4]) == "crossing" ? Land::Crossing : Land::Valley, std::string(argv[argc - 1]) == "gentle", argc > 5 && std::string(argv[4]) == "north" ? std::clamp(std::atoi(argv[5]), 0, kFarthest) : 0)});
    else {
        std::optional<Saved> s = readSave(file);
        if (!s) { std::printf("cannot read %s\n", file.c_str()); return 1; }
        g.emplace(Game{std::move(s->world)});
        for (size_t i = 0; i + 12 <= s->extra.size(); i += 12) {
            uint64_t key = 0;
            uint32_t when = 0;
            for (size_t k = 0; k < 8; ++k) key |= uint64_t{s->extra[i + k]} << (8 * k);
            for (size_t k = 0; k < 4; ++k) when |= uint32_t{s->extra[i + 8 + k]} << (8 * k);
            g->said[key] = when;
        }
        g->rival.remember(s->rival);
    }
    std::string orders = fresh ? "" : argv[2];
    std::stringstream in(orders);
    for (std::string one; std::getline(in, one, ';');) {
        if (g->dropped) g->news += "  (not carried out because of the alarm:" + one + ")\n";
        else g->order(one);
    }
    std::fputs(g->news.c_str(), stdout);
    g->news.clear();
    if (orders.find("look") == std::string::npos && orders.find("map") == std::string::npos) {
        g->report();
        std::printf("\n%s", g->news.c_str());
    }
    std::ofstream log(file + ".log", std::ios::app);
    log << hour(g->w) << " | " << orders << '\n';
    std::vector<uint8_t> heard;     // so that one long fight is one alarm, however many calls it takes
    for (const auto& [key, when] : g->said) {
        if (g->w.now() - when > 1200) continue;
        for (int k = 0; k < 8; ++k) heard.push_back(static_cast<uint8_t>(key >> (8 * k)));
        for (int k = 0; k < 4; ++k) heard.push_back(static_cast<uint8_t>(when >> (8 * k)));
    }
    if (!writeSave(file, g->w, g->rival.memory(), heard)) { std::printf("cannot write %s\n", file.c_str()); return 1; }
    return 0;
}
