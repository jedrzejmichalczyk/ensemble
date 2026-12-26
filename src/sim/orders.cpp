// What players may ask for, and how a person takes an order.
#include <algorithm>
#include <cstdlib>
#include "sim/helpers.h"
#include "sim/journal.h"

namespace sim {
namespace {

// A hunter's or fisher's catch goes straight into the cold.
bool chills(const Entity& pit, const Entity& e) { return pit.type == Type::StoragePit && (e.cargoFrom == Type::Carcass || e.cargoFrom == Type::Shoal || e.cargoFrom == Type::Snare); }

std::vector<Tile> under(Type b, Tile corner) {
    std::vector<Tile> out;
    for (int i = 0, n = def(b).footprint; i < n * n; ++i) out.push_back({corner.x + i % n, corner.y + i / n});
    return out;
}

}  // namespace

int World::carryLimit(const Entity& e) const {
    if (e.cargoFrom == Type::Snare) return kHare * 5;
    if (child(e)) return 5;
    if (e.cargoFrom == Type::Hearth) return kLoot;
    return (e.cargoFrom == Type::Carcass ? 30 : 10) + (player(e.owner).has(Tech::Baskets) ? 5 : 0);
}

Deny World::canQueue(int p, const Entity& at, Type unit, Tech tech) const {
    const Player& pl = player(p);
    if (at.owner != p || !isBuilding(at.type) || !at.built() || at.undone || at.queue.size() >= 5) return Deny::Busy;
    if (unit != Type::None) {
        if (unit == Type::Hunter && at.type == Type::Lodge) {
            if (!pl.canPay(def(unit).cost)) return Deny::Cost;
            return const_cast<World*>(this)->apprenticeFor(at) ? Deny::None : Deny::People;
        }
        if (unit != Type::Gatherer || at.type != Type::Hearth) return Deny::Busy;
        if (!pl.canPay(def(unit).cost)) return Deny::Cost;
        int coming = 0;
        for (const Entity& e : ents_)
            if (e.owner == p)
                for (const Job& j : e.queue) coming += j.unit != Type::None;
        return pl.pop + coming >= pl.popCap ? Deny::Pop : motherToBe(p, coming) < 0 ? Deny::Parents : Deny::None;
    }
    if (tech >= Tech::Count || def(tech).at != at.type || pl.has(tech)) return Deny::Busy;
    for (const Entity& e : ents_)
        if (e.owner == p)
            for (const Job& j : e.queue)
                if (j.unit == Type::None && j.tech == tech) return Deny::Busy;
    if (def(tech).needs != Tech::Count && !pl.has(def(tech).needs)) return Deny::Know;
    return pl.canPay(def(tech).cost) ? Deny::None : Deny::Cost;
}

void World::apply(const Command& given) {
    if (given.player == 0 || given.player >= kPlayers || !player(given.player).alive) return;
    if (given.type > Type::Count || given.tech > Tech::Count || given.units.size() > kMaxEntities) return;
    Command c = given;                                              // orders may come from anywhere: keep them inside the valley
    c.at = {clamp(c.at.x, 0, Map::N), clamp(c.at.y, 0, Map::N)};
    c.to = {clamp(c.to.x, 0, Map::N), clamp(c.to.y, 0, Map::N)};
    if (journal_) journal_->orders.push_back({now_, c});
    rollCall();                                                     // the same people in the same order, whether the game was just loaded or not
    Player& pl = players_[c.player];
    auto pay = [&](Cost k, int sign) {
        if (sign > 0) pl.eat(k.food);
        else pl.dried += k.food;
        pl.wood -= sign * k.wood;
        pl.stone -= sign * k.stone;
        pl.parts.add(k.parts, -sign);
    };
    auto deny = [&](Deny why) {
        emit({.kind = Event::Denied, .player = c.player, .at = c.at, .value = static_cast<int>(why)});
    };
    // Only the player's own living people listen.
    std::vector<Entity*> people;
    bool shy = false;
    for (Id id : c.units)
        if (Entity* e = get(id); e && e->owner == c.player && isHuman(e->type) && !e->downed()) {
            if (e->scared(now_) && c.kind != Command::Move && c.kind != Command::Rest) { shy = true; continue; }   // to run is all they will hear of
            e->pushed = c.kind != Command::Rest;
            e->rounds = false;
            if (c.kind != Command::Rest) e->upTill = now_ + 45 * kTicksPerSecond;
            people.push_back(e);
        }

    if (shy && people.empty()) { deny(Deny::Afraid); return; }
    const auto willing = [&](Id who) { emit({.kind = Event::Willing, .player = c.player, .at = find(who)->pos, .who = who, .target = c.target, .type = c.type, .value = static_cast<int>(c.kind)}); };
    // Of those who were told, or of everybody if nobody was: the one who has the shortest way to some work with their hands. `way` below 0: cannot get there.
    const auto nearestHand = [&](const auto& way, bool fire) {     // on the march everybody can see to a fire
        Id who;
        Fixed least = 0;
        bool any = false;
        const auto ask = [&](const Entity& e) {
            if (e.owner != c.player || !isHuman(e.type) || e.downed() || child(e) || e.scared(now_) || (e.type != Type::Gatherer && !(fire && pl.marching))) return;
            any = true;
            if (const Fixed d = way(e); d >= 0 && (!who || d < least)) who = e.id, least = d;
        };
        if (people.empty()) for (const uint16_t s : actors_) ask(ents_[s]);
        else for (const Entity* e : people) ask(*e);
        if (!who) deny(any ? Deny::Stuck : Deny::People);
        return who;
    };

    switch (c.kind) {
        case Command::Move:
        case Command::AttackMove: {
            // Spread the group over free tiles spiralling out from the clicked point.
            std::vector<Vec2> spots;
            const Tile mid = tileOf(c.at);
            for (int r = 0; r < 12 && spots.size() < people.size(); ++r)
                for (int y = -r; y <= r && spots.size() < people.size(); ++y)
                    for (int x = -r; x <= r && spots.size() < people.size(); ++x) {
                        if (std::max(std::abs(x), std::abs(y)) != r) continue;
                        const Tile t{mid.x + x, mid.y + y};
                        if (walkable(t)) spots.push_back(r == 0 ? c.at : center(t));
                    }
            for (size_t i = 0; i < people.size() && !spots.empty(); ++i) {
                Entity& e = *people[i];
                idle(e);
                e.task = Task::Move;
                e.aggressive = c.kind == Command::AttackMove;
                e.lastWork = Type::None;
                e.home = spots[std::min(i, spots.size() - 1)];
                walkTo(e, e.home);
            }
            if (!people.empty() && !people[0]->path.empty()) {  // forests hide long detours: say so before somebody freezes on one
                Fixed way = 0;
                Vec2 at = people[0]->pos;
                for (const Vec2 p : people[0]->path) { way += distance(at, p); at = p; }
                if (way > 40 && way > distance(people[0]->pos, c.at) * 5 / 2) deny(Deny::Far);
            }
            break;
        }
        case Command::Hold: {
            Vec2 mid;
            for (const Entity* e : people) mid += e->pos * Fixed::ratio(1, static_cast<int>(people.size()));
            if (!people.empty() && !walkable(tileOf(mid))) mid = people[0]->pos;
            for (Entity* e : people) { idle(*e); e->lastWork = Type::None; }
            ring(people, mid, ~0u);
            break;
        }
        case Command::Target:
            if (Entity* g = get(c.target); g && g->type == Type::Grave) {
                if (g->owner != c.player || !g->unburied()) break;
                Entity* who = nullptr;
                for (Entity* e : people) if (!child(*e) && (!who || distance(e->pos, g->pos) < distance(who->pos, g->pos))) who = e;
                if (!who) { deny(Deny::People); break; }
                for (uint16_t s : actors_) if (Entity& o = ents_[s]; o.type != Type::None && o.task == Task::Bury && o.target == g->id && o.id != who->id) idle(o);
                if (who->task == Task::Bury && who->target == g->id) break;
                if (g->rite == Rite::Carried) g->rite = Rite::Lying;
                const Type habit = who->lastWork;
                idle(*who);
                who->lastWork = habit;
                who->task = Task::Bury;
                who->target = g->id;
            } else if (const Entity* t = find(c.target); t && !ripe(t->type)) deny(Deny::Bare);
            else if (t) {
                // Behind trees or water: they do what they can, and may find another one close by. But somebody has to say why they come back with nothing.
                if (isResource(t->type) && t->type != Type::Tree && std::any_of(people.begin(), people.end(), [&](const Entity* e) { return e->type == Type::Gatherer && !reachable(e->pos, *t, peopleOf(c.player)); })) deny(Deny::Stuck);
                const bool any = std::any_of(people.begin(), people.end(), [&](const Entity* e) { return e->id != c.target && !beyond(*e, *t); });
                if (!people.empty() && !any) deny(Deny::Child);     // or nobody learns why nothing happens
                if (t->owner == c.player && t->downed() && t->harm == Cause::Cold && !nearestShelter(*t, true)) { deny(Deny::NoFire); break; }
                for (Entity* e : people)
                    if (e->id != c.target) assign(*e, *t);
            }
            break;
        case Command::Kindle: {
            const Tile t = tileOf(c.at);
            if (!Map::inside(t) || !dry(static_cast<size_t>(Map::idx(t))) || winter()) { deny(Deny::Damp); break; }
            Entity* who = nullptr;
            for (Entity* e : people) if (!child(*e) && (!who || distance(e->pos, c.at) < distance(who->pos, c.at))) who = e;
            if (!who) { deny(Deny::People); break; }
            if (!connected(who->pos, center(t), 0, 1.3_fx, peopleOf(c.player))) { deny(Deny::Stuck); break; }
            idle(*who);
            who->lastWork = Type::None;
            who->task = Task::Kindle;
            who->home = center(t);
            walkTo(*who, center(t));
            willing(who->id);
            break;
        }
        case Command::Build: {
            if (c.type == Type::None || c.type >= Type::Count || !isBuilding(c.type) || c.type == Type::Cave) break;
            const bool fire = c.type == Type::Campfire || c.type == Type::Hearth;         // on the march everybody can make one
            const bool builder = std::any_of(people.begin(), people.end(), [&](auto* e) { return (e->type == Type::Gatherer || (fire && pl.marching)) && !child(*e); });
            if (!builder) { deny(Deny::People); break; }
            if (const Tech first = needs(c.type); first != Tech::Count && !pl.has(first)) { deny(Deny::Know); break; }
            if (!pl.canPay(costOf(c.player, c.type))) { deny(Deny::Cost); break; }
            const bool drawn = isLine(c.type) || c.type == Type::Level;
            const Tile corner = cornerFor(c.type, c.at);
            std::vector<Tile> sites = drawn ? plan(c.player, c.type, c.at, c.to) : std::vector<Tile>{corner};
            if (drawn && sites.empty()) { deny(common(c.at) || common(c.to) ? Deny::Common : Deny::Place); break; }
            if (!drawn && !canPlace(c.player, c.type, corner)) { deny(c.type == Type::Snare && !haresCome(center(corner)) ? Deny::Scared : common(center(corner)) ? Deny::Common : Deny::Place); break; }
            if (c.type == Type::Snare && std::count_if(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::Snare && ents_[s].owner == c.player && haresCome(ents_[s].pos); }) >= kSnares) { deny(Deny::Enough); break; }
            if (c.type == Type::TrapPit && std::count_if(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::TrapPit && ents_[s].owner == c.player; }) >= kTrapPits) { deny(Deny::Enough); break; }
            if (!drawn && shutsIn(c.player, c.type, corner)) { deny(Deny::Shut); break; }
            const Fixed level = levelOf(drawn ? layout(c.type, c.at, c.to) : under(c.type, corner));
            const Fixed half = Fixed::ratio(def(c.type).footprint, 2);
            std::vector<Id> ids;
            for (Entity* e : people) ids.push_back(e->id);
            const Cost one = costOf(c.player, c.type);
            std::vector<Id> laid;
            for (const Tile t : sites) {
                if (!pl.canPay(one)) { deny(Deny::Cost); break; }   // as far as it goes
                if (Entity* old = get(occupantOf(t) ? occupantOf(t)->id : Id{})) {     // it yields
                    if (old->progress <= 0) pay(salvage(*old), -1);
                    remove(*old);
                }
                pay(one, 1);
                const Id site = spawn(c.type, c.player, {Fixed(t.x) + half, Fixed(t.y) + half});
                get(site)->hp = std::max(1, def(c.type).hp / 10);
                get(site)->fallDir = c.to - c.at;
                get(site)->paid = one;
                survey(*get(site), level);
                laid.push_back(site);
            }
            emit({.kind = Event::Placed, .player = c.player, .at = get(laid[0])->pos, .who = laid[0], .type = c.type, .value = static_cast<int>(laid.size())});
            if (isDug(c.type) && frozen(sites[0])) deny(Deny::Frozen);      // a word of advice, no more
            for (size_t i = 0; i < ids.size(); ++i) {               // the nearest first, and not all on one spot
                Entity& e = *get(ids[i]);
                const Entity* where = nullptr;
                Fixed best = 1000;
                for (const Id s : laid) {
                    Fixed d = distance(get(s)->pos, e.pos);
                    if (laid.size() > 1) for (size_t k = 0; k < i; ++k) if (get(ids[k])->target == s) d += 3;
                    if (d < best) { best = d; where = get(s); }
                }
                assign(e, *where);
            }
            break;
        }
        // A fire is not carried off: a new one is laid, and when it burns the old one is taken up. So nobody sits in the dark meanwhile, and nothing is lost if whoever does it is called away.
        case Command::Shift: {
            const Entity* fire = find(c.target);
            if (!fire || fire->type != Type::Campfire || fire->owner != c.player || !fire->built()) break;
            const Tile corner = cornerFor(Type::Campfire, c.at);
            if (!canPlace(c.player, Type::Campfire, corner)) { deny(common(center(corner)) ? Deny::Common : Deny::Place); break; }
            if (shutsIn(c.player, Type::Campfire, corner)) { deny(Deny::Shut); break; }
            const Vec2 there = center(corner);
            const Id mover = nearestHand([&](const Entity& e) { return reachable(e.pos, there, peopleOf(c.player)) ? distance(e.pos, there) : Fixed(-1); }, true);
            if (!mover) break;
            for (const uint16_t s : actors_)                        // thought better of it: the place chosen before is given up
                if (Entity& o = ents_[s]; o.type == Type::Campfire && o.owner == c.player && !o.built() && o.target == c.target) remove(o);
            const Fixed level = levelOf(under(Type::Campfire, corner));
            const Id site = spawn(Type::Campfire, c.player, there);
            get(site)->hp = std::max(1, def(Type::Campfire).hp / 10);
            get(site)->target = c.target;
            get(c.target)->undone = false;
            survey(*get(site), level);
            emit({.kind = Event::Placed, .player = c.player, .at = there, .who = site, .type = Type::Campfire, .value = 1});
            const Type habit = get(mover)->lastWork;                // and then back to work
            assign(*get(mover), *get(site));
            get(mover)->lastWork = habit;
            willing(mover);
            break;
        }
        // What was built is taken apart again, by people and in a third of the time: see dismantle.
        case Command::TakeDown: {
            const Entity* b = find(c.target);
            if (!b || b->owner != c.player || !isBuilding(b->type)) break;
            if (const Deny why = b->undone ? Deny::None : canTakeDown(*b); why != Deny::None) { deny(why); break; }       // to let it stand is always possible
            std::vector<Id> all{b->id};
            if (c.type == b->type && isLine(b->type))
                for (size_t i = 0; i < all.size(); ++i)
                    for (const uint16_t s : actors_)
                        if (const Entity& o = ents_[s]; o.type == c.type && o.owner == c.player && !o.undone == !b->undone && distance(o.pos, find(all[i])->pos) < 1.6_fx && std::find(all.begin(), all.end(), o.id) == all.end()) all.push_back(o.id);
            if (b->undone) {                                        // thought better of it: what is left of it stands, or can be finished
                for (const Id id : all) get(id)->undone = false;
                break;
            }
            const auto done = std::stable_partition(all.begin(), all.end(), [&](Id id) { return find(id)->progress > 0; });
            for (auto it = done; it != all.end(); ++it) reclaim(*get(*it), {});     // nobody has begun there yet
            all.erase(done, all.end());
            if (all.empty()) break;
            const auto way = [&](const Entity& e) {
                Fixed least = -1;
                for (const Id id : all) if (const Fixed d = distance(e.pos, find(id)->pos); (least < 0 || d < least) && reachable(e.pos, *find(id))) least = d;
                return least;
            };
            const Id first = nearestHand(way, b->type == Type::Campfire || b->type == Type::Hearth);
            if (!first) break;
            for (const Id id : all) get(id)->undone = true, get(id)->stood = std::max(get(id)->stood, get(id)->progress);
            for (const uint16_t s : actors_)                        // it was to burn elsewhere: not any more
                if (Entity& o = ents_[s]; o.type == Type::Campfire && o.owner == c.player && o.target == c.target) remove(o);
            std::vector<Id> hands;
            for (const Entity* e : people) if (e->type == Type::Gatherer && !child(*e)) hands.push_back(e->id);
            if (std::find(hands.begin(), hands.end(), first) == hands.end()) hands.push_back(first);
            for (const Id id : hands) {
                Entity& e = *get(id);
                const Id where = *std::min_element(all.begin(), all.end(), [&](Id l, Id r) { return distance(find(l)->pos, e.pos) < distance(find(r)->pos, e.pos); });
                const Type habit = e.lastWork;                      // and then back to work
                assign(e, *find(where));
                e.lastWork = habit;
            }
            willing(first);
            break;
        }
        case Command::Call: {
            const Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->type != Type::Hearth || !b->built()) break;
            if (longNight() && dayTick() > kDayTicks / 2) break;    // they come anyway
            if (dayTick() > kMealtime) { deny(Deny::Late); break; }
            pl.called = pl.called == day() ? 0 : day();
            break;
        }
        case Command::Paint: {
            const Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || (b->type != Type::Cave && b->type != Type::SpiritPole) || !b->built()) break;
            if (nextDeed(c.player, true) < 0) { deny(Deny::Untold); break; }
            constexpr Cost grease{0, 0, 0, {.fat = 5}};             // to bind the ochre
            if (!pl.canPay(grease)) { deny(Deny::Cost); break; }
            Entity* who = nullptr;
            bool painting = false;                                  // one at a time
            for (uint16_t s : actors_) {
                Entity& e = ents_[s];
                if (e.owner != c.player || !isHuman(e.type) || child(e) || e.sick || e.downed() || e.within || e.scared(now_)) continue;
                if (e.task == Task::Paint) { painting = true; break; }
                if (e.task != Task::Idle && !(e.task == Task::Gather && !e.cargo)) continue;
                if (reachable(e.pos, *b, peopleOf(c.player)) && (!who || distance(e.pos, b->pos) < distance(who->pos, b->pos))) who = &e;
            }
            if (painting || !who) { deny(painting ? Deny::Busy : Deny::People); break; }
            pay(grease, 1);
            const Type habit = who->lastWork;
            const Vec2 home = who->home;
            idle(*who);
            who->lastWork = habit;
            who->home = home;
            who->task = Task::Paint;
            who->target = b->id;
            willing(who->id);
            break;
        }
        case Command::Beads: {
            const Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->type != Type::Workshop || !b->built()) break;
            if (!pl.canPay(kBeadCost)) { deny(Deny::Cost); break; }
            const Entity* fire = campOf(c.player);
            Entity* who = fire ? volunteer(c.player, *fire) : nullptr;
            if (!who) { deny(Deny::People); break; }
            pay(kBeadCost, 1);
            who->task = Task::Beads;
            who->target = fire->id;
            willing(who->id);
            break;
        }
        case Command::Lay: {
            Entity* g = c.units.empty() ? nullptr : get(c.units[0]);
            if (!g) break;
            if (const Deny why = canLay(c.player, *g, c.type); why != Deny::None) { deny(why); break; }
            if (c.type == Type::Hunter) { pay(kGraveSpear, 1); g->goods |= kWithSpear; }
            else { --pl.beads; g->goods |= kWithBeads; }
            break;
        }
        case Command::Give: {
            const Gift g = giftOf(c.type);
            if (const Deny why = canGive(c.player, g); why != Deny::None) { deny(why); break; }
            const Entity* home = campOf(c.player);
            Entity* who = home ? volunteer(c.player, *home) : nullptr;
            if (!who) { deny(Deny::People); break; }
            if (!reachable(who->pos, *campOf(3 - c.player), peopleOf(c.player))) { deny(Deny::Stuck); break; }
            if (g == Gift::Beads) --pl.beads;
            else pay(giftCost(g), 1);
            who->gift = g;
            who->task = Task::Visit;
            willing(who->id);
            break;
        }
        case Command::Meet: {
            const int next = nextMeeting();
            if (!meeting_.on && (!next || next > day() + 1)) { deny(Deny::Early); break; }
            std::vector<Id> who = unmarried(c.player);
            if (!c.units.empty()) std::erase_if(who, [&](Id id) { return std::find(c.units.begin(), c.units.end(), id) == c.units.end(); });
            if (c.type == Type::Hearth) who.clear();
            else if (who.empty()) { deny(Deny::Nobody); break; }
            meeting_.said[c.player] = meeting_.on ? day() : next;
            std::erase_if(meeting_.going, [&](Id id) { const Entity* e = find(id); return !e || e->owner == c.player; });
            if (meeting_.on) {                                      // whoever is there, or on the way, and is not named, comes home; also those who stand against a beast just now
                const auto stays = [&](Id id) { const Entity* e = find(id); return e && e->owner == c.player && std::find(who.begin(), who.end(), id) == who.end(); };
                for (Entity& e : ents_) {
                    if (e.type == Type::None || e.task != Task::Meet || !stays(e.id)) continue;
                    const Type habit = e.lastWork;
                    idle(e);
                    e.lastWork = habit;
                    if (const Entity* camp = campOf(e.owner)) { e.task = Task::Move; walkTo(e, camp->pos + Vec2{0, 3}); }
                }
                std::erase_if(meeting_.guests, stays);
                std::erase_if(meeting_.goers, [&](const Goer& g) { return stays(g.who) && std::find(meeting_.pairs.begin(), meeting_.pairs.end(), g.who) == meeting_.pairs.end(); });
            }
            if (meeting_.on) setOut(c.player, who);
            else meeting_.going.insert(meeting_.going.end(), who.begin(), who.end());
            break;
        }
        case Command::Wed: {
            const Id mover = c.units.empty() ? Id{} : c.units[0];
            if (!meeting_.asking() || (mover && mover != meeting_.one && mover != meeting_.two)) break;
            if (const Deny why = mover ? canWed(mover) : Deny::None; why != Deny::None) { deny(why); break; }
            wed(mover);
            break;
        }
        case Command::North: {
            Entity* b = c.units.empty() || c.player != 1 ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->type != Type::Hearth) break;
            if (const Deny why = canGo(c.player); why != Deny::None) { deny(why); break; }
            for (const Job& j : b->queue) pay(j.unit != Type::None ? def(j.unit).cost : def(j.tech).cost, -1);
            b->queue.clear();                                       // paid back once, however often they are told
            players_[c.player].leaving = c.type;                    // once this tick is over
            break;
        }
        case Command::Seals:
            for (Id id : c.units)
                if (Entity* e = get(id); e && e->owner == c.player && isHuman(e->type) && !e->downed() && !child(*e) && !map_.holes.empty()) {
                    idle(*e);
                    e->pushed = e->aggressive = false;
                    e->task = Task::Gather;
                    e->lastWork = Type::Seal;
                    e->home = c.at;
                }
            break;
        case Command::Lamps: players_[c.player].saveFat ^= true; break;
        case Command::Pack: {
            Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->type != Type::Hearth || !b->built()) break;
            for (const Job& j : b->queue) pay(j.unit != Type::None ? def(j.unit).cost : def(j.tech).cost, -1);
            packUp(*b, c.type);
            break;
        }
        case Command::Train:
        case Command::Research: {
            Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b) break;
            const Type unit = c.kind == Command::Train ? c.type : Type::None;
            const Tech tech = c.kind == Command::Research ? c.tech : Tech::Count;
            if (c.kind == Command::Train && (unit >= Type::Count || !isHuman(unit))) break;
            if (const Deny why = canQueue(c.player, *b, unit, tech); why != Deny::None) { deny(why); break; }
            pay(unit != Type::None ? def(unit).cost : def(tech).cost, 1);
            if (unit == Type::Hunter) {  // nobody appears out of thin air: one of us takes up the spear
                Entity* who = apprenticeFor(*b);
                idle(*who);
                who->task = Task::Learn;
                who->target = b->id;
                willing(who->id);
                break;
            }
            b->queue.push_back({unit, tech, 0});
            break;
        }
        case Command::CancelJob: {
            Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->queue.empty()) break;
            const Job j = b->queue.back();
            pay(j.unit != Type::None ? def(j.unit).cost : def(j.tech).cost, -1);
            b->queue.pop_back();
            break;
        }
        case Command::Rally:
            for (Id id : c.units)
                if (Entity* b = get(id); b && b->owner == c.player && isBuilding(b->type)) b->rally = c.at;
            break;
        case Command::Rest:
            for (Entity* e : people) { idle(*e); e->task = Task::Rest; }
            break;
        case Command::Stop:
            for (Entity* e : people) {
                idle(*e);
                e->lastWork = Type::None;
                e->home = e->pos;
                if (night()) e->upTill = now_ + static_cast<uint32_t>((kDayTicks / 5 + kDayTicks - dayTick()) % kDayTicks);     // a watch, till dawn
            }
            break;
    }
    if (c.kind != Command::Meet)                                    // whoever was called away has left the meeting, and does not go back there after the next beast
        for (const Entity* e : people) {
            if (!meeting_.on || e->task == Task::Meet || e->task == Task::Hold) continue;
            std::erase(meeting_.guests, e->id);
            if (std::find(meeting_.pairs.begin(), meeting_.pairs.end(), e->id) != meeting_.pairs.end()) continue;       // they are home again, or on the way there
            if (std::erase_if(meeting_.goers, [&](const Goer& g) { return g.who == e->id && g.owner == e->owner; })) emit({.kind = Event::CalledOff, .player = c.player, .at = e->pos, .who = e->id});
        }
}

