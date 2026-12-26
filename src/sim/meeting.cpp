// The meeting. In spring and in autumn the two tribes of a valley sit at one fire halfway between their camps, and whoever has
// nobody looks around. In a small tribe everybody is soon a cousin of everybody else: a partner has to come from somewhere.
#include <algorithm>
#include <cstdlib>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr int kOpens = kDayTicks * 31 / 100, kCloses = kDayTicks * 68 / 100;
constexpr uint32_t kAnswer = 40 * kTicksPerSecond;
constexpr int kFew = 10;                                             // people
constexpr int kAsk = 3;                                              // couples in one day, the refused ones included

}  // namespace

bool World::wentToMeet(int p) const {
    return std::any_of(meeting_.guests.begin(), meeting_.guests.end(), [&](Id id) { const Entity* e = find(id); return e && e->owner == p; });
}

std::vector<Id> World::unmarried(int p) const {
    std::vector<Id> all;
    const std::vector<Life>& lives = player(p).lives;
    for (uint16_t s : actors_) {
        const Entity& e = ents_[s];
        if (e.owner != p || !isHuman(e.type) || child(e) || e.old || e.sick || e.downed() || e.airborne || e.life < 0) continue;
        if (e.task == Task::Attack || e.task == Task::Tend || e.task == Task::Bury || e.task == Task::Learn) continue;
        const int mate = lives[static_cast<size_t>(e.life)].mate;
        if (mate >= 0 && (!lives[static_cast<size_t>(mate)].gone || lives[static_cast<size_t>(mate)].gone + 2 > day())) continue;    // taken, or not over it yet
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
    if (dayTick() == kOpens && (season() == Season::Spring || season() == Season::Autumn)) openMeeting();
    if (!m.on) {
        if (Entity* fire = get(m.fire)) {                           // it burns down in the evening, and by morning the wind has taken the ashes
            if (dayTick() >= kDusk) fire->fuel = 0;
            if (day() != m.day) { remove(*fire); m.fire = {}; }
        }
        return;
    }
    if (dayTick() >= kCloses) closeMeeting();
    else if (now_ % 10 == 0) matchmake();
}

// On dry, level ground with a way to it from both sides and no beasts about, so that nobody has to walk far.
void World::openMeeting() {
    const Entity *a = campOf(1), *b = campOf(2);
    if (map_.kind != Land::Valley || !a || !b || !player(1).alive || !player(2).alive || !player(1).met || !player(2).met) return;
    const auto good = [&](Vec2 p) {
        const Tile c = tileOf(p);
        for (int y = -2; y <= 2; ++y)
            for (int x = -2; x <= 2; ++x)
                if (const Tile t{c.x + x, c.y + y}; !Map::inside(t) || !walkable(t) || map_.water(t) || abs(map_.height(center(t)) - map_.height(p)) > 0.8_fx) return false;
        return reachable(p, *a) && reachable(p, *b) && std::none_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
            const Type t = ents_[s].type;
            return (t == Type::Mammoth || t == Type::Wolf || t == Type::Lion || t == Type::Bear) && distance(ents_[s].pos, p) < 13;
        });
    };
    std::optional<Vec2> best;
    Fixed least = 1000;
    for (int y = 4; y < Map::N - 4; y += 2)
        for (int x = 4; x < Map::N - 4; x += 2) {
            const Vec2 p = center(Tile{x, y});
            const Fixed one = distance(a->pos, p), two = distance(b->pos, p), far = max(one, two);
            if (min(one, two) > 15 && far < least && good(p)) best = p, least = far;
        }
    if (!best) return;
    if (Entity* old = get(meeting_.fire)) remove(*old);
    meeting_ = {.day = day(), .on = true, .at = *best};
    for (uint8_t p = 1; p < kPlayers; ++p) emit({.kind = Event::Meeting, .player = p, .at = *best, .value = willing(3 - p)});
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
        idle(e);
        e.lastWork = habit;
        if (const Entity* mine = campOf(e.owner)) { e.task = Task::Move; walkTo(e, mine->pos + Vec2{0, 3}); }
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
