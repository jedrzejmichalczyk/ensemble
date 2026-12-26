// The authoritative game state. It changes in exactly two ways: apply(Command) and tick().
// Same seed + same commands on the same ticks = same world, which is what makes replays,
// lockstep multiplayer and the regression tests possible.
#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "sim/defs.h"
#include "sim/ground.h"
#include "sim/map.h"
#include "sim/physics.h"

namespace sim {

constexpr size_t kMaxEntities = 65536;   // a slot has 16 bits

struct Id {
    uint32_t v = 0;  // generation << 16 | slot; 0 = nobody
    explicit operator bool() const { return v != 0; }
    friend bool operator==(Id, Id) = default;
};

enum class Task : uint8_t { Idle, Move, Gather, Return, Build, Attack, Flee, Warm, Rest, Tend, Learn, Down, Push, Kindle, Supper, Paint, Beads, Visit,
    Bury, Mourn,               // carry a body to its grave and close it; stand by
    Hold,                      // people: stand together, spears planted
    Meet,                      // at the old meeting place, see meeting.cpp
    Menace };                  // beasts: circle, creep or warn before they strike;
enum class Work : uint8_t { None, Swing, Throw, Eat, Brace };  // what the body is doing right now

enum class Cause : uint8_t { None, Spear, Claws, Cold, Hunger, Illness, Trunk, Rock, Fire, Fall, Age };   // of harm

enum class Rite : uint8_t {   // how far the living have come with one of the dead
    Lying, Carried, Open, Buried,
    Cairn,                     // a few stones, on the march
    Left };                    // nobody came
enum class Gift : uint8_t { None, Beads, Furs, Food };
Cost giftCost(Gift g);                                                // beads are counted apart
constexpr Type signOf(Gift g) { return g == Gift::Furs ? Type::Wolf : g == Gift::Food ? Type::BerryBush : Type::None; }
constexpr Gift giftOf(Type sign) { return sign == Type::Wolf ? Gift::Furs : sign == Type::BerryBush ? Gift::Food : Gift::Beads; }

// Who wants to get through? Fences and palisades tell them apart. Deer and wolves; the people of either tribe; lions, bears and mammoths.
enum class Gait : uint8_t { Herd, First, Second, Great, Count };
constexpr Gait peopleOf(int p) { return p == 2 ? Gait::Second : Gait::First; }
constexpr Gait gaitOf(Type t, int owner) { return isHuman(t) ? peopleOf(owner) : t == Type::Deer || t == Type::Wolf ? Gait::Herd : Gait::Great; }

struct Job {  // one entry of a building's production queue
    Type unit = Type::None;
    Tech tech = Tech::Count;
    int ticks = 0;
};

struct Entity {
    Id id;
    Type type = Type::None;
    Type was = Type::None;     // for a carcass: the animal it used to be
    uint8_t owner = 0;
    Vec2 pos, prev;
    Vec2 facing{0, 1};
    int hp = 0;

    // orders
    Task task = Task::Idle;
    Id target;
    Vec2 goal;                 // where the current walk ends
    Vec2 home;                 // animals: centre of their range; gatherers: where they last worked
    Type lastWork = Type::None;
    bool aggressive = false;   // attack-move
    std::vector<Vec2> path;
    size_t step = 0;
    Fixed best = 1000;         // closest we got to the current waypoint
    int stuck = 0;             // ticks without getting closer
    int repath = 0;

    // work
    Work work = Work::None;
    int workTick = 0;          // position inside the current stroke
    bool lastStrikeHit = false;
    int cooldown = 0;
    Res cargoRes = Res::Food;
    Type cargoFrom = Type::None;
    int cargo = 0;

    Parts parts;               // on a carcass: what is still on it; on a person: what they carry of it

    // the body
    uint16_t name = 0;
    int life = -1;             // who they are: a place in Player::lives. The grave keeps it
    bool old = false;          // grey hair, and no more children
    uint32_t missing = 0;      // has lost somebody of their own: works half as fast until then
    int warmth = kWarm;
    int sick = 0;              // ticks of illness left; rest by a fire or hut shortens it
    int tired = 0;             // 0..kSpent, on the march
    Cause harm{};              // what brought them down
    // falling
    bool airborne = false;
    Fixed high;                // height of the feet, while falling; of ground to be levelled, how high it shall be
    Vec3 rush;                 // ... and how fast
    Vec2 brink;                // where it began
    Vec2 leap;                 // beasts in panic: at the end of this path they go over, that way
    bool pushed = false;       // ordered to carry on in spite of wounds
    Id within;                 // the roof they are under: out of sight, out of the wind and out of reach
    Id bearer;                 // who carries them to the fire
    uint32_t upTill = 0;       // no sleep before then: an order keeps people up for a while, a watch all night
    uint32_t wary = 0;         // knows of an enemy until then; before that a spear out of the dark does twice the harm
    int nerve = 100;           // courage against other people
    uint32_t broke = 0;        // has lost heart: no attacking until then
    int darts = 1;             // spears to throw at people; one more never leaves the hand
    uint32_t spell = 0;        // people: stand together, or sit between two rounds of the snares, until then; beasts: how long they weigh it up
    uint32_t heart = 0;        // has heard a good story: braver until then
    Rite rite{};               // the dead, see burial.cpp; `was` tells what they were, `progress` how far the grave is
    uint8_t goods = 0;         // ... kWithBeads, kWithSpear
    bool unburied() const { return rite == Rite::Lying || rite == Rite::Carried || rite == Rite::Open; }
    Gift gift{};               // on the way to the other tribe with this
    uint32_t rushing = 0;      // beasts: at full charge until then
    uint32_t trapped = 0;      // down in a trap pit until then
    bool rounds = false;       // goes on with the round of snares and pits once this carcass is cut up
    bool scared(uint32_t now) const { return broke > now; }
    bool wavers(uint32_t now) const { return nerve < kWavers && wary > now && !scared(now); }
    uint32_t grownAt = 0;      // children cannot hunt, fell trees or build until then
    uint32_t downedAt = 0;     // collapsed: dies unless somebody tends them in time
    int tended = 0;
    uint8_t falls = 0;         // collapses since last in good health; each leaves less time for rescue

