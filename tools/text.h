// The game in words: what a player without eyes is told, and what they can order. For people and agents one call at a time, for scripts over a
// pipe (serve.h). It tells what the screen would show and nothing else, so whoever plays like this knows no more than somebody with a mouse.
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include "facts.h"
#include "leader.h"
#include "game/words.h"
#include "sim/archive.h"
#include "sim/journal.h"
#include "sim/world.h"

namespace text {
using namespace sim;
inline constexpr int kMe = 1;
inline std::string goods(Type sign) { return sign == Type::Tree ? " wood" : sign == Type::Flint ? " flint" : " food"; }

struct Named { const char* word; Type type; };
inline constexpr Named kThings[] = {
    {"berries", Type::BerryBush}, {"berry", Type::BerryBush}, {"bush", Type::BerryBush}, {"wood", Type::Tree}, {"tree", Type::Tree}, {"trees", Type::Tree},
    {"flint", Type::Flint}, {"stone", Type::Flint}, {"fish", Type::Shoal}, {"shoal", Type::Shoal}, {"roots", Type::Reeds}, {"cattails", Type::Reeds}, {"nuts", Type::Hazel}, {"hazel", Type::Hazel}, {"snare", Type::Snare}, {"snares", Type::Snare}, {"meat", Type::Carcass}, {"carcass", Type::Carcass},
    {"hut", Type::Hut}, {"rack", Type::DryingRack}, {"stockpile", Type::Stockpile}, {"campfire", Type::Campfire}, {"lodge", Type::Lodge}, {"hearth", Type::Hearth}, {"cave", Type::Cave},
    {"frame", Type::HideFrame}, {"workshop", Type::Workshop}, {"smokehouse", Type::Smokehouse}, {"bonehouse", Type::BoneHouse}, {"pole", Type::SpiritPole},
    {"pit", Type::StoragePit}, {"trap", Type::TrapPit}, {"roast", Type::RoastPit}, {"earthhouse", Type::EarthHouse}, {"fence", Type::Fence}, {"palisade", Type::Palisade}, {"gate", Type::Gate}, {"ditch", Type::Ditch}, {"level", Type::Level},
    {"deer", Type::Deer}, {"wolf", Type::Wolf}, {"lion", Type::Lion}, {"bear", Type::Bear}, {"mammoth", Type::Mammoth}, {"seal", Type::Seal}, {"boulder", Type::Boulder}};
inline constexpr const char* kTechWords[] = {"axe", "baskets", "hooks", "furs", "atlatl", "toolage", "coats", "boots", "shields", "picks", "harpoons", "flute", "figures", "grindstone", "boiling", "palisades", "lamps"};

inline Type typeNamed(const std::string& s) {
    for (const Named& n : kThings) if (s == n.word) return n.type;
    return Type::None;
}
inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline std::string at(Vec2 p) {
    char b[32];
    std::snprintf(b, sizeof b, "%d,%d", p.x.floor(), p.y.floor());
    return b;
}
inline std::string hour(const World& w) {
    const int minutes = static_cast<int>(int64_t{w.dayTick()} * 1440 / kDayTicks);
    char b[48];
    std::snprintf(b, sizeof b, "day %d %02d:%02d", w.day(), minutes / 60, minutes % 60);
    return b;
}
inline const char* taskName(Task t) {
    constexpr const char* names[] = {"idle", "walking", "gathering", "carrying home", "building", "attacking", "fleeing", "warming up", "resting", "tending", "learning", "DOWN, bleeding", "heaving a boulder", "setting a fire", "at the evening meal", "painting", "stringing beads", "carrying a gift to the rivals", "burying the dead", "standing by a grave", "standing together", "at the meeting fire", "threatening"};
    static_assert(std::size(names) == static_cast<size_t>(Task::Menace) + 1);
    return names[static_cast<size_t>(t)];
}
inline bool knows(const World& w, const Entity& e) {   // what the screen would show
    const Tile t = tileOf(e.pos);
    if (e.type == Type::None || !Map::inside(t)) return false;
    const bool moves = isMobile(e.type) || e.type == Type::Carcass;
    return e.owner == kMe || (w.explored(kMe, t) && (!moves || w.visible(kMe, t)));
}

struct Game {
    World w;
    Bot rival{2};
    Bot::Memory plans;              // of the computer, when it leads this tribe for a while
    uint32_t led = UINT32_MAX;      // ... and when it last did
    std::optional<Leader> guide;    // ... and across the mountains
    int until = 0;                  // the last day of a test; 0: as long as they live
    Journal* journal = nullptr;     // for `led`: how much the computer had to say
    Facts facts;
    std::map<int, std::string> asOf;    // the facts at the end of these days, once they are over
    std::string news;
    bool alarm = false;
    bool dropped = false;           // an alarm cut the list of orders short

    bool over() const { return !w.player(kMe).alive || w.player(kMe).arrived || (until && w.day() > until); }
    void give(const Command& c) { w.apply(c); facts.order(); facts.answer(w); }

