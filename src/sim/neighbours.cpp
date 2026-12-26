// The other tribe as people: beads strung in quiet hours, gifts carried over to them, and what they think of us.
// A gift asks for a gift. As long as that goes on, nobody comes by night, and friends feed each other.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr int kFriends = 40, kCold = 20;                             // friendship begins there, and is over there
constexpr int kStringing = 40 * kTicksPerSecond;

constexpr int other(int p) { return p == 1 ? 2 : 1; }

void afterwards(Entity& e) { if (e.lastWork != Type::None) e.task = Task::Gather; }

}  // namespace

constexpr Cost kGiftCosts[] = {{}, {}, {0, 0, 0, {.fur = 6}}, {60, 0, 0}};
Cost giftCost(Gift g) { return kGiftCosts[static_cast<size_t>(g)]; }

Deny World::canGive(int p, Gift g) const {
    const Player& pl = player(p);
    if (g == Gift::None || g > Gift::Food) return Deny::Busy;
    const Entity* camp = campOf(other(p));
    if (!camp || (!pl.met && !explored(p, tileOf(camp->pos)))) return Deny::Unknown;
    if (g == Gift::Beads ? pl.beads < 1 : !pl.canPay(giftCost(g))) return Deny::Cost;
    return Deny::None;
}

const Entity* World::campOf(int p) const {
    for (uint16_t s : actors_) if (const Entity& b = ents_[s]; b.owner == p && b.type == Type::Hearth && b.built()) return &b;
    return nullptr;
}

// The nearest grown person with nothing better to do.
Entity* World::volunteer(int p, const Entity& at, bool own) {
    Entity* who = nullptr;
    const auto far = [&](const Entity& e) { return distance(e.pos, at.pos) - (own && akin(e, at) ? 20 : 0); };
    for (uint16_t s : actors_) {
        Entity& e = ents_[s];
        if (e.owner != p || !isHuman(e.type) || child(e) || e.sick || e.downed() || e.within || e.scared(now_) || e.wary > now_) continue;
        if (e.task != Task::Idle && !(e.task == Task::Gather && !e.cargo)) continue;
        if (e.hp * 10 < def(e.type).hp * 7 || !reachable(e.pos, at, peopleOf(e.owner))) continue;
        if (!who || far(e) < far(*who)) who = &e;
    }
    if (who) {
        const Type habit = who->lastWork;
        idle(*who);
        who->lastWork = habit;
        who->pushed = true;
    }
    return who;
}

void World::stringBeads(Entity& e) {
    const Entity* fire = get(e.target);                              // it is work for sitting down with
    const Type habit = e.lastWork;
    if (fire && e.stuck < 100) {
        if (e.work == Work::None) {
            const Vec2 seat = seatBy(*fire, e);
            if (distance(e.pos, seat) > 0.8_fx && !(gap(e.pos, *fire) < 2 && e.stuck > 20)) {
                if (!walkable(tileOf(seat)) || !reachable(e.pos, seat, peopleOf(e.owner))) { if (!approach(e, *fire, 1.2_fx)) return; }
                else {
                    if (e.path.empty() || distance(e.goal, seat) > 0.5_fx) walkTo(e, seat);
                    if (!follow(e)) return;
                }
            }
            halt(e);
            e.stuck = 0;
        }
        turnTo(e, fire->pos);
        e.work = Work::Swing;
        if (++e.workTick < (winter() ? kStringing * 2 / 3 : kStringing)) return;    // no other work calls
        ++players_[e.owner].beads;
        emit({.kind = Event::Beaded, .player = e.owner, .at = e.pos, .who = e.id});
    }
    idle(e);
    e.lastWork = habit;
    afterwards(e);
}