    // resources
    int amount = 0;            // ... and of a trap pit: 1 while it lies open and catches nothing
    int stood = 0;             // buildings that are or were being taken down: how far they had come before that
    bool undone = false;       // ... and it is still wanted
    Cost paid{};               // what was given for it
    int fell = 0;              // trees: blows taken so far
    uint32_t fellAt = 0;       // trees: tick the trunk gave way, 0 while standing
    uint32_t landedAt = 0;     // ... and hit the ground
    Hinge hinge;               // ... and how far down it is
    Vec2 fallDir;              // for a boulder: the way it is being pushed; for a ditch: where the bank goes
    Vec2 log;                  // where the felled trunk is cut up

    // buildings
    int progress = 0;          // ticks of construction done
    std::vector<Job> queue;
    std::optional<Vec2> rally;
    int fuel = 0;              // fires only

    uint32_t born = 0;
    uint32_t seed = 0;         // cosmetic variety only

    bool built() const { return progress >= def(type).makeTicks; }
    bool downed() const { return downedAt != 0; }
    bool burnt = false;        // trees: a black snag; hearths: the wood is gone and a little fat burns in it
    bool drifted() const { return type == Type::Tree && was == Type::Tree; }     // a trunk the sea has brought
    bool hasLoot() const { return cargo > 0 && cargoFrom == Type::Hearth; }  // stolen, not gathered
    uint32_t diesAt() const { return downedAt + static_cast<uint32_t>((harm == Cause::Cold ? kFrozenTicks : kDownedTicks) >> (falls > 1 ? (falls < 4 ? falls - 1 : 3) : 0)); }
    bool lit() const { return fuel > 0 && built(); }
    bool felled() const { return fellAt != 0; }
    bool falling() const { return fellAt && !landedAt; }
    Vec2 workPos() const { return felled() ? log : pos; }
};

struct Deed {                                 // something worth telling, see culture.cpp
    enum Kind : uint8_t { Kill, Spitted, Death, Robbed, Caught, Loot, Winter, Famine, ToolAge, Cave, Joined, Born, Friends, Buried, Pit, North } kind{};
    Type type = Type::None;    // of beast
    uint16_t day = 0, who = 0; // a name
    Cause cause = Cause::None;
    int told = 0;              // how often
    bool painted = false;      // and never forgotten
};
std::string landName(int north);              // "the thin woods"
std::string told(const Deed& d);              // "Reva killed a cave bear"

// kin.cpp: what became of somebody, one line of it
struct Moment {
    enum Kind : uint8_t { Grew, Spear, Kill, Spitted, Saved, Helped, Fever, Sat, Paired, Child, Lost, Buried, Thief, Painted, Gift, Ran, North,
        Aged, Farewell,        // is old now; sat with `who` at the end
        Left } kind{};         // for the other tribe, to live with somebody of that name: `who` is no place in the list here
    Type type = Type::None;    // of beast
    uint16_t day = 0;          // the first time
    int who = -1;              // the other one, a place in Player::lives
    Cause cause = Cause::None;
    int times = 1;
};
struct Life {                                 // one for everybody who ever sat at this fire
    uint16_t name = 0, day = 0;               // born then, or came then
    uint16_t gone = 0;                        // the day they died; 0: they live
    Cause end = Cause::None;
    int mother = -1, father = -1, mate = -1;  // places in the same list; -1: nobody here knows
    uint16_t since = 0;                       // the day they came together
    bool came = false;                        // from another fire
    int from = -1;                            // ... that of the other tribe: their place in the list over there
    bool away = false;                        // lives with the other tribe since the day `gone`
    int born = 0, dies = 0;                   // ticks; `born` can be long before the first day, and `dies` is as old as they can get
    std::vector<Moment> story;
};
// The days in spring and in autumn when the two tribes of a valley sit at one fire. See meeting.cpp.
// Somebody who was to go to the meeting, and how far they have come. By their place in Player::lives they are still known when they have died or moved over.
struct Goer {
    enum How : uint8_t { Waits, Went, Sat, Turned };    // still at home, on the way, has sat at the fire, found no way through
    Id who;
    uint8_t owner = 0;
    int life = -1;
    How how = Waits;
};
struct Meeting {
    int day = 0;               // of the last one; 0: there has not been one yet
    bool on = false;
    Id mark;                   // the stone, the tree or the water that everybody knows. It was there before them
    Vec2 at;                   // where the fire burns, before it
    Id fire;                   // lit by whoever comes first
    std::vector<Id> guests;
    Id one, two;               // of the first tribe and of the second: they ask to live together
    uint32_t until = 0;        // so long they wait for an answer; then they do what is fair
    uint32_t quiet = 0;        // nobody asks before that
    std::vector<Id> refused;   // they do not ask again
    int couples = 0;
    std::vector<Id> going;     // told the day before that they may go: they set out by themselves
    int said[kPlayers] = {};   // the day of the last meeting for which that tribe has settled who goes
    std::vector<Goer> goers;   // of the last meeting, or of this one. Whoever is held up goes when they can
    std::vector<Id> pairs;     // who have found each other there: the one who stays at home, the one who moves over, and so on
    bool asking() const { return on && one && two; }
};
enum class Kin : uint8_t { None, Mate, Parent, Child, Sibling, Grandparent, Grandchild };

struct Player {
    std::vector<Life> lives;
    // neighbours.cpp
    int beads = 0;             // strands. Those that are kept are worn
    int regard = 0;            // what we think of the other tribe, -100..100
    bool friends = false;      // ... enough to leave them in peace
    bool met = false;          // we know where they live
    int owes = 0;              // the day by which a gift of theirs asks for one of ours; 0: none
    int giftOn = 0;            // the day of their last one
    std::vector<Deed> deeds;
    Id teller;                 // who has everybody's ear, and about which deed; -1: nobody
    int tale = -1;
    uint32_t taleEnds = 0;
    int called = 0;            // the day everybody was last called to the fire
    int food = 40, wood = 200, stone = 60;                      // food: cooked and ready. Half of it is stale by morning
    int berries = 40, roots = 20, nuts = 20, dried = 80;        // see larder.cpp; the fat is in `parts`
    int spoiled = 0;           // since this morning
    int lean = 0;              // evenings in a row with nothing but lean meat; from the second on, people fall ill
    int eats() const { return food + berries + roots + nuts + dried + parts.fat; }
    int eat(int n);            // out of the stores; how much there was
    int feed(int n);           // pays what the last meals owe; what is left of it
    Parts parts;               // hides, furs, bones and ivory
    int raw = 0;               // meat and fish waiting for a fire
    int pop = 0, popCap = 0;
    int grief = 0;             // ticks of mourning left
    int unburied = 0;          // how many of the dead still wait; grief does not fade before that is done
    std::vector<int> fallen;   // the dead, in order: places in `lives`
    int births = 0;
    int took = 0;              // people from the other tribe who live here now, less those of ours who live there
    int owed = 0;              // food missing from the last meal; people are weak until it is paid
    std::array<bool, static_cast<size_t>(Tech::Count)> tech{};
    bool alive = true;
    int gathered[3] = {};
    uint32_t warned = 0;       // when strangers were last seen near the hearth ...
    Vec2 warnedAt;             // ... and where: their smoke keeps the spot in sight for a while
    int hungry = 0;            // evenings in a row without enough to eat; from the second on, people waste away
    int dark = 0;              // the day a hearth last went out for want of wood; 0: never
    // on the march
    bool marching = false;     // no hearth: what they own is on their backs
    int embers = 0;            // ticks until they are cold
    int bearers = 0;           // grown people on their feet
    int farthest = 0;          // of the way, in percent, the first of them
    int there = 0;             // how many stand in the good land
    uint32_t arrived = 0;      // when all did
    // north.cpp
    Type leaving = Type::Count;    // for the next land, at the end of this tick; what to take most of
    bool saveFat = false;      // for eating: the lamps stay cold
    bool burnsFat() const { return has(Tech::Lamps) && !saveFat && parts.fat > 0; }
    bool has(Tech t) const { return tech[static_cast<size_t>(t)]; }
    bool canPay(Cost c) const { return eats() >= c.food && wood >= c.wood && stone >= c.stone && parts.covers(c.parts); }
};

struct Command {
    enum Kind : uint8_t { Move, AttackMove, Target, Build, Train, Research, CancelJob, Rally, Stop, Rest, Kindle,
        North,                 // to the next land; the hearth in `units`; type as in Pack
        Seals,                 // wait at the breathing hole nearest to `at`
        Lamps,                 // may the tribe burn its fat? the other way round from now on
        Meet,                  // to the meeting, today or tomorrow: those in `units` who have no partner, or everybody without one if it is empty; type Hearth: they all stay at home
        Wed,                   // the two who ask may live together, and the one in `units` moves; nobody in it: they may not
        Pack,                  // the hearth in `units`; type: what to take most of, BerryBush, Tree or None for a light load
        Hold,                  // stand together, spears outwards, until told otherwise
        Call,                  // the hearth in `units`: all come to the fire this evening; again: they need not
        Paint,                 // the cave or pole in `units`: somebody paints what has happened
        Beads,                 // the knapping floor in `units`: somebody strings a strand of beads
        Lay,                   // the grave in `units`: put something in it; type: None beads, Hunter a spear
        Give,                  // somebody carries a gift to the other tribe; type: None beads, Wolf furs, BerryBush food
        Shift,                 // the campfire `target` is to burn at `at` instead; the nearest of `units` sees to it, or of all if there are none
        TakeDown               // the building `target` is taken apart by `units`, or by whoever is nearest; again: it stays. With its type in `type`: the whole line it stands in
    } kind = Stop;
    uint8_t player = 0;
    std::vector<Id> units;     // who is told
    Id target;
    Vec2 at;
    Type type = Type::None;
    Tech tech = Tech::Count;
    Vec2 to{};                 // Build: the far end of a fence, a palisade or a ditch, the far corner of ground to be levelled
};

// Things the presentation layer may want to show or play. They never influence the rules.
struct Event {
    enum Kind : uint8_t {
        Strike, TreeCracks, TreeLands, FishCaught, FishMissed, Deposit, Launch, Hit, Death,
        Placed, Built, Trained, Researched, Meal, Hungry, UnderAttack, Denied, PlayerFallen,
        Downed,                // value 1: from hunger
        Saved, Sick, Born, Grown, FireOut, FireLit, Freezing,
        Strangers,             // `value` people of the other tribe have camped at `at`
        LowFire,               // no wood left and the fire is half burnt down
        NoWork,                // somebody cannot find any more of a `type` nearby
        Robbed,                // `who` has begun to plunder the store `target`
        Recovered,             // `value` of stolen goods (type as below) is back where it belongs
        Spotted,               // `who` has seen the enemy `target` coming, and shouts
        Ambushed,              // `target` was struck by somebody they had not seen
        Broke,                 // `target` has lost heart and runs; value 1: an enemy of `player` has
        Clash,                 // hand to hand; value 1: the blow landed
        Stalked,               // `who`, a beast of `type`, has its eye on `target`, and somebody has seen it
        DrivenOff,             // ... it has thought better of it
        Impaled,               // the beast `target` has run onto the spear of `who`
        Tale,                  // `who` begins to tell of the deed number `value`
        Painted,               // `who` has painted it on the wall `target`
        Smoke,                 // of the other tribe's fire, seen for the first time
        Beaded,                // `who` has strung a strand of beads
        Gave,                  // `who` has handed a gift to the other tribe; type as in Command::Give, value: how it pleased them
        Given,                 // ... and this is what the others see
        Buried,                // `who` has closed the grave `target`; value: the name
        Unburied,              // ... nobody came for them in time
        Befriended,            // the other tribe thinks well of `player`; value 0: no longer
        Slighted,              // `player` never returned a gift
        Asks,                  // friends of `player` are hungry
        Marrow,                // `value` bones were cracked for the fat in them
        Lean,                  // `value` evenings on lean meat alone
        Snared,                // a hare hangs in the snare `who`
        Herds,                 // autumn: the deer pass near the camp of `player`, at `at`
        Looted,                // `value` of loot is safely home; type: BerryBush food, Tree wood, Flint flint
        Stolen,                // `value` is gone for good: the thief got home (type as above)
        Spoiled,               // `value` food went bad since yesterday
        Joined,                // `target`, a wanderer from far away, asks to stay
        Rumour,                // the elders know where a `type` lives
        Missed,                // a spear struck earth, wood or stone
        Heaved,                // `target`, a boulder, is on its way
        Bump,                  // a boulder struck the ground or something on it, `value` tenths of a tile per second fast
        Kindled,               // `who` has set the dry grass alight
        Lightning,             // ... or the sky has
        Wildfire,              // it is burning close to the camp of `player`
        Rockfall,              // the thaw has loosened a boulder from the crags
        Packed,                // the hearth is taken down; `value` of the stores stayed behind
        Slipped,               // `target` has lost their footing
        Tumbled,               // ... and hit the ground
        StormComing,           // clouds gather over the mountains
        ColdEmbers,            // the embers have died
        North,                 // the tribe has come to the next land; value: which; at: where the elders say one could stay
        Endured,               // `value` people have lived through a winter in the last land, and the sun is back
        NoFat,                 // the last fat has gone into a lamp
        Dived,                 // a seal has slipped back into the sea
        Arrived,               // `value` people stand in the good land, all who live
        Pitfall,               // `target`, of `type`, has fallen into a pit of `player` at `at`; value 1: too big for it, and the pit is gone
        Escaped,               // ... and has got out again
        Breached,              // the fence or palisade of `player` (type) is broken through at `at`
        Unearthed,             // the roasting pit `who` has been opened: `value` roast meat
        Paired,                // `who` and `target` are a couple now
        Aged,                  // `target` is old
        Fading,                // ... and will hardly see another evening
        Eve,                   // tomorrow the tribes meet at `at`; value: the others will come, as things stand
        Meeting,               // today they do
        Courting,                 // `who` of `player` and `target` of the other tribe want to live together
        Moved,                 // `target` of `player` has gone to live with `who` of the other tribe
        Parted,                // the meeting is over; value: so many couples
        Crushed,               // a trunk or a rock (cause) has hit the building `target` and taken `value` of its strength; it still stands
        TakenDown,             // `who` has taken apart a building of `type`, or put out a campfire; value: the wood that came back, `flint`, and in `parts` what else did
        Willing,               // `who` has been found for an order that named nobody and goes about it; value: which Command::Kind, type and target as there
        SetOut,                // `who` was held up in the morning and goes to the meeting now
        CalledOff              // `who` was to go to the meeting, or was there, and has been given something else to do
    } kind;
    uint8_t player = 0;
    Vec2 at;
    Id who, target;
    Type type = Type::None;
    Tech tech = Tech::Count;
    int value = 0;
    Parts parts{};
    Cause cause = Cause::None;  // of Hit, Downed, Death and Crushed
    int flint = 0;
};

enum class Deny { None, Cost, Pop, Place, Busy, People, Bare, Den, Far, Know, Stuck, Damp, Enough, Scared, Afraid, Untold, Late, Unknown, Frozen, Parents, TooSoon, TooLate, Helpless, Turn, Nobody, Few, Shut, Child, Early, Common, Last, Rock, NoFire };

// "north" and so on as the player sees it: up on the screen.
const char* bearing(Vec2 from, Vec2 to);
std::string listed(const Parts& p);   // ", 5 hides, 4 bones"

// kin.cpp
Kin kinship(const Player& p, int of, int to);                     // what `to` is to `of`
std::string kinOf(const Player& p, int life);                     // "daughter of Sefa and Ott, with Tavi, mother of two"
std::string told(const Player& p, int life, const Moment& m);     // "Killed two wolves"
std::string farewell(const Player& p, int life);                  // the one thing to say of them at the end: "mother of Ibi and Reva"

const char* fate(Cause c);                                        // "beasts"
std::string whatEndedThem(const Player& p);   // in one sentence, so that one knows better next time

struct Journal;                               // journal.h: the record of a match

class World {
public:
    explicit World(uint64_t seed, Land land = Land::Valley, bool gentle = false, int north = 0, uint32_t now = 0);     // gentle: winters burn no more wood than need be
    World(World&&) = default;
    World& operator=(World&&) = default;

