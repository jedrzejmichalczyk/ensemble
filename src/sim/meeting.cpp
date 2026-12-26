// The meeting. In spring and in autumn the two tribes of a valley sit at one fire about halfway between their camps, where a stone, a tree
// or a spring has marked the place for longer than anybody remembers, and whoever has nobody looks around. In a small tribe everybody is
// soon a cousin of everybody else: a partner has to come from somewhere.
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <utility>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr int kReminds = kDayTicks * 40 / 100;                      // the day before
constexpr int kClears = kDayTicks * 22 / 100;                       // first light
constexpr int kOpens = kDayTicks * 31 / 100, kCloses = kDayTicks * 68 / 100;
constexpr uint32_t kAnswer = 40 * kTicksPerSecond;
constexpr int kTooLate = kDayTicks * 57 / 100;                      // whoever sets out now finds nobody there any more
constexpr int kFew = 10;                                             // people
constexpr int kAsk = 3;                                              // couples in one day, the refused ones included

constexpr bool meetingDay(int day) { return day % 3 == 0; }          // the thaw and autumn, of a year of six days

// Grown, and without anybody.
bool single(const World& w, const Entity& e) {
    if (!isHuman(e.type) || w.child(e) || e.old || e.life < 0) return false;
    const std::vector<Life>& lives = w.player(e.owner).lives;
    const int mate = lives[static_cast<size_t>(e.life)].mate;
    return mate < 0 || (lives[static_cast<size_t>(mate)].gone && lives[static_cast<size_t>(mate)].gone + 2 <= w.day());      // or they are over it
}

// Not from a sickbed, and not from beside somebody who needs them just now.
bool canLeave(const Entity& e) {
    return !e.sick && !e.downed() && !e.airborne && e.task != Task::Attack && e.task != Task::Tend && e.task != Task::Bury && e.task != Task::Learn;
}

}  // namespace

bool World::wentToMeet(int p) const {
    return std::any_of(meeting_.guests.begin(), meeting_.guests.end(), [&](Id id) { const Entity* e = find(id); return e && e->owner == p; });
}

std::vector<Id> World::unmarried(int p) const {
    std::vector<Id> all;
    for (uint16_t s : actors_) {
        const Entity& e = ents_[s];
        if (e.owner != p || !single(*this, e)) continue;
        if (!meeting_.on || reachable(e.pos, meeting_.at, peopleOf(p))) all.push_back(e.id);
    }
    return all;
}

bool World::atMeeting(const Entity& e) const { return e.task == Task::Meet && e.path.empty() && distance(e.pos, meeting_.at) < 4.5_fx; }

// Not after a raid; but whoever has many without a partner forgives sooner.
bool World::willing(int p) const { return player(p).regard >= -20 - 10 * std::min(static_cast<int>(unmarried(p).size()), 5); }

bool World::inLaws() const {
    for (int p = 1; p < kPlayers; ++p) for (const Life& l : player(p).lives) if (l.from >= 0 && !l.gone) return true;
    return false;
}

void World::meetings() {
    Meeting& m = meeting_;
    if (dayTick() == kOpens && meetingDay(day())) openMeeting();
    if (dayTick() == kClears && meetingDay(day()) && find(m.mark)) clearPlace();
    if (dayTick() == kReminds && meetingDay(day() + 1)) {
        if (!find(m.mark)) raiseLandmark();
        if (nextMeeting()) for (uint8_t p = 1; p < kPlayers; ++p) emit({.kind = Event::Eve, .player = p, .at = m.at, .value = willing(3 - p)});
    }
    if (dayTick() == 0 && find(m.mark)) trample();
    if (!m.on) {
        if (Entity* fire = get(m.fire)) {                           // it burns down in the evening, and by morning the wind has taken the ashes
            if (dayTick() >= kDusk) fire->fuel = 0;
            if (day() != m.day) { remove(*fire); m.fire = {}; }
        }
        return;
    }
    if (dayTick() >= kCloses) closeMeeting();
    else if (now_ % 10 == 0) matchmake(), followUp();
}