    std::string nameOf(Id id) const {
        const Entity* e = w.find(id);
        return !e ? "someone" : isHuman(e->type) ? kNames[e->name] : def(e->type).name;
    }
    // Who has been told to go to the meeting.
    std::string chosen() const {
        std::string all;
        for (const Id id : w.meeting().going) if (const Entity* e = w.find(id); e && e->owner == kMe) all += (all.empty() ? "" : ", ") + nameOf(id);
        return all;
    }
    std::string single() const {    // "Reva (woman, 2 there might suit), ..."
        std::string all;
        for (const Id id : w.unmarried(kMe)) if (const Entity* e = w.find(id)) all += (all.empty() ? "" : ", ") + nameOf(id) + (her(e->name) ? " (woman, " : " (man, ") + game::chances(w, *e) + ")";
        return all;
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
            else if (e.kind == Event::Death && e.player != kMe && isAnimal(e.type) && w.find(e.who) && w.find(e.who)->owner == kMe) s = "a " + lower(def(e.type).name) + " is dead at " + at(e.at) + ", killed by " + nameOf(e.who);
            else if (e.kind == Event::Death && e.player && e.player != kMe && e.type == Type::Hearth && w.visible(kMe, tileOf(e.at))) s = "the hearth of the rivals has fallen; as long as they live they can build another";
            else if (e.player != kMe) continue;
            else switch (e.kind) {
                case Event::Born: s = nameOf(e.target) + " is born, " + kinOf(w.player(kMe), w.find(e.target)->life); break;
                case Event::Paired: s = nameOf(e.who) + " and " + nameOf(e.target) + " are a couple now"; break;
                case Event::Grown: s = nameOf(e.target) + " is grown"; break;
                case Event::Trained: s = nameOf(e.who) + " is now a hunter"; break;
                case Event::Downed: s = "! " + nameOf(e.target) + " has fallen at " + at(e.at) + " (" + (w.find(e.who) ? nameOf(e.who) : e.value ? "HUNGER" : e.cause == Cause::Trunk ? "a FALLING TREE" : e.cause == Cause::Rock ? "a BOULDER" : e.cause == Cause::Fire ? "FIRE" : e.cause == Cause::Fall ? "A FALL" : e.cause == Cause::Cold ? "THE COLD" : "illness") + "), " + (e.cause == Cause::Cold ? "only a fire can save them: whoever is near carries them there, if one burns; else build a campfire beside them" : "45 s to save them"); bad = true; break;
                case Event::Saved: s = nameOf(e.target) + " is saved"; break;
                case Event::Pitfall: s = isHuman(e.type) ? "a rival has fallen into your trap pit at " + at(e.at) : e.value ? "a mammoth has broken through your trap pit at " + at(e.at) : "a " + lower(def(e.type).name) + " is in your trap pit at " + at(e.at) + ": gather WHO snares, and it is seen to"; break;
                case Event::Escaped: s = "the " + (isHuman(e.type) ? "rival" : lower(def(e.type).name)) + " has got out of the pit at " + at(e.at); break;
                case Event::Unearthed: s = "the roasting pit is opened: " + std::to_string(e.value) + " food"; break;
                case Event::Breached: s = "! your " + lower(def(e.type).name) + " is broken through at " + at(e.at); bad = e.type != Type::Fence; break;
                case Event::Death: if (isBarrier(e.type)) break; s = isHuman(e.type) ? "! " + std::string(kNames[e.value]) + " is dead" : "! " + std::string(def(e.type).name) + " destroyed" + (e.cause == Cause::None ? "" : std::string(" by ") + fate(e.cause)); bad = true; break;
                case Event::TakenDown: {
                    const std::string back = game::backAs(e.value, e.flint, e.parts);
                    s = "your " + lower(def(e.type).name) + (e.type == Type::Campfire && e.who ? " is put out" : e.who ? " is taken down" : " is given up") + (back.empty() ? "" : ", back in the store: " + back);
                    break;
                }
                case Event::Crushed: if (isBarrier(e.type)) break; s = "! your " + lower(def(e.type).name) + " is hit by " + fate(e.cause) + " and needs mending (-" + std::to_string(e.value) + ")"; break;
                case Event::Sick: s = nameOf(e.target) + (w.find(e.target) && w.child(*w.find(e.target)) ? " (child) has a fever: " + (e.who ? nameOf(e.who) + " goes to sit with them" : std::string("send an adult to sit with them by the fire (help WHO NAME)")) : " is ill"); bad |= w.find(e.target) && w.child(*w.find(e.target)); break;
                case Event::Freezing: if (quiet(e, 600)) s = "! " + nameOf(e.target) + " is freezing", bad = true; break;
                case Event::FireOut: s = "! a fire went out at " + at(e.at); bad = true; break;
                case Event::FireLit: s = "fire lit at " + at(e.at); break;
                case Event::LowFire: s = "! no wood left, the fire at " + at(e.at) + " is burning down" + (w.player(kMe).parts.bone ? ", soon it will burn your bones" : ""); bad = true; break;
                case Event::NoWork: s = nameOf(e.target) + " finds no more " + lower(def(e.type).name) + " within reach; there may be some further off, see look"; break;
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
                case Event::Willing: s = nameOf(e.who) + (e.value == Command::Give ? " sets out for the neighbours with the gift" : e.value == Command::Train ? " goes to learn the spear" : " goes about it"); break;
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
                case Event::Aged: s = nameOf(e.target) + " is old now: slower on the way, too old for children, the best of tellers"; break;
                case Event::Fading: s = nameOf(e.target) + " is very old and will hardly see another evening after the next; call everybody to the fire that evening"; break;
                case Event::Meeting:
                    if (w.meeting().said[kMe] == w.day() && e.value) {
                        const game::Party p = game::partyOf(w, kMe);
                        const auto list = [&](const std::vector<Id>& who) { std::string all; for (const Id id : who) all += (all.empty() ? "" : ", ") + nameOf(id); return all; };
                        s = !p.all() ? "the tribes meet today at " + game::placeOf(w) + "; ours stay at home" : p.way.empty() ? "" : list(p.way) + ": on the way to " + game::placeOf(w) + ", away until the evening";
                        if (!p.home.empty()) s += (s.empty() ? "" : "; ") + list(p.home) + ": held up (ill, hurt or needed), will follow by themselves as soon as they can";
                        break;
                    }
                    if (w.unmarried(kMe).empty()) break;
                    s = "! today the tribes meet at " + game::placeOf(w) + ", " + at(e.at) + ". Without a partner: " + single() + (e.value ? ". Say who goes: meet all, meet NAME,NAME or meet nobody; they are away until the evening" : ". But the others will not come: they have not forgotten what was done to them");
                    bad = e.value;
                    break;
                case Event::Eve:
                    s = "tomorrow the tribes meet at " + game::placeOf(w) + ", " + at(e.at) + ", " + std::to_string(distance(home(), e.at).floor()) + " tiles " + bearing(home(), e.at) + " of the hearth";
                    if (w.unmarried(kMe).empty()) { s += "; everybody here has a partner, or is too young or too old"; break; }
                    if (const Meeting& m = w.meeting(); m.said[kMe] == w.soonMeeting()) {       // settled before anybody asked
                        const std::string who = chosen();
                        s += who.empty() ? ". Yours stay at home, as you said" : ". " + who + " will go, as you said";
                        break;
                    }
                    s = "! " + s + ". Without a partner: " + single() + (e.value ? "" : ". As things stand the others will not come: they have not forgotten what was done to them") + ". Say now or tomorrow who goes: meet all, meet NAME,NAME or meet nobody. They set out by themselves in the morning";
                    bad = e.value;
                    break;
                case Event::Courting:
                    s = "! " + nameOf(e.who) + " and " + nameOf(e.target) + " of the neighbours want to live together: wed here (" + nameOf(e.target) + " comes to us" + shut(e.target) + "), wed there (" + nameOf(e.who) + " leaves us" + shut(e.who) + ") or wed no; otherwise what is fair happens in " + std::to_string((w.meeting().until > w.now() ? w.meeting().until - w.now() : 0) / kTicksPerSecond) + " s";
                    bad = true;
                    break;
                case Event::Moved: s = nameOf(e.target) + " has gone to live with " + nameOf(e.who) + " at the neighbours' fire"; break;
                case Event::SetOut: s = nameOf(e.who) + " has set out for the meeting now"; break;
                case Event::CalledOff: s = nameOf(e.who) + " does as you say and will not go to the meeting any more"; break;
                case Event::Parted: {
                    const std::vector<game::Outcome> all = game::outcomeOf(w, kMe);
                    s = "the meeting is over";
                    if (!all.empty()) s += ". " + game::outcomeTitle(all) + ".";
                    for (const game::Outcome& o : all) s += " " + o.text;
                    break;
                }
                case Event::Deposit: income[def(e.type).name] += e.value; break;
                case Event::Packed: s = "the camp is packed, " + std::to_string(e.value) + " goods stay behind"; break;
                case Event::Slipped: s = "! " + nameOf(e.target) + " slips at " + at(e.at); break;
                case Event::Tumbled: if (e.value > 0) s = nameOf(e.target) + " falls and is hurt by " + std::to_string(e.value); break;
                case Event::StormComing: s = "! clouds gather over the heights: a storm until late evening"; bad = true; break;
                case Event::ColdEmbers: s = "! the embers have died, a new fire takes five times as long"; bad = true; break;
                case Event::North: s = "*** you have walked to " + landName(e.value) + ", " + std::to_string(kNorth[e.value].latitude) + " degrees north. Build a hearth: the elders point to " + at(e.at); bad = true; break;
                case Event::Endured: s = "*** THE SUN IS BACK OVER THE END OF THE LAND. " + std::to_string(e.value) + " PEOPLE HAVE LIVED THROUGH THE LONG NIGHT ***"; bad = true; break;
                case Event::NoFat: if (quietAll(e, 600)) s = "! the last fat is in the lamps", bad = true; break;
                case Event::Arrived: s = "*** ALL " + std::to_string(e.value) + " HAVE REACHED THE GOOD LAND ***"; bad = true; break;
                case Event::Denied: {
                    constexpr const char* why[] = {"", "cannot pay for it", "no room to sleep: build a hut; but thirty people are the most a tribe can be", "cannot be built there", "not possible now", "needs a grown, healthy gatherer", "nothing to gather there at this time of year", "a beast lives in that cave, drive it out first", "forest bars the direct way, they are taking a VERY long way round", "something else must be learned first (see --help)", "they cannot get there", "nothing dry enough to burn there", "eight snares and eight trap pits are the most a tribe can look after", "no hare comes there: 6 tiles from buildings, 4 from other snares", "they have lost heart; until they recover they obey only move and rest", "everything worth telling is painted already", "too late for this evening", "nobody knows where the rivals live: explore, or wait for the morning of day 3", "the ground is frozen, digging takes four times as long unless a campfire burns close by", "no mother for a child now: each has a small one in her arms, or there is no couple", "first live through a winter here", "too late in the year, leave in the thaw or in summer", "somebody cannot walk, or a child is ill", "they have given us somebody already, now it is our turn", "everybody has a partner, or is too young or too old", "a tribe of fewer than ten that is also the smaller one does not have to spare anybody", "it would close the last way out between the houses: leave a gap", "children gather plants and look after the snares, everything else is kept away from them", "there is no meeting today or tomorrow: they are in the thaw and in autumn, and you are told the day before", "nobody builds where the tribes meet", "it is your only hearth, without it there is no camp", "nobody takes down a mountain", "only a fire helps against the cold, and none is burning: build a campfire beside them"};
                    static_assert(std::size(why) == static_cast<size_t>(Deny::NoFire) + 1);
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
    std::string shut(Id mover) const {          // an answer that is not open to them, and why
        const bool ours = w.find(mover) && w.find(mover)->owner == kMe;
        switch (w.canWed(mover)) {
            case Deny::None: return "";
            case Deny::Few: return ours ? ": NOT POSSIBLE, we are fewer than ten and fewer than they are" : ": NOT POSSIBLE, they are fewer than ten and fewer than we are";
            case Deny::Turn: return ours ? ": NOT POSSIBLE, one of ours has gone to them already, now it is their turn" : ": NOT POSSIBLE, they have given us somebody already, now it is our turn";
            default: return ": NOT POSSIBLE";
        }
    }
    std::string attacker(Id victim) const {
        for (const Entity& e : w.entities()) if (e.target == victim && e.task == Task::Attack && e.owner != kMe) return (e.owner ? "a rival " : "a ") + lower(def(e.type).name);
        return "something";
    }
    std::set<uint32_t> pupils;               // who is learning the spear
    bool counted = false;                    // ... already when the game was loaded
    void count() {
        if (!std::exchange(counted, true)) for (const Entity& e : w.entities()) if (e.type != Type::None && e.owner == kMe && e.task == Task::Learn) pupils.insert(e.id.v);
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
            pass();
            if (alarm && !stubborn) { news += "  (stopped waiting after " + std::to_string(i / kTicksPerSecond) + " s)\n"; dropped = true; return; }
            if (over()) { dropped = true; return; }
        }
    }

    // The computer leads: LEAD 5 for five seconds, then nobody gives orders until it is asked again.
    void lead(int s, const std::set<std::string>& how) {
        Bot leader(kMe, !how.contains("calm"), how.contains("generous"), how.contains("rash") ? 2 : how.contains("north") ? 1 : 0);
        leader.remember(plans);
        leader.fresh = w.now() != led;      // or it would depend on the second at which one asks whether it ever trains a hunter
        for (int i = 0; i < s * kTicksPerSecond && !over(); ++i) {
            const size_t before = journal ? journal->orders.size() : 0;
            leader.think(w);
            for (size_t k = before; journal && k < journal->orders.size(); ++k) facts.order(true);
            pass();
        }
        plans = leader.memory();
        led = w.now();
    }
    void pass() {
        count();
        rival.think(w);
        const int north = w.north();
        w.tick();
        if (w.north() != north) rival = Bot(2);         // other people live there, as in the game
        for (const Entity& e : w.entities()) {
            if (e.type == Type::None || e.owner != kMe || !isHuman(e.type)) continue;
            const bool now = e.task == Task::Learn, before = pupils.contains(e.id.v);
            if (now && !before) pupils.insert(e.id.v), news += "  [" + hour(w) + "] " + nameOf(e.id) + " goes to the lodge to learn the spear; any other order calls them away\n";
            if (!now && before) pupils.erase(e.id.v), news += e.type == Type::Hunter ? "" : "  [" + hour(w) + "] " + nameOf(e.id) + " has not finished learning the spear\n";
        }
        for (auto& [day, then] : asOf) if (then.empty() && (w.day() > day || !w.player(kMe).alive)) then = facts.json(w);       // before anything of the next day
        facts.see(w);
        hear();
    }

    std::vector<Id> people(const std::string& who) {
        std::vector<Id> out;
        std::stringstream in(lower(who));
        for (std::string one; std::getline(in, one, ',');) {
            bool any = false;
            for (const Entity& e : w.entities()) {
                if (e.owner != kMe || !isHuman(e.type)) continue;
                const bool hit = one == "all" || lower(kNames[e.name]) == one || one == "#" + std::to_string(e.id.v) || (one == "idle" && e.task == Task::Idle) ||
                                 (one == "gatherers" && e.type == Type::Gatherer) || (one == "hunters" && e.type == Type::Hunter) ||
                                 (one == "kids" && w.child(e)) || (one == "grown" && !w.child(e));
                if (hit) { out.push_back(e.id); any = true; }
            }
            if (!any) news += one == "idle" ? "  ? nobody is idle just now\n" : one == "kids" ? "  ? there are no children\n" : one == "hunters" ? "  ? there are no hunters\n" : "  ? nobody called '" + one + "'\n";
        }
        return out;
    }
    // Nearest to `from`: to the hearth, or to whoever goes hunting, or to a place that was named.
    const Entity* thing(const std::string& s, bool hunted, Vec2 from) {
        if (s[0] == '#') {
            const Entity* e = w.find(Id{static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 10))});
            return e && knows(w, *e) ? e : nullptr;
        }
        for (const Entity& e : w.entities()) if (e.owner == kMe && isHuman(e.type) && lower(kNames[e.name]) == s) return &e;
        const Type t = typeNamed(s);
        if (t == Type::None || isAnimal(t) != hunted) return nullptr;
        const Entity* best = nullptr;
        const Entity* walker = nullptr;
        for (const Entity& e : w.entities()) if (!walker && e.owner == kMe && isHuman(e.type) && !e.downed()) walker = &e;
        bool open = false;                                                  // the nearest one that somebody can walk to; or, if there is none, the nearest
        for (const Entity& e : w.entities())
            if ((isTrap(t) ? isTrap(e.type) && e.owner == kMe && e.built() : e.type == t) && knows(w, e) && (e.amount > 0 || isTrap(t) || isAnimal(t) || t == Type::Cave || t == Type::Boulder)) {
                const bool can = !walker || w.reachable(walker->pos, e, peopleOf(kMe));
                if (best && (open != can ? open : distance(e.pos, from) >= distance(best->pos, from))) continue;
                best = &e, open = can;
            }
        return best;
    }