    void apply(const Command& c);
    void tick();
    uint64_t checksum() const;                                      // of everything that is saved
    void record(Journal* into) { journal_ = into; }                 // from now on, until told otherwise

    // The whole world as bytes, and back. A loaded world carries on exactly as the saved one would have.
    // load() reads what older games have written as well, see save.cpp; it refuses what is damaged.
    std::vector<uint8_t> save() const;
    static std::optional<World> load(std::span<const uint8_t> bytes);

    // --- queries
    const Map& map() const { return map_; }
    uint32_t now() const { return now_; }
    const std::vector<Entity>& entities() const { return ents_; }  // slots; type None = free
    const Entity* find(Id id) const;
    const Ground& ground() const { return ground_; }
    const std::vector<uint16_t>& burning() const { return burning_; }    // tiles
    Vec2 wind() const { return wind_; }                                  // the way it blows, at most 1 long
    bool dry(size_t tile) const;                                         // would it catch fire?
    const std::vector<Body>& bodies() const { return physics_.bodies; }   // spears and boulders
    const Player& player(int p) const { return players_[static_cast<size_t>(p)]; }
    const std::vector<Event>& events() const { return events_; }
    void clearEvents() { events_.clear(); }

    int dayTick() const { return static_cast<int>((now_ + kDayTicks * 3 / 10) % kDayTicks); }  // starts in the morning
    int day() const { return static_cast<int>((now_ + kDayTicks * 3 / 10) / kDayTicks) + 1; }
    int temperature() const;                                        // degrees, by hour and season
    int temperature(Vec2 at) const;                                 // ... and it is colder up there
    Fixed storm() const;                                            // over the heights, 0..1: it comes with the afternoon
    Fixed storm(Vec2 at) const;                                     // ... and what of it reaches this place
    int burden(int p) const;                                        // of all the tribe owns
    int packRoom(int p) const { return player(p).bearers * kPack; }
    Fixed laden(int p) const;                                       // on the march: 1 is all they can carry
    Cost costOf(int p, Type building) const;
    Cost salvage(const Entity& building) const;                             // what comes back when it is taken down
    Deny canTakeDown(const Entity& building) const;
    Cost firstFire(int p) const;                                    // of a camp that has just been pitched
    Tech needs(Type building) const;                                // what has to be known first; Count: nothing
    bool winter() const;
    bool gentle() const { return gentle_; }
    int fatPerDay(int p) const;                                     // fat for a day of winter without wood
    int burns(int p) const;                                         // wood that the fires of a tribe eat on a whole winter day
    int winterDays() const;                                         // still to come, of this winter or the next
    Season season() const;
    bool ripe(Type plant) const;
    Deny canLay(int p, const Entity& grave, Type what) const;
    bool haresCome(Vec2 at) const;                                  // far enough from the camp and from other snares
    int mealFor(int p) const { return player(p).pop * (winter() ? kWinterMeal : kMeal); }  // what the next evening will cost
    bool warmRoof(const Entity& hut, bool lamp = true) const;       // a fire near enough to carry embers in, or a lamp
    bool lampLit(const Entity& roof) const;
    Deny canGo(int p) const;                                        // further north
    int wintersHere() const;                                        // that this tribe has lived through in this land
    bool denned(const Entity& cave) const;                          // is a beast at home?
    bool child(const Entity& e) const { return now_ < e.grownAt; }
    int quiver(const Entity& e) const;                              // how many spears they would like to have
    int inside(const Entity& roof) const;                           // how many people are in there
    bool longNight() const;                                         // the three in and around winter
    bool supper(int p) const;                                       // the end of such a day, or when called: all gather, eat and listen
    int nextDeed(int p, bool toPaint) const;                        // what is worth telling, or painting; -1: nothing
    Deny canGive(int p, Gift g) const;
    const Meeting& meeting() const { return meeting_; }
    int soonMeeting() const;                                                // the day of the one that is on everybody's mind: today's, or since this morning tomorrow's. 0 if there is none
    int nextMeeting() const;                                        // its day, today's until it has begun; 0: nobody meets in this land
    bool common(Vec2 p) const;                                      // belongs to the place where the tribes meet: nobody builds there
    int suits(const Entity& e) const;                               // how many of the others without a partner might be one for them
    bool willing(int p) const;                                      // to sit at one fire with the others
    bool inLaws() const;                                            // somebody lives over there who comes from here, or the other way round
    std::vector<Id> unmarried(int p) const;                         // who could go there
    bool wentToMeet(int p) const;
    Deny canWed(Id mover) const;                                    // of the two who ask
    Id fairMover() const;                                           // who of the two would go, if nobody said anything
    bool atMeeting(const Entity& e) const;                          // has taken a seat there
    bool related(int p, int a, int q, int b) const;                 // too closely to have children: cousins, uncles and nieces, and anybody nearer
    bool fading(const Entity& e) const { return e.life >= 0 && static_cast<int>(now_) >= lifeOf(e).dies - kFading; }
    const Life& lifeOf(const Entity& e) const { return player(e.owner).lives[static_cast<size_t>(e.life)]; }
    int motherToBe(int p, int after = 0) const;                     // whose child would be next (a place in Player::lives), and after so many others; -1: nobody's
    const Entity* bodyOf(int p, int life) const;                    // the living one
    const Entity* campOf(int p) const;                              // their hearth
    Vec2 homeOf(int p) const { const Entity* camp = campOf(p); return camp ? camp->pos : center(map_.start[map_.kind == Land::Crossing && player(p).arrived ? 2 : p]); }     // or where it would be
    bool bedtime(const Entity& e) const;                            // a winter night, and nobody told them to stay up
    bool asleep(int p) const;                                       // the whole tribe, and it is night
    bool night() const { const int t = dayTick(); return t > kDusk || t < kDayTicks * 20 / 100; }     // the hours for sleeping, wherever the sun is
    int north() const { return map_.north; }
    const Country& country() const { return kNorth[map_.north]; }
    Sun sun() const { const Country& c = country(); return winter() ? c.winter : season() == Season::Summer ? c.summer : c.between; }     // of this day
    bool dark() const { const int t = dayTick() * 10 / (kDayTicks / 100); return t < sun().dawn || t >= sun().dusk; }