// It has always been there: on dry, level ground about halfway, where no beast has its den, and something stands there that can be seen from afar.
// Laid out with the valley. A game from before there was such a place gets one the day before the next meeting.
void World::raiseLandmark() {
    if (map_.kind != Land::Valley || map_.north >= kOpen) return;
    const Vec2 a = homeOf(1), b = homeOf(2);
    const auto room = [&](Tile c) {                                 // for the fire, those who sit at it, and what stands behind them
        for (int y = -5; y <= 2; ++y)
            for (int x = -5; x <= 2; ++x) {
                const Tile t{c.x + x, c.y + y};
                if (!Map::inside(t) || !map_.passableGround(t) || map_.height(t) < 0.12_fx || abs(map_.height(t) - map_.height(c)) > 0.8_fx) return false;
                if (const Entity* o = occupantOf(t); o && o->type != Type::Tree) return false;
            }
        return true;
    };
    const auto quiet = [&](Vec2 p, Fixed far) {
        return std::none_of(ents_.begin(), ents_.end(), [&](const Entity& e) {
            return (e.type == Type::Mammoth || e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear || e.type == Type::Cave || e.type == Type::Boulder) &&
                   distance(isAnimal(e.type) ? e.home : e.pos, p) < (e.type == Type::Boulder ? 5 : far);
        });
    };
    // What counts is how far one has to walk, and round the lake that is much further than it looks. In fifths of a step.
    const auto walked = [&](Tile from) {
        std::vector<int> far(static_cast<size_t>(Map::N) * Map::N, INT_MAX);
        std::vector<std::vector<Tile>> due(8);                      // by when their turn comes, modulo eight
        far[static_cast<size_t>(Map::idx(from))] = 0, due[0].push_back(from);
        for (int now = 0, idle = 0; idle < 8; ++now) {
            const std::vector<Tile> turn = std::exchange(due[static_cast<size_t>(now % 8)], {});
            idle = turn.empty() ? idle + 1 : 0;
            for (const Tile t : turn) {
                if (far[static_cast<size_t>(Map::idx(t))] != now) continue;
                for (const Vec2 d : kCompass) {
                    const Tile n{t.x + (d.x > 0.1_fx) - (d.x < -0.1_fx), t.y + (d.y > 0.1_fx) - (d.y < -0.1_fx)};
                    const int then = now + (n.x != t.x && n.y != t.y ? 7 : 5);
                    if (!map_.passableGround(n) || far[static_cast<size_t>(Map::idx(n))] <= then) continue;
                    far[static_cast<size_t>(Map::idx(n))] = then, due[static_cast<size_t>(then % 8)].push_back(n);
                }
            }
        }
        return far;
    };
    const std::vector<int> fromOne = walked(tileOf(a)), fromTwo = walked(tileOf(b));
    std::optional<Tile> best;
    for (const int far : {15, 10, 0}) {
        int least = INT_MAX;
        for (int y = 8; y < Map::N - 8; ++y)
            for (int x = 8; x < Map::N - 8; ++x) {
                const Vec2 p = center(Tile{x, y});
                const int one = fromOne[static_cast<size_t>(Map::idx({x, y}))], two = fromTwo[static_cast<size_t>(Map::idx({x, y}))];
                if (one == INT_MAX || two == INT_MAX || std::min(one, two) < 75) continue;
                if (const int way = std::max(one, two) + std::abs(one - two) / 2; way < least && room({x, y}) && quiet(p, far)) best = Tile{x, y}, least = way;
            }
        if (best && least < 5 * 55) break;                          // rather a beast in the neighbourhood than half a day on the way
    }
    if (!best) return;
    constexpr Type kinds[] = {Type::TallStone, Type::OldTree, Type::Spring};
    const Type kind = kinds[(seed_ + static_cast<uint64_t>(map_.north)) % 3];
    for (int y = -8; y <= 9; ++y)                                   // a glade, open towards the eye
        for (int x = -8; x <= 9; ++x) {
            const Tile t{best->x + x, best->y + y};
            const int ahead = std::max(x + y, 0);
            if (x * x + y * y > (ahead ? 64 : 42) || !Map::inside(t)) continue;
            if (const Entity* o = occupantOf(t); o && o->type == Type::Tree) remove(*get(o->id));
        }
    meeting_.at = center(*best);
    meeting_.mark = spawn(kind, 0, meeting_.at - (def(kind).footprint % 2 ? Vec2{3, 3} : Vec2{2.5_fx, 2.5_fx}));
    blazeTrails({*best});
    updateRegions();
    trample();
    for (size_t p = 1; p < kPlayers; ++p)                           // everybody has been there, if only as a child
        for (int y = -7; y <= 7; ++y)
            for (int x = -7; x <= 7; ++x)
                if (const Tile t{best->x - 1 + x, best->y - 1 + y}; Map::inside(t) && x * x + y * y <= 50) sight_[p][static_cast<size_t>(Map::idx(t))] |= 2;
}