void World::idle(Entity& e) {
    if (e.task == Task::Learn) {  // called away before the lesson was over: the spear goes back on the rack
        const Cost c = def(Type::Hunter).cost;
        players_[e.owner].wood += c.wood;
        players_[e.owner].stone += c.stone;
    }
    e.task = Task::Idle;
    e.target = {};
    halt(e);
    e.stuck = 0;
    e.repath = 0;
    e.work = Work::None;
    e.workTick = 0;
    e.aggressive = false;
}

bool World::beyond(const Entity& e, const Entity& t) const {
    return child(e) && (isAnimal(t.type) || (isResource(t.type) && !isPlant(t.type)) || (isBuilding(t.type) && !t.built()) || t.type == Type::Boulder);
}

void World::assign(Entity& e, const Entity& t) {
    const bool gatherer = e.type == Type::Gatherer;
    if (isHuman(t.type) && t.owner == e.owner && !child(e) && (t.downed() || (child(t) && t.sick))) {
        idle(e);
        e.task = Task::Tend;
        e.target = t.id;
        return;
    }
    // Children gather plants and look after the snares; everything else is kept away from them.
    if (beyond(e, t)) return;
    idle(e);
    e.target = t.id;
    if (t.type == Type::Seal) {                                     // not to walk up to it: to wait where it breathes
        e.task = Task::Gather;
        e.lastWork = Type::Seal;
        e.home = t.pos;
        e.target = {};
        return;
    }
    if (t.type == Type::Cave && !t.owner) { e.task = Task::Build; return; }  // to move in
    if (isLandmark(t.type) || (isBuilding(t.type) && !t.owner)) { e.task = Task::Move; e.target = {}; walkTo(e, meeting_.at); return; }
    if (t.type == Type::Boulder) {
        Entity& b = *get(t.id);
        const bool begun = std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].task == Task::Push && ents_[s].target == b.id && ents_[s].id != e.id; });
        if (!begun) {
            const std::optional<Vec2> way = pushWay(b, e);
            if (!way) { emit({.kind = Event::Denied, .player = e.owner, .at = b.pos, .value = static_cast<int>(Deny::Stuck)}); return; }
            b.fallDir = *way;
            b.progress = 0;
        }
        e.task = Task::Push;
        return;
    }
    if (isTrap(t.type) && t.owner == e.owner && t.built()) {
        e.task = Task::Gather;
        e.lastWork = Type::Snare;
        e.home = t.pos;
        e.spell = 0;
        return;
    }
    if (isBuilding(t.type) && t.owner == e.owner) {
        if ((gatherer || (player(e.owner).marching && !child(e) && (!t.built() || t.undone) && (t.type == Type::Campfire || t.type == Type::Hearth))) && (!t.built() || t.undone || t.hp < def(t.type).hp)) { e.task = Task::Build; return; }
        if (gatherer && e.cargo && (accepts(t.type, e.cargoRes) || chills(t, e))) { e.task = Task::Return; return; }
        if (isRoof(t.type) && t.built()) { e.task = Task::Rest; return; }   // in, and stay there till morning
        e.task = Task::Move;
        e.target = {};
        walkTo(e, t.pos);
        return;
    }
    if (isResource(t.type)) {
        if (gatherer || t.type == Type::Carcass || t.type == Type::Tree) {
            e.task = Task::Gather;
            e.lastWork = t.type;
            e.home = t.pos;
        } else {
            e.task = Task::Move;
            e.target = {};
            e.home = t.pos;
            walkTo(e, t.pos);
        }
        return;
    }
    if (t.owner == e.owner) {
        e.task = Task::Move;
        e.target = {};
        e.home = t.pos;
        walkTo(e, t.pos);
        return;
    }
    e.task = Task::Attack;
    e.lastWork = t.type == Type::Seal ? Type::Seal : isAnimal(t.type) ? Type::Carcass : Type::None;
    e.home = t.pos;
}