    bool shutsIn(int p, Type building, Tile corner) const;          // whether it would close the last way out for people or houses of this tribe
    // Free of everything. Where fences, gates and pits count, ask whether somebody is let through.
    bool passable(Tile t, Gait as) const {
        if (!map_.passableGround(t)) return false;
        const uint16_t o = occupant_[static_cast<size_t>(Map::idx(t))];
        return !o || lets(ents_[o], as);
    }
    bool lets(const Entity& o, Gait as) const;
    std::optional<std::vector<Tile>> wayRound(const Entity& wall) const;    // for whoever it is meant to keep out
    bool frozen(Tile t) const;                                      // digging takes four times as long. Fires thaw it round about
    static std::vector<Tile> layout(Type b, Vec2 from, Vec2 to);     // the tiles of a fence, palisade or ditch, or of ground to be levelled
    std::vector<Tile> plan(int p, Type b, Vec2 from, Vec2 to) const; // ... of those the ones where it can be done
    Fixed levelOf(const std::vector<Tile>& tiles) const;             // the height they would be levelled to
    Vec2 bankSide(int p, Vec2 at, Vec2 along) const;                 // of a ditch that runs that way: on which side the earth goes
    bool secret(const Entity& e, int p) const { return e.type == Type::TrapPit && e.built() && !e.amount && e.owner != p && !player(e.owner).friends; }   // a covered pit nobody has told them of
    int cold(int p) const;                                          // how much raw meat lies in storage pits
    int roasting(int p) const;                                      // ... and in roasting pits, under the earth
    bool walkable(Tile t) const { return map_.passableGround(t) && !occupant_[static_cast<size_t>(Map::idx(t))]; }
    const Entity* occupantOf(Tile t) const;
    bool visible(int p, Tile t) const { return sight_[static_cast<size_t>(p)][static_cast<size_t>(Map::idx(t))] & 1; }
    bool explored(int p, Tile t) const { return sight_[static_cast<size_t>(p)][static_cast<size_t>(Map::idx(t))] != 0; }
    const std::vector<uint8_t>& sight(int p) const { return sight_[static_cast<size_t>(p)]; }