// The smoke and the voices of two tribes carry far: whatever has come to live here since the last time moves off before anybody arrives.
void World::clearPlace() {
    const Vec2 at = meeting_.at;
    for (uint16_t s : actors_) {
        Entity& e = ents_[s];
        if ((e.type != Type::Wolf && e.type != Type::Lion && e.type != Type::Bear && e.type != Type::Mammoth) || e.downed() || e.trapped > now_ || min(distance(e.home, at), distance(e.pos, at)) > 18) continue;
        std::optional<Vec2> best;
        for (const int far : {21, 25, 30})
            for (const Vec2 d : kCompass) {
                const Vec2 to = at + d * far;
                if (!Map::inside(tileOf(to)) || !walkable(tileOf(to)) || map_.water(tileOf(to)) || distance(to, homeOf(1)) < 18 || distance(to, homeOf(2)) < 18) continue;
                if ((!best || distance(e.pos, to) < distance(e.pos, *best)) && connected(e.pos, to, 0, 0, gaitOf(e.type, 0))) best = to;
            }
        if (!best) continue;
        idle(e);
        e.home = *best;
        e.task = Task::Flee;
        walkTo(e, *best);
    }
}

// So many feet through so many years: no grass grows round the fire, and none burns there.
void World::trample() {
    const Tile c = tileOf(meeting_.at);
    for (int y = -3; y <= 3; ++y)
        for (int x = -3; x <= 3; ++x)
            if (const Tile t{c.x + x, c.y + y}; Map::inside(t) && x * x + y * y <= 10) {
                uint16_t& worn = ground_.worn[static_cast<size_t>(Map::idx(t))];
                worn = std::max(worn, static_cast<uint16_t>(kWellWorn * (x * x + y * y <= 2 ? 11 : x * x + y * y <= 5 ? 7 : 4) / 10));
            }
}

bool World::common(Vec2 p) const { return find(meeting_.mark) && distance(p, meeting_.at - Vec2{1.2_fx, 1.2_fx}) < 6; }

int World::nextMeeting() const {
    if (!find(meeting_.mark) || !player(1).alive || !player(2).alive) return 0;
    return day() > 0 && meetingDay(day()) && dayTick() < kOpens ? day() : day() + 3 - day() % 3;
}

int World::soonMeeting() const {
    if (meeting_.on) return day();
    const int next = nextMeeting();
    return next == day() || (next == day() + 1 && dayTick() >= kReminds) ? next : 0;
}