Entity* World::nearestResource(const Entity& e, Type like, Vec2 around, int radius) {
    Entity* best = nullptr;
    Fixed bestD = radius;
    for (Entity& r : ents_) {
        if (r.type == like && !ripe(like)) continue;
        const bool prey = like == Type::Carcass && r.type == Type::Deer && !child(e);
        if ((r.type != like && !prey) || (!prey && r.amount <= 0)) continue;
        Fixed d = distance(around, r.pos) + distance(e.pos, r.pos) * 0.25_fx;
        if (prey) d += 4;
        if (d >= bestD || !explored(e.owner, tileOf(r.pos)) || !reachable(e.pos, r, peopleOf(e.owner))) continue;
        if (like == Type::Carcass) {  // nobody walks up to a kill with its owner still there
            bool guarded = false;
            for (uint16_t slot : actors_)
                if (const Entity& g = ents_[slot]; (g.type == Type::Wolf || g.type == Type::Lion || g.type == Type::Bear) && distance(g.pos, r.pos) < 8) guarded = true;
            if (guarded) continue;
        }
        best = &r;
        bestD = d;
    }
    return best;
}

Entity* World::nearestDropoff(const Entity& e, Res r) {
    Entity* best = nullptr;
    Fixed bestD = 1000;
    for (uint16_t slot : actors_) {
        Entity& b = ents_[slot];
        if (b.owner != e.owner || !(accepts(b.type, r) || chills(b, e)) || !b.built() || !reachable(e.pos, b, peopleOf(e.owner))) continue;
        if (const Fixed d = gap(e.pos, b); d < bestD) { best = &b; bestD = d; }
    }
    return best;
}