    bool canPlace(int p, Type b, Tile corner) const;
    static Tile cornerFor(Type b, Vec2 at);                         // footprint centred on a point
    Deny canQueue(int p, const Entity& at, Type unit, Tech tech) const;
    bool accepts(Type building, Res r) const;
    Fixed gap(Vec2 from, const Entity& to) const;                   // distance to its edge
    int carryLimit(const Entity& e) const;
    bool reachable(Vec2 from, const Entity& target, Gait as = Gait::First) const;   // on foot, to right beside it
    bool reachable(Vec2 from, Vec2 to, Gait as = Gait::First) const { return connected(from, to, 0, 0.6_fx, as); }

private:
    friend struct Setup;
    friend struct Surroundings;
    World(uint64_t seed, Map land);                                 // bare land, and nobody there
    template <class Archive> void archive(Archive& a);              // save.cpp
    template <class A> friend void io(A& a, World& w);
    bool mend();
    Entity* get(Id id) { return const_cast<Entity*>(find(id)); }
    Id spawn(Type t, uint8_t owner, Vec2 pos);
    void remove(Entity& e);
    void occupy(const Entity& e, bool on);
    void populate();
    void settleValley();                                            // valley.cpp
    void settleCrossing();                                          // crossing.cpp
    void freeBeasts();
    void layBoulders(int count);
    void blazeTrails(const std::vector<Tile>& ends);
    void emit(Event e);                                             // culture.cpp: some of it is remembered
    void keep(uint8_t owner, Deed d, int most);
    void tales();
    // kin.cpp
    enum class Sex : uint8_t { Any, Her, Him };
    Id person(Type t, uint8_t owner, Vec2 pos, Sex sex = Sex::Any);  // somebody with a name and a life before them
    void natives(Entity& hearth);                                   // in the north the others have always lived there
    void family(uint8_t owner, std::span<const Vec2> six, int hunters);  // the first people: two families
    void bear(Entity& child, int mother);
    int evening(int day);                                           // some moment after the meal
    void aged(Life& l, int age);                                    // that many ticks old today
    bool growOld(Entity& e);                                        // ... old; true: and died of it
    void remember(uint8_t owner, int life, Moment m);
    void remember(const Event& e);
    void miss(const Entity& dead);
    Entity* ownPeople(const Entity& e);
    void pairUp();
    bool akin(const Entity& a, const Entity& b) const { return a.owner == b.owner && kinship(player(a.owner), a.life, b.life) != Kin::None; }
    // meeting.cpp
    void meetings();
    void raiseLandmark();
    void clearPlace();
    void trample();
    void openMeeting();
    void setOut(int p, const std::vector<Id>& who);
    void followUp();
    void closeMeeting();
    void attend(Entity& e);
    void matchmake();
    void wed(Id mover);
    void moveOver(Entity& e, const Entity& to);
    // burial.cpp
    void entomb(Entity& g);
    void burials();
    void bury(Entity& e);
    void standBy(Entity& e);
    void endRite(Entity& e);
    void lay(const Entity& bearer, Entity& g);
    void summonMourners(const Entity& g, const Entity& bearer);
    std::optional<Vec2> restingPlace(const Entity& g, const Entity& bearer) const;
    // neighbours.cpp
    void neighbours();
    Vec2 seatBy(const Entity& fire, const Entity& e) const;
    Vec2 bedBy(const Entity& fire, const Entity& e) const;
    bool settleBy(Entity& e, const Entity& fire, Vec2 place, Fixed close);
    int cooling(const Entity& e, bool roof, bool cave) const;       // what the cold takes from them in half a second
    int warmthFor(const Entity& e, Fixed way) const;                // ... and to be on the safe side until they are there
    bool byFire(Vec2 at, int owner) const;                          // near enough to a fire to be warmed by it
    bool carryIn(Entity& e, Entity& fallen);
    void stringBeads(Entity& e);
    void visit(Entity& e);
    void receive(Entity& e, const Entity& camp);
    void keepGift(Entity& e);
    void esteem(int p, int by);
    void befriend(int p);
    Entity* volunteer(int p, const Entity& at, bool own = false);    // own: their family would rather do it themselves
    void paint(Entity& e);
    int spirit(const Entity& e) const;