void World::openMeeting() {
    if (!find(meeting_.mark)) raiseLandmark();
    if (!find(meeting_.mark) || !campOf(1) || !campOf(2) || !player(1).alive || !player(2).alive || !player(1).met || !player(2).met) { meeting_.going.clear(); return; }
    if (Entity* old = get(meeting_.fire)) remove(*old);
    Meeting next{.day = day(), .on = true, .mark = meeting_.mark, .at = meeting_.at};
    std::copy(std::begin(meeting_.said), std::end(meeting_.said), next.said);
    const std::vector<Id> going = std::exchange(meeting_, std::move(next)).going;
    for (uint8_t p = 1; p < kPlayers; ++p) emit({.kind = Event::Meeting, .player = p, .at = meeting_.at, .value = willing(3 - p)});
    for (uint8_t p = 1; p < kPlayers; ++p) {
        std::vector<Id> who = unmarried(p);
        std::erase_if(who, [&](Id id) { return std::find(going.begin(), going.end(), id) == going.end(); });
        setOut(p, who);
    }
}

// Whoever was told that they may go does go, and nobody has to think of it: if they were ill in the morning, or beside somebody who was hurt, then later.
// And whoever ran from a wolf on the way takes heart again.
void World::followUp() {
    Meeting& m = meeting_;
    std::vector<Id> ready[kPlayers];
    for (Goer& g : m.goers) {
        const Entity* e = find(g.who);
        if (!e || e->owner != g.owner) continue;
        if (atMeeting(*e)) g.how = Goer::Sat;
        const bool own = e->task == Task::Idle || e->task == Task::Gather || e->task == Task::Return || e->task == Task::Build || e->task == Task::Warm || e->task == Task::Rest || e->task == Task::Mourn;
        if (g.how != Goer::Turned && own && e->hp * 2 >= def(e->type).hp && dayTick() < kTooLate) ready[g.owner].push_back(g.who);
    }
    for (uint8_t p = 1; p < kPlayers; ++p) {
        if (ready[p].empty()) continue;
        std::vector<Id> who = unmarried(p);
        std::erase_if(who, [&](Id id) { return std::find(ready[p].begin(), ready[p].end(), id) == ready[p].end(); });
        if (willing(3 - p)) for (const Id id : who) if (std::find(m.guests.begin(), m.guests.end(), id) == m.guests.end()) emit({.kind = Event::SetOut, .player = p, .at = find(id)->pos, .who = id});
        setOut(p, who);
    }
}

void World::setOut(int p, const std::vector<Id>& who) {
    const bool will = willing(3 - p);                               // nobody sets out for a fire at which nobody will sit
    for (const Id id : who) {
        Entity& e = *get(id);
        if (e.owner != p) continue;
        auto goer = std::find_if(meeting_.goers.begin(), meeting_.goers.end(), [&](const Goer& g) { return g.who == id; });
        if (goer == meeting_.goers.end()) goer = meeting_.goers.insert(goer, {id, e.owner, e.life});
        if (!will || !canLeave(e) || e.task == Task::Meet) continue;
        if (goer->how != Goer::Sat) goer->how = Goer::Went;
        if (std::find(meeting_.guests.begin(), meeting_.guests.end(), id) == meeting_.guests.end()) meeting_.guests.push_back(id);
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.pushed = true;
        e.task = Task::Meet;
    }
}

int World::suits(const Entity& e) const {
    if (e.life < 0) return 0;
    const std::vector<Id> others = unmarried(3 - e.owner);
    return static_cast<int>(std::count_if(others.begin(), others.end(), [&](Id id) { const Entity& o = *find(id); return her(o.name) != her(e.name) && !related(e.owner, e.life, o.owner, o.life); }));
}

void World::closeMeeting() {
    if (meeting_.asking()) wed(fairMover());
    meeting_.on = false;
    meeting_.one = meeting_.two = {};
    for (uint8_t p = 1; p < kPlayers; ++p) emit({.kind = Event::Parted, .player = p, .at = meeting_.at, .value = wentToMeet(p) ? meeting_.couples : -1});
}