Entity* World::nearestFoe(const Entity& e, Fixed radius) {
    Entity* best = nullptr;
    Fixed bestD = radius;
    for (uint16_t slot : actors_) {
        Entity& f = ents_[slot];
        if (f.type == Type::None || f.owner == e.owner || f.within || isBarrier(f.type) || liesLow(f.type)) continue;
        // The other tribe is left in peace until somebody comes for blood.
        const Entity* prey = f.owner && f.task == Task::Attack ? find(f.target) : nullptr;
        const bool war = e.aggressive || f.aggressive || f.hasLoot() || (prey && prey->owner == e.owner);
        const bool rival = f.owner != 0 && war && (isHuman(f.type) || (e.aggressive && isBuilding(f.type)));
        if (f.downed() || (!rival && f.type != Type::Wolf && f.type != Type::Lion && f.type != Type::Bear)) continue;
        if (e.aggressive && f.type == Type::Gatherer && f.task != Task::Attack && !f.hasLoot()) continue;  // they came for food, not for unarmed people
        if (isHuman(f.type) && f.owner && !e.aggressive && e.wary <= now_) continue;   // has not seen them
        Fixed d = gap(e.pos, f);
        if (f.scared(now_) && d > 5) continue;                      // let them run
        if (isBuilding(f.type) && prize(e, f) && gap(e.home, f) > 8) continue;  // not what they marched for
        if (isBuilding(f.type)) d += prize(e, f) ? 3 + gap(e.home, f) * 0.5_fx : 12_fx;  // people first, then the stores
        if (d < bestD) { best = &f; bestD = d; }
    }
    if (best && e.aggressive && !reachable(e.pos, *best, peopleOf(e.owner))) if (Entity* wall = breach(e, best->pos)) return wall;
    return best;
}

}  // namespace sim