    void tickHuman(Entity& e);
    void tickAnimal(Entity& e);
    void tickBuilding(Entity& e);
    void tickResource(Entity& e);
    void gather(Entity& e);
    void bringHome(Entity& e);
    void construct(Entity& e);
    void dismantle(Entity& e, Entity& b);
    void reclaim(Entity& b, Id by);
    void fight(Entity& e);
    void plunder(Entity& e, Entity& store);
    std::optional<Res> prize(const Entity& thief, const Entity& store) const;
    int open(uint8_t owner, Res r) const;                           // how much of the stores thieves can find
    void put(uint8_t owner, Res r, int n);                          // into the stores
    void hurt(Entity& victim, int damage, Cause cause, Id by = {});
    void collapse(Entity& person, Cause cause, Id by);
    void perish(Entity& thing, Cause cause, Id by);
    void stand(Entity& person, const Entity& attacker, int damage);
    void stampede(Entity& beast, const Entity& attacker);
    bool approach(Entity& e, const Entity& target, Fixed reach);    // true once within reach
    void walkTo(Entity& e, Vec2 goal);
    bool follow(Entity& e);                                         // true on arrival
    void separate();
    void idle(Entity& e);
    void assign(Entity& e, const Entity& target);
    bool beyond(const Entity& e, const Entity& t) const;            // what children are kept away from
    Entity* nearestResource(const Entity& e, Type like, Vec2 around, int radius);
    Entity* nearestDropoff(const Entity& e, Res r);
    Entity* nearestFoe(const Entity& e, Fixed radius);
    void updateRegions();
    void label(std::vector<uint16_t>& region, Gait as) const;
    void feel(Entity& e);                                           // cold, illness, healing
    void recover(Entity& e);
    // hunt.cpp
    bool hunts(const Entity& beast, uint8_t owner) const;
    int company(Vec2 at, uint8_t owner, Fixed radius = 3);
    bool answers(const Entity& e, Vec2 cry) const;
    int match(const Entity& beast);
    void stalk(Entity& beast, Entity& prey);
    void menace(Entity& beast);
    void alarm(Entity& beast, Entity& prey);
    void lunge(Entity& beast, Id at);
    void pounce(Entity& beast, Entity& prey);
    void slink(Entity& beast, int rest, bool driven);
    bool quails(const Entity& beast) const;
    void ring(const std::vector<Entity*>& band, Vec2 mid, uint32_t until);
    void huddle(Entity& e, Vec2 to, uint32_t until);
    void hold(Entity& e);
    void hurl(Entity& e, Entity& at);
    // nerve.cpp
    bool menaces(const Entity& f, uint8_t owner) const;
    Fixed notice(const Entity& e, const Entity& stranger) const;
    void brace(Entity& e);
    void shock(Entity& e, int by);
    void flee(Entity& e, const Entity& from);
    bool fetch(Entity& e, Fixed radius);
    void grapple(Entity& e, Entity& foe);
    void rouse(uint8_t owner, Vec2 at);                             // noise in the camp
    bool room(const Entity& roof, const Entity& e) const;
    void tend(Entity& e);
    void learn(Entity& e);
    void lieDown(Entity& e);
    void die(Entity& e);
    void sicken(Entity& e);
    int appetite(const Entity& fire, bool dark, bool cold) const;   // ticks between two bites
    void burn(Entity& fire);
    Entity* nearestShelter(const Entity& e, bool fireOnly);
    Entity* apprenticeFor(const Entity& lodge);
    void fell(Entity& tree, Vec2 away, Vec2 from, uint8_t owner);