// There and, when it is over, home again.
void World::attend(Entity& e) {
    Meeting& m = meeting_;
    const Gait as = peopleOf(e.owner);
    if (!m.on || e.stuck > 100) {
        const Type habit = e.lastWork;
        if (m.on) for (Goer& g : m.goers) if (g.who == e.id && g.how != Goer::Sat) g.how = Goer::Turned;
        idle(e);
        e.lastWork = habit;
        if (const Entity* mine = campOf(e.owner)) { e.task = Task::Move; walkTo(e, mine->pos + Vec2{0, 3}); }
        return;
    }
    // It is a long way on a frosty morning, so nobody sets out cold: first to their own fire.
    if (const Fixed way = distance(e.pos, m.at); way > 8)
        if (const Entity* own = nearestShelter(e, true); own && distance(e.pos, own->pos) < way && e.warmth < (byFire(e.pos, e.owner) ? 900 : std::min(warmthFor(e, way), 600))) {
            if (approach(e, *own, 1.3_fx)) e.path.clear();
            return;
        }
    const Entity* fire = find(m.fire);
    if (!fire) {
        if (distance(e.pos, m.at) > 1.6_fx) {
            if (e.path.empty() || distance(e.goal, m.at) > 1) walkTo(e, m.at);
            follow(e);
            return;
        }
        halt(e);
        if (!walkable(tileOf(m.at))) return;
        m.fire = spawn(Type::Campfire, 0, m.at);
        Entity& lit = *get(m.fire);
        lit.progress = def(Type::Campfire).makeTicks;
        lit.fuel = 30;
        return;                                                     // `e` may be gone from under us
    }
    // Half a circle, as at home; the two who have found each other sit in front.
    Vec2 seat = seatBy(*fire, e);
    if (e.id == m.one || e.id == m.two) { const Fixed angle = 0.785_fx + (e.id == m.one ? 0.17_fx : -0.17_fx); seat = fire->pos + Vec2{sin(angle), cos(angle)} * 2.3_fx; }
    if (!walkable(tileOf(seat)) || !reachable(e.pos, seat, as)) { if (approach(e, *fire, 0.8_fx)) halt(e); }
    else if (distance(e.pos, seat) < 0.7_fx || (gap(e.pos, *fire) < 2.5_fx && e.stuck > 20)) halt(e), e.stuck = 0;
    else {
        if (e.path.empty() || distance(e.goal, seat) > 0.5_fx) walkTo(e, seat);
        follow(e);
    }
    if (e.path.empty()) turnTo(e, fire->pos);
}

// Whoever is of about the same age, and no cousin.
void World::matchmake() {
    Meeting& m = meeting_;
    if (m.asking()) {
        const Entity *a = find(m.one), *b = find(m.two);
        if (!a || !b || a->task != Task::Meet || b->task != Task::Meet) m.one = m.two = {};      // scared off, or called away
        else if (now_ >= m.until) wed(fairMover());
        return;
    }
    std::vector<const Entity*> side[kPlayers];
    for (const Id id : m.guests) if (const Entity* e = find(id); e && isHuman(e->type) && !e->sick && atMeeting(*e)) side[e->owner].push_back(e);
    if (side[1].empty() || side[2].empty()) return;
    if (!m.quiet) m.quiet = now_ + 12 * kTicksPerSecond;            // first one looks into the fire
    if (now_ < m.quiet || m.couples + static_cast<int>(m.refused.size()) / 2 >= kAsk) return;
    const Entity *one = nullptr, *two = nullptr;
    for (const Entity* a : side[1])
        for (const Entity* b : side[2]) {
            const auto apart = [&](const Entity* x, const Entity* y) { return std::abs(lifeOf(*x).born - lifeOf(*y).born); };
            if (her(a->name) == her(b->name) || related(1, a->life, 2, b->life) || (one && apart(a, b) >= apart(one, two))) continue;
            bool asked = false;
            for (size_t i = 0; i + 1 < m.refused.size(); i += 2) asked |= m.refused[i] == a->id && m.refused[i + 1] == b->id;
            if (!asked) one = a, two = b;
        }
    if (!one) return;
    m.one = one->id, m.two = two->id;
    m.until = now_ + kAnswer;
    emit({.kind = Event::Courting, .player = 1, .at = m.at, .who = m.one, .target = m.two});
    emit({.kind = Event::Courting, .player = 2, .at = m.at, .who = m.two, .target = m.one});
}