void World::visit(Entity& e) {
    const Entity* camp = campOf(other(e.owner));
    if (!camp || e.stuck > 100) { idle(e); return; }                 // the gift goes back, see keepGift()
    if (!approach(e, *camp, 1.6_fx)) return;
    turnTo(e, camp->pos);
    e.work = Work::Swing;
    if (++e.workTick < 4 * kTicksPerSecond) return;
    receive(e, *camp);
    const Type habit = e.lastWork;
    idle(e);
    e.lastWork = habit;
    if (habit != Type::None) { e.task = Task::Gather; return; }
    if (const Entity* mine = campOf(e.owner)) { e.task = Task::Move; e.home = mine->pos + Vec2{0, 3}; walkTo(e, e.home); }
}

void World::receive(Entity& e, const Entity& camp) {
    Player &guest = players_[e.owner], &host = players_[camp.owner];
    const bool need = host.owed > 0 || host.eats() < mealFor(camp.owner);
    int worth = e.gift == Gift::Beads ? 22 : e.gift == Gift::Furs ? 14 : need ? 26 : 8;
    if (host.giftOn == day()) worth /= 2;                            // not to be bought in one afternoon
    if (e.gift == Gift::Beads) ++host.beads;
    else { host.parts.add(giftCost(e.gift).parts); host.dried += host.feed(giftCost(e.gift).food); }
    host.giftOn = day();
    if (guest.owes) guest.owes = 0;                                  // now they are even
    else if (!host.owes) host.owes = day() + 2;
    emit({.kind = Event::Gave, .player = e.owner, .at = camp.pos, .who = e.id, .type = signOf(e.gift), .value = worth});
    emit({.kind = Event::Given, .player = camp.owner, .at = camp.pos, .who = e.id, .type = signOf(e.gift)});
    e.gift = Gift::None;
    esteem(camp.owner, worth);
}

// What the tribe `p` thinks of the other one, by so much better or worse.
void World::esteem(int p, int by) {
    Player& pl = players_[static_cast<size_t>(p)];
    if (by < 0 && pl.regard > 0) pl.regard /= 2;                     // from a friend it hurts more
    pl.regard = std::clamp(pl.regard + by, -100, 100);
    befriend(p);
}

void World::befriend(int p) {
    Player& pl = players_[static_cast<size_t>(p)];
    const bool now = pl.regard >= (pl.friends ? kCold : kFriends);
    if (now == pl.friends) return;
    pl.friends = now;
    emit({.kind = Event::Befriended, .player = static_cast<uint8_t>(other(p)), .value = now});
}

// Whoever was called away from a visit brings the gift back. After an alarm they go on.
void World::keepGift(Entity& e) {
    if (e.gift == Gift::None || e.task == Task::Visit || e.task == Task::Hold || e.task == Task::Flee || e.task == Task::Attack || e.downed()) return;
    Player& pl = players_[e.owner];
    if (e.gift == Gift::Beads) ++pl.beads;
    else { pl.parts.add(giftCost(e.gift).parts); pl.dried += giftCost(e.gift).food; }
    e.gift = Gift::None;
}

// Once a day: feelings cool, one way and the other, and people remember who still owes a gift.
void World::neighbours() {
    if (dayTick() != kDayTicks * 30 / 100) return;
    for (int p = 1; p < kPlayers; ++p) {
        Player &pl = players_[static_cast<size_t>(p)], &them = players_[static_cast<size_t>(other(p))];
        if (!pl.alive || !them.alive) continue;
        if (const Entity* camp = campOf(other(p)); camp && !pl.met && day() >= 3) {      // a still, cold morning
            pl.met = true;
            emit({.kind = Event::Smoke, .player = static_cast<uint8_t>(p), .at = camp->pos});
        }
        const int rests = inLaws() ? kFriends : 0;                  // where a sister lives one does not steal
        pl.regard += pl.regard > rests ? -std::min(3, pl.regard - rests) : std::min(std::max(4, -pl.regard / 5), rests - pl.regard);        // anger burns down like any fire
        befriend(p);
        if (pl.owes && day() > pl.owes + 3) {
            pl.owes = 0;
            emit({.kind = Event::Slighted, .player = static_cast<uint8_t>(p)});
            esteem(other(p), -12);
        }
        if (pl.friends && pl.owed) emit({.kind = Event::Asks, .player = static_cast<uint8_t>(other(p))});
    }
}

}  // namespace sim