    // march.cpp
    void packUp(Entity& hearth, Type most, int aside = 0);
    void stow(Entity& e);
    void weary(Entity& e, bool fire, bool roof);
    void watchStep(Entity& e);
    void tumble(Entity& e, Vec2 push);
    bool falls(Entity& e);
    bool overTheEdge(Entity& e, Vec2 away);
    void watchJourney();

    // north.cpp
    World further();
    Vec2 landfall() const;
    void endure();
    void trimLamp(Entity& roof);
    void driftwood();
    void comeAshore(int ashore);
    void bask(Entity& seal);
    void waitForSeal(Entity& hunter);
    void tides();

    // ground.cpp
    void changeGround();
    void light(size_t tile);
    void burnOn();
    void fleeFire();
    void kindle(Entity& e);
    void weather();
    void tread(const Entity& e);
    Fixed going(const Entity& e, Vec2 dir) const;
    uint32_t toll(size_t from, size_t to, Gait as) const;
    uint32_t tollOf(Vec2 a, Vec2 b, Gait as) const;

    // earth.cpp: digging, levelling, pits and fences
    void moveEarth(int x, int y, Fixed by);
    void survey(int x, int y);
    void survey(Entity& site, Fixed level);
    bool fast(int x, int y, const Entity* but) const;
    void shape(const Entity& site, int left);
    void dig(Entity& site, int by);
    int digging(const Entity& e, const Entity& site) const;
    bool yields(int p, Type b, Tile t) const;
    void stepOnto(Entity& e);
    void pitfall(Entity& e, Entity& pit);
    bool struggle(Entity& e);
    Entity* caught(const Entity& pit);
    bool watchPit(Entity& e, Entity& pit);
    Entity* breach(const Entity& e, Vec2 to);
    Vec2 bolt(const Entity& e, Vec2 away, Fixed far) const;
    void moveOn(Entity& e, Type done, Vec2 at);
    bool vast(Tile t, Gait as) const;                               // part of the open country, not of some enclosure