// One for one: whoever has taken somebody gives somebody next. Friends do not count so closely. A handful of people cannot spare anybody.
Deny World::canWed(Id mover) const {
    const Entity* e = find(mover);
    if (!e) return Deny::Busy;
    for (const Id id : {meeting_.one, meeting_.two}) if (const Entity* x = find(id); !x || x->task != Task::Meet) return Deny::Busy;      // struck down, scared off or called away a moment ago
    const Player &from = player(e->owner), &to = player(3 - e->owner);
    if (from.pop < kFew && from.pop < to.pop) return Deny::Few;
    return to.took >= (from.friends ? 2 : 1) ? Deny::Turn : Deny::None;     // there is room for one more, even where no child would find any
}

Id World::fairMover() const {
    const bool a = canWed(meeting_.one) == Deny::None, b = canWed(meeting_.two) == Deny::None;
    if (a != b) return a ? meeting_.one : meeting_.two;
    if (!a) return {};
    const int owed = player(1).took ? player(1).took : player(1).pop - player(2).pop;       // of the first tribe to the second
    return owed > 0 ? meeting_.one : meeting_.two;
}

void World::wed(Id mover) {
    Meeting& m = meeting_;
    m.quiet = now_ + 6 * kTicksPerSecond;
    Entity *e = get(mover), *stays = get(mover == m.one ? m.two : m.one);
    if (!e || !stays) {
        m.refused.push_back(m.one), m.refused.push_back(m.two);
        m.one = m.two = {};
        return;
    }
    m.one = m.two = {};
    ++m.couples;
    moveOver(*e, *stays);
    std::vector<Life>& all = players_[stays->owner].lives;
    for (const auto& [a, b] : {std::pair{e, stays}, std::pair{stays, e}}) {
        all[static_cast<size_t>(a->life)].mate = b->life;
        all[static_cast<size_t>(a->life)].since = static_cast<uint16_t>(day());
    }
    std::erase_if(m.guests, [&](Id id) { return id == e->id || id == stays->id; });
    m.pairs.push_back(stays->id), m.pairs.push_back(e->id);
    emit({.kind = Event::Paired, .player = stays->owner, .at = stays->pos, .who = stays->id, .target = e->id});
    keep(stays->owner, {.kind = Deed::Joined, .who = e->name}, 3);
    for (int p = 1; p < kPlayers; ++p) esteem(p, 25);               // it binds both sides, see also neighbours()
    for (Entity* who : {e, stays}) {
        const Type habit = who->lastWork;
        idle(*who);
        who->lastWork = habit;
        if (const Entity* camp = campOf(who->owner)) { who->task = Task::Move; walkTo(*who, camp->pos + Vec2{0, 3}); }
    }
}

// From one fire to the other: with a name, an age and what they are known for. Their own people remember them.
void World::moveOver(Entity& e, const Entity& to) {
    Player &old = players_[e.owner], &now = players_[to.owner];
    Life& was = old.lives[static_cast<size_t>(e.life)];
    was.gone = static_cast<uint16_t>(day());
    was.away = true;
    remember(e.owner, e.life, {.kind = Moment::Left, .who = to.name});
    Life l{.name = was.name, .day = was.gone, .came = true, .from = e.life, .born = was.born, .dies = was.dies};
    for (const Moment& m : was.story) if (m.who < 0 && m.kind != Moment::North) l.story.push_back(m);
    --old.took, ++now.took;
    emit({.kind = Event::Moved, .player = e.owner, .at = e.pos, .who = to.id, .target = e.id});
    e.owner = to.owner;
    e.life = static_cast<int>(now.lives.size());
    e.cargo = 0;
    e.lastWork = Type::None;
    e.missing = 0;
    now.lives.push_back(std::move(l));
}

}  // namespace sim