    bool airy(Type t, Tile corner) const {      // one can walk all round it, as in any camp where people have thought for a moment
        const int n = def(t).footprint;
        for (int y = -1; y <= n; ++y)
            for (int x = -1; x <= n; ++x)
                if (const Entity* o = w.occupantOf({corner.x + x, corner.y + y}); o && isBuilding(o->type)) return false;
        return !w.shutsIn(kMe, t, corner);
    }

    void orders(const std::string& all) {      // one after the other, until an alarm
        count();
        std::stringstream in(all);
        for (std::string one; std::getline(in, one, ';');) {
            if (dropped) news += "  (not carried out" + std::string(over() ? "" : " because of the alarm") + ":" + one + ")\n";
            else order(one);
        }
    }
    void order(const std::string& text) {
        std::stringstream in(text);
        std::string verb, who, what, where;
        in >> verb;
        verb = lower(verb);
        if (verb.empty()) return;
        if (over() && verb != "look" && verb != "map" && verb != "life") { news += !w.player(kMe).alive ? "  *** NOBODY IS LEFT TO HEAR IT ***\n" : w.player(kMe).arrived ? "  *** THEY HAVE ARRIVED. THIS JOURNEY IS OVER ***\n" : "  *** THE TEST IS OVER: day " + std::to_string(until) + " has passed. ***\n"; dropped = true; return; }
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
            if (s <= 0) return fail("how many seconds?");
            wait(std::min(s, 1200), verb == "wait!");
            return;
        }
        if (verb == "lead") {
            int s = 0;
            in >> s;
            std::set<std::string> how;
            for (std::string h; in >> h;) how.insert(lower(h));
            if (w.map().kind == Land::Crossing) {       // LEAD 30 5: by the sixth of kLeaders, who then stays the guide
                const size_t n = how.empty() ? 5 : static_cast<size_t>(std::atoi(how.begin()->c_str()));
                if (!guide) guide = kLeaders[std::min(n, std::size(kLeaders) - 1)];
                for (int i = 0; i < std::clamp(s, 0, 1200) * kTicksPerSecond && !over(); ++i) {
                    const size_t had = journal ? journal->orders.size() : 0;
                    guide->think(w);
                    for (size_t k = had; journal && k < journal->orders.size(); ++k) facts.order(true);
                    pass();
                }
                return;
            }
            lead(std::clamp(s, 0, 1200), how);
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
            give({.kind = Command::Pack, .player = kMe, .units = {b->id}, .type = what == "food" ? Type::BerryBush : what == "wood" ? Type::Tree : Type::None});
            hear();
            return;
        }
        if (verb == "north") {
            in >> what;
            const Entity* b = mine(Type::Hearth);
            if (!b) return fail("there is no hearth to leave");
            if (what != "food" && what != "wood") {
                const Deny why = w.canGo(kMe);
                return fail("north food, or north wood: that is what the packs are filled with. " + game::whatFits(w, kMe) + " Of the rest at most 24 hides, 12 bones and 10 flint come along. Houses, graves and children not yet born stay behind" + (why == Deny::None ? "" : why == Deny::TooSoon ? ". But first a winter has to be lived through here" : why == Deny::TooLate ? ". But the year is too far gone: only in the thaw or in summer" : ". Just now it is not possible"));
            }
            give({.kind = Command::North, .player = kMe, .units = {b->id}, .type = what == "food" ? Type::BerryBush : Type::Tree});
            hear();
            if (news.size() == before) news += "  ok: they pack up and go; tomorrow morning they are there\n";
            return;
        }
        if (verb == "lamps") {
            give({.kind = Command::Lamps, .player = kMe});
            news += w.player(kMe).saveFat ? "  the fat is kept for eating\n" : "  the lamps may burn fat\n";
            return;
        }
        if (verb == "meet") {
            std::getline(in >> std::ws, what);
            what = lower(what);
            const bool none = what == "nobody" || what == "none" || what == "no";
            Command go{.kind = Command::Meet, .player = kMe, .type = none ? Type::Hearth : Type::None};
            std::string whom;
            const std::vector<Id> all = w.unmarried(kMe);
            if (!none && !what.empty() && what != "all") {
                std::replace(what.begin(), what.end(), ',', ' ');
                std::stringstream names(what);
                for (std::string n; names >> n;) {
                    const auto one = std::find_if(all.begin(), all.end(), [&](Id id) { return lower(kNames[w.find(id)->name]) == n; });
                    if (one == all.end()) return fail(n + " is not among those without a partner: " + (all.empty() ? "nobody is" : single()));
                    go.units.push_back(*one);
                }
            }
            for (const Id id : none ? std::vector<Id>{} : go.units.empty() ? all : go.units) whom += (whom.empty() ? "" : ", ") + nameOf(id);
            const bool today = w.meeting().on, morning = w.nextMeeting() == w.day();
            give(go);
            hear();
            if (news.size() == before) news += none ? "  ok: ours stay at home\n" : "  ok: " + whom + (today ? " set out for " : morning ? " will set out this morning for " : " will set out tomorrow morning for ") + game::placeOf(w) + "\n";
            return;
        }
        if (verb == "wed") {
            in >> what;
            const Meeting& m = w.meeting();
            if (!m.asking()) return fail("nobody asks to live together just now");
            if (what != "here" && what != "there" && what != "no") return fail("wed here, wed there or wed no");
            const Id mover = what == "here" ? m.two : what == "there" ? m.one : Id{};
            give({.kind = Command::Wed, .player = kMe, .units = mover ? std::vector<Id>{mover} : std::vector<Id>{}});
            hear();
            if (news.size() == before) news += "  ok: " + text + "\n";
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
            give({.kind = verb == "beads" ? Command::Beads : Command::Give, .player = kMe, .units = {b->id}, .type = signOf(what == "furs" ? Gift::Furs : what == "food" ? Gift::Food : Gift::Beads)});
            hear();
            if (news.size() == before) {
                news += "  ok: " + text;
                if (verb == "give") for (const Entity& e : w.entities()) if (e.owner == kMe && isHuman(e.type) && e.task == Task::Visit && e.gift != Gift::None && e.path.empty()) news += ", " + nameOf(e.id) + " carries it over (whoever is free and nearest to the hearth goes)";
                news += "\n";
            }
            return;
        }
        if (verb == "lay") {
            in >> what;
            if (what != "beads" && what != "spear") return fail("lay beads or spear");
            for (const Entity& g : w.entities())
                if (g.type == Type::Grave && g.owner == kMe && g.unburied()) {
                    give({.kind = Command::Lay, .player = kMe, .units = {g.id}, .type = what == "spear" ? Type::Hunter : Type::None});
                    hear();
                    if (news.size() == before) news += "  ok: " + text + "\n";
                    return;
                }
            return fail("nobody waits for a grave");
        }
        if (verb == "call" || verb == "paint") {
            const Entity* b = verb == "call" ? mine(Type::Hearth) : mine(Type::Cave) ? mine(Type::Cave) : mine(Type::SpiritPole);
            if (!b) return fail(verb == "call" ? "there is no hearth" : "you need a cave of your own, or a spirit pole");
            give({.kind = verb == "call" ? Command::Call : Command::Paint, .player = kMe, .units = {b->id}});
            hear();
            if (news.size() == before) news += verb == "call" ? w.player(kMe).called == w.day() ? "  ok: all are called to the fire for this evening (call again takes it back)\n" : "  the call is TAKEN BACK, they go on working this evening\n" : "  ok: " + text + "\n";
            return;
        }
        if (verb == "child" || verb == "hunter" || verb == "learn" || verb == "rally") {
            in >> what;
            what = lower(what);
            if (verb == "hunter" && !what.empty()) news += "  note: hunter takes no name, whoever is nearest to the lodge goes, idle people first\n";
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
            give(c);
            hear();
            if (news.size() == before) news += "  ok: " + text + "\n";
            return;
        }
        std::string far;
        in >> who >> what >> where >> far;
        if (verb == "move" && (lower(who) == "campfire" || who[0] == '#')) {        // MOVE CAMPFIRE x,y or MOVE #ID x,y; a person can be called #id as well
            const Entity* fire = nullptr;
            if (!point(what)) return fail("where? x,y");
            if (who[0] == '#') fire = w.find(Id{static_cast<uint32_t>(std::strtoul(who.c_str() + 1, nullptr, 10))});
            else for (const Entity& e : w.entities()) if (e.owner == kMe && e.type == Type::Campfire && e.built() && (!fire || distance(e.pos, c.at) < distance(fire->pos, c.at))) fire = &e;
            if (!fire && who[0] != '#') return fail("you have no campfire that burns or could burn");
            if (fire && fire->type == Type::Campfire) {
                c.kind = Command::Shift;
                c.target = fire->id;
                give(c);
                hear();
                if (news.size() != before) return;
                for (const Entity& e : w.entities()) if (const Entity* site = isHuman(e.type) && e.owner == kMe ? w.find(e.target) : nullptr; site && site->type == Type::Campfire && site->target == c.target) news += "  ok: " + nameOf(e.id) + " lays the fire at " + at(site->pos) + "; when it burns, the old one is taken up\n";
                return;
            }
        }
        // TAKE DOWN what|#ID [WHO], TAKE DOWN LINE #ID [WHO], PUT OUT CAMPFIRE|#ID [WHO], LEAVE #ID
        if ((verb == "take" && lower(who) == "down") || (verb == "put" && lower(who) == "out") || (verb == "leave" && !who.empty())) {
            std::string word = verb == "leave" ? who : what, by = verb == "leave" ? "" : where;
            const bool line = lower(word) == "line";
            if (line) word = where, by = far;
            const Entity* b = nullptr;
            int like = 0;
            if (word[0] == '#') b = w.find(Id{static_cast<uint32_t>(std::strtoul(word.c_str() + 1, nullptr, 10))});
            else for (const Entity& e : w.entities()) if (e.owner == kMe && isBuilding(e.type) && !e.undone == (verb != "leave") && e.type == typeNamed(lower(word))) b = &e, ++like;
            if (like > 1) return fail("you have " + std::to_string(like) + " of these, say which one: #id");
            if (!b || b->owner != kMe || !isBuilding(b->type)) return fail("which one? A building of yours, #id");
            if (!b->undone == (verb == "leave")) return fail(b->undone ? "that is being done already; LEAVE #id lets it stand" : "nobody is taking it down");
            if (!by.empty() && (c.units = people(by)).empty()) return;
            c.kind = Command::TakeDown;
            c.target = b->id;
            if (line || (verb == "leave" && isLine(b->type))) c.type = b->type;
            const Cost good = w.salvage(*b);
            const std::string called = lower(def(b->type).name), back = game::backAs(good.wood, good.stone, good.parts);
            give(c);
            hear();
            if (const Entity* now = w.find(c.target); now && news.size() == before) news += "  ok: the " + called + (now->undone ? back.empty() ? " comes down" : " comes down, and back will come " + back : " stays") + "\n";
            return;
        }
        c.units = people(who);
        if (c.units.empty()) return;
        what = lower(what);
        if (verb == "gather" || verb == "help" || verb == "settle" || verb == "hunt" || verb == "push") {
            if (what.empty() && verb == "push") what = "boulder";
            if (what.empty() && verb == "settle") what = "cave";
            Vec2 from = home();
            if (point(where)) from = c.at;
            else if (!where.empty()) return fail("near where? x,y");
            else if (const Entity* first = w.find(c.units[0]); first && verb == "hunt") from = first->pos;
            const Entity* t = thing(what, verb == "hunt", from);
            if (!t) return fail(verb == "hunt" ? "none is in sight" : "you know of no such thing");
            if (verb == "hunt" && t->owner == kMe) return fail("that is your own");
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
                give(c);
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
                        if (d < 3 || d >= best || !Map::inside(t) || !w.canPlace(kMe, c.type, World::cornerFor(c.type, center(t))) || !airy(c.type, World::cornerFor(c.type, center(t)))) continue;
                        best = d;
                        c.at = center(t);
                    }
                if (best == Fixed(1000)) return fail("no free spot near the hearth, or none that leaves a way between the houses");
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
        } else if (verb == "seals") {
            const Map::Hole* best = nullptr;
            if (!point(what)) c.at = home();
            for (const Map::Hole& h : w.map().holes) if (w.explored(kMe, tileOf(h.shore)) && (!best || distance(h.shore, c.at) < distance(best->shore, c.at))) best = &h;
            if (!best) return fail("you know of no hole in the ice");
            c.kind = Command::Seals;
            c.at = best->shore;
        } else if (verb == "rest") c.kind = Command::Rest;
        else if (verb == "stop") c.kind = Command::Stop;
        else if (verb == "hold") c.kind = Command::Hold;
        else return fail("no such order, see playtest --help");
        give(c);
        hear();
        if (news.size() == before) news += "  ok: " + text + "\n";
    }

    void report() {
        const Player& p = w.player(kMe);
        std::ostringstream o;
        o << hour(w) << (w.night() ? " NIGHT" : "") << (w.winter() ? " WINTER" : "") << ", " << w.temperature(home()) << " degrees where your people are, wind to the " << bearing({}, w.wind()) << ". Played "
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
        if (const Meeting& m = w.meeting(); m.on && !w.unmarried(kMe).empty()) o << "\nMEETING today at " << game::placeOf(w) << ", " << at(m.at) << (w.wentToMeet(kMe) ? ", your people are there" : !w.willing(1) || !w.willing(2) ? ", but there is bad blood" : m.said[kMe] == w.day() ? ", yours stay at home" : ", nobody of yours has gone (meet)");
        else if (const int next = w.nextMeeting(); next && !m.on) {
            o << "\nMEETING at " << game::placeOf(w) << ", " << at(m.at) << ", " << distance(home(), m.at).floor() << " tiles " << bearing(home(), m.at) << " of the hearth: " << (next == w.day() ? "this morning" : next == w.day() + 1 ? "tomorrow morning" : "on day " + std::to_string(next));
            if (next <= w.day() + 1) {
                const std::string ready = chosen();
                o << (!ready.empty() ? "; " + ready + " will go" : m.said[kMe] == next ? "; ours stay at home" : w.unmarried(kMe).empty() ? "" : "; without a partner: " + single() + " (meet)");
            }
        }
        o << "\n\nPEOPLE\n";
        for (const Entity& e : w.entities()) {
            if (e.owner != kMe || !isHuman(e.type)) continue;
            o << "  " << kNames[e.name] << (w.child(e) ? " (child)" : e.type == Type::Hunter ? " (hunter)" : "") << " at " << at(e.pos) << ": " << taskName(e.task);
            if (const Entity* t = w.find(e.target)) o << " -> " << nameOf(t->id);
            o << ", hp " << e.hp << "/" << def(e.type).hp;
            if (const std::string kin = kinOf(p, e.life); !kin.empty()) o << ", " << kin;
            if (e.old) o << (w.fading(e) ? ", VERY OLD and tired" : ", old");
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
            if (e.undone) o << ", being taken down";
            else if (!e.built()) o << ", " << std::max(e.progress, 0) * 100 / def(e.type).makeTicks << "% built";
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
        const Entity* walker = nullptr;
        for (const Entity& e : w.entities()) if (!walker && e.type != Type::None && e.owner == kMe && isHuman(e.type) && !e.downed()) walker = &e;
        for (auto& [key, list] : seen) {
            std::sort(list.begin(), list.end(), [&](const Entity* a, const Entity* b) { return distance(a->pos, home()) < distance(b->pos, home()); });
            o << "  " << (key.second ? "RIVAL " : "") << def(static_cast<Type>(key.first)).name << " x" << list.size() << ":";
            for (size_t i = 0; i < list.size() && i < 4; ++i) {
                const Entity& e = *list[i];
                o << "  #" << e.id.v << " at " << at(e.pos) << " (" << distance(e.pos, home()).floor() << " away";
                if (isResource(e.type)) o << ", " << e.amount << " left" << (walker && e.type != Type::Tree && !w.reachable(walker->pos, e, peopleOf(kMe)) ? ", NO WAY there" : "");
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
        news += "each character is 2x2 tiles; column c, row r is x=2c, y=2r. H hearth, B building, R rival, @ people, # fence, T forest, b berries, f flint, s fish, r cattails, n hazel, A animal, ~ water, . open, M where the tribes meet, blank unknown\n";
        for (int r = 0; r < Map::N; r += 2) {
            std::string line;
            for (int q = 0; q < Map::N; q += 2) {
                const Tile t{q, r};
                line += !w.explored(kMe, t) ? ' ' : w.map().water(t) ? '~' : '.';
            }
            for (const Entity& e : w.entities()) {
                if (!knows(w, e) || tileOf(e.pos).y / 2 * 2 != r) continue;
                char& c = line[static_cast<size_t>(tileOf(e.pos).x / 2)];
                const char n = e.owner == 2 ? 'R' : isHuman(e.type) ? '@' : e.type == Type::Hearth ? 'H' : isLandmark(e.type) ? 'M' : isBarrier(e.type) ? '#' : isBuilding(e.type) ? 'B' : isAnimal(e.type) ? 'A' :
                               e.type == Type::Tree ? 'T' : e.type == Type::BerryBush ? 'b' : e.type == Type::Flint ? 'f' : e.type == Type::Shoal ? 's' : e.type == Type::Reeds ? 'r' : e.type == Type::Hazel ? 'n' : c;
                const std::string rank = " .~#TbfsAB@MHR";
                if (rank.find(n) > rank.find(c)) c = n;
            }
            line.erase(line.find_last_not_of(' ') + 1);
            if (!line.empty()) news += (r < 10 ? "  " : r < 100 ? " " : "") + std::to_string(r) + " " + line + "\n";
        }
    }
};

// What the text version keeps in a saved game besides the world.
struct Table {
    struct Heard { uint64_t what = 0; uint32_t when = 0; };
    std::vector<Heard> said;        // so that one long fight is one alarm, however many calls it takes
    int until = 0;
    uint32_t since = 0, raids = 0, stage = 0, place = 0;       // plans of the computer that leads, see Bot::Memory
};
template <class A> void io(A& a, Table::Heard& h) { SAVED(a, h, h.what, h.when); }
template <class A> void io(A& a, Table& t) { SAVED(a, t, t.said, t.until, t.since, t.raids, t.stage, t.place); }
inline constexpr uint32_t kTableMagic = 0x54534E45;  // "ENST"

inline std::vector<uint8_t> packTable(const Game& g) {
    Table t{.until = g.until, .since = g.plans.since, .raids = g.plans.raids, .stage = g.plans.stage, .place = g.plans.place};
    for (const auto& [key, when] : g.said) if (g.w.now() - when <= 1200) t.said.push_back({key, when});
    Writer w;
    io(w, t);
    return sealed(kTableMagic, w);
}
inline void unpackTable(const std::vector<uint8_t>& bytes, Game& g) {
    const std::optional<Opened> in = opened(kTableMagic, bytes);
    if (!in) return;
    Table t;
    Reader r(in->rest, in->shapes);
    r.begin(t);
    for (const Table::Heard& h : t.said) g.said[h.what] = h.when;
    g.until = t.until;
    g.plans = {t.since, t.raids, t.stage, t.place};
}

}  // namespace text