    // loose.cpp: spears, boulders and falling trunks
    void moveBodies();
    void bump(const Knock& k);
    void throwSpear(Entity& e, const Entity& target, int damage, Fixed pace);
    Body spear(const Entity& e, const Entity& target, Fixed pace, Vec2 error) const;
    bool clearThrow(const Entity& e, const Entity& target, Fixed pace) const;
    void swingDown(Entity& tree);
    void heave(Entity& e);
    std::optional<Vec2> pushWay(const Entity& boulder, const Entity& pusher) const;
    Fixed dropFrom(Vec2 p, Vec2 way) const;
    Id spawnBoulder(Vec2 at, uint32_t seed);
    void rockfall(const Entity* below = nullptr);
    void sidestep(Entity& e, Vec2 way);
    Fixed tallness(const Entity& e) const;
    void rollCall();
    void fillGrid();
    template <class F> void nearby(Vec2 p, Fixed radius, F&& f) {   // people and animals whose middle may be this near
        const int r = (radius + 0.5_fx).floor() / 2 + 1, cx = p.x.floor() / 2, cy = p.y.floor() / 2;
        for (int y = std::max(0, cy - r); y <= std::min(kCells - 1, cy + r); ++y)
            for (int x = std::max(0, cx - r); x <= std::min(kCells - 1, cx + r); ++x)
                for (uint16_t s = head_[static_cast<size_t>(y * kCells + x)]; s; s = next_[s])
                    if (isMobile(ents_[s].type)) f(ents_[s]);
    }
    bool findPath(Vec2 from, Vec2 to, Fixed reach, int half, std::vector<Vec2>& out, Gait as);
    bool clearLine(Vec2 a, Vec2 b, Gait as) const;
    std::array<uint16_t, 9> footing(Vec2 p, Gait as) const;
    bool connected(Vec2 from, Vec2 to, Fixed half, Fixed reach, Gait as) const;
    std::optional<Tile> nearestConnected(Vec2 from, Vec2 to, Gait as) const;
    bool firelit(Vec2 p) const;
    void eveningMeal();
    void spoil();
    void newcomers();
    void mourn();
    void rot();
    void cure(const Entity& rack);
    void roast(Entity& pit);
    void grow(Entity& plant);
    void lure(Entity& snare);
    void trap(Entity& e);
    bool cellar(size_t p) const;
    void shelve(Player& pl, Type from, int n);
    void passingHerds();
    void wildlife();
    void rumours();
    void updateSight();
    void watchForStrangers();
    void recountPop();

    uint64_t seed_ = 0;
    bool gentle_ = false;
    Map map_;
    Rng rng_;
    uint32_t now_ = 0, came_ = 0;                                   // came_: when the tribe reached this land
    Meeting meeting_;
    int seals_ = kSeals;                                            // that live along this shore, most of them under water
    std::vector<Entity> ents_;
    std::vector<uint32_t> free_;
    std::vector<uint32_t> generation_;
    std::vector<uint16_t> occupant_;                                // tile -> slot
    std::vector<uint16_t> actors_;                                  // slots of people, animals and buildings, see rollCall. Not saved
    Ground ground_;
    std::vector<uint16_t> burning_;
    Vec2 wind_{0.35_fx, 0.2_fx};
    std::vector<int16_t> high_;                                     // the land in tenths, for a quick look
    std::vector<uint8_t> rough_;                                    // ... and where people have dug: how uneven they left it, in tenths
    Physics physics_;
    std::vector<Knock> knocks_;
    static constexpr int kCells = Map::N / 2;                       // squares of two by two tiles ...
    std::vector<uint16_t> head_, next_;                             // ... and chains of the slots that stand in them
    std::array<Player, kPlayers> players_{};
    std::array<std::vector<uint8_t>, kPlayers> sight_;              // bit 0 visible, bit 1 explored
    std::vector<Event> events_;
    Journal* journal_ = nullptr;

    // path-finder scratch, reused between searches
    std::array<std::vector<uint16_t>, static_cast<size_t>(Gait::Count)> region_;   // tiles with the same label connect; 0 = blocked
    std::vector<uint32_t> mark_, cost_, from_;
    uint32_t stamp_ = 0;
};

// A computer chieftain. It plays through the same commands as a person does.
class Bot {
public:
    explicit Bot(uint8_t player, bool warlike = true, bool generous = false, int roaming = 0) : me_(player), warlike_(warlike), generous_(generous), roaming_(roaming) {}
    void think(World& w);
    struct Memory {                                                 // all it remembers between thoughts, for saved games
        uint32_t since = 0;                                         // when the current stage began
        uint32_t raids = 0;
        uint32_t stage = 0;                                         // 0 at peace, 1 camped near the others, 2 attacking
        uint32_t place = 0;                                         // of that camp: people << 24 | y << 16 | x
    };
    const Memory& memory() const { return m_; }
    void remember(const Memory& m) { m_ = m; }
    bool mingles = true;                                            // sends the unmarried to the meeting
    bool fresh = false;                                             // has been away: goes through everything once, also what it otherwise thinks of now and then

private:
    uint8_t me_;
    bool warlike_, generous_;                                       // the generous make the first step
    int roaming_;                                                   // 1: goes north once it is ready for it, 2: after every winter, ready or not
    Memory m_;
    bool due(const World& w, uint32_t ticks) const { return fresh || w.now() % ticks < 20; }       // time to think of it again?
    void settle(World& w);
    void give(World& w, const Entity& hearth);
    void mingle(World& w);
    void raid(World& w, const Entity& hearth, const std::vector<const Entity*>& hunters);
};

}  // namespace sim
