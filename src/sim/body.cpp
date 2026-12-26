// People: what they do each tick, and what cold, wounds, illness and care do to them.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

void World::tickHuman(Entity& e) {
    if (falls(e)) return;
    const Gait me = peopleOf(e.owner);
    if (e.within) {
        const Entity *roof = get(e.within), *ward = e.task == Task::Tend ? get(e.target) : nullptr;
        if (!roof || !isRoof(roof->type) || (e.task != Task::Rest && e.task != Task::Warm && !(ward && ward->within == e.within))) e.within = {};
    }
    if (e.cooldown > 0) --e.cooldown;
    feel(e);
    if (!isHuman(e.type) || e.task == Task::Down) return;             // whoever has just died is a grave by now
    if (struggle(e)) return;
    brace(e);
    keepGift(e);
    if (e.stuck > 160) {  // the way is barred; stop trying
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        return;
    }
    if ((now_ + e.id.v) % 100 == 0)  // shut in among trees or huts: find a gap
        if (const Entity* fire = nullptr; std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
                const Entity& b = ents_[s];
                if (b.owner != e.owner || b.type != Type::Hearth) return false;
                if (reachable(e.pos, b, me) && passable(tileOf(e.pos), me)) { fire = nullptr; return true; }
                fire = &b;
                return false;
            }) == false && fire) {
            const Tile c = tileOf(e.pos);
            Fixed near = 5;
            Vec2 gapAt = e.pos;
            for (int y = -4; y <= 4; ++y)
                for (int x = -4; x <= 4; ++x)
                    if (const Tile t{c.x + x, c.y + y}; Map::inside(t) && walkable(t) && distance(center(t), e.pos) < near && reachable(center(t), *fire, me)) {
                        near = distance(center(t), e.pos);
                        gapAt = center(t);
                    }
            e.pos = gapAt;
            halt(e);
        }
    switch (e.task) {
        case Task::Idle:
            if (e.type == Type::Hunter && !e.scared(now_) && (now_ + e.id.v) % 10 == 0)
                if (const Entity* foe = nearestFoe(e, 8); foe && (!isAnimal(foe->type) || company(e.pos, e.owner, 6) >= match(*foe))) { e.task = Task::Attack; e.target = foe->id; e.home = e.pos; }
            if (e.task == Task::Idle && !e.aggressive && !child(e) && e.wary <= now_ + 25 * kTicksPerSecond && fetch(e, 9)) break;
            if (e.aggressive && !e.cargo && e.task == Task::Idle && (now_ + e.id.v) % 40 == 0) {  // the stores are empty and nobody is left to fight: home
                const Entity *mine = nullptr, *theirs = nullptr;
                for (uint16_t slot : actors_) {
                    const Entity& b = ents_[slot];
                    if (b.owner == e.owner && b.type == Type::Hearth) mine = &b;
                    if (b.owner && b.owner != e.owner && isBuilding(b.type) && gap(e.pos, b) < 8) theirs = &b;
                }
                if (mine && theirs) {
                    e.aggressive = false;
                    e.task = Task::Move;
                    walkTo(e, mine->pos + Vec2{0, 3});
                }
            }
            if (e.cargo && (now_ + e.id.v) % 50 == 0 && nearestDropoff(e, e.cargoRes)) e.task = Task::Return;  // nobody stands about with full arms
            break;
        case Task::Flee:
        case Task::Move:
            if (e.aggressive && (now_ + e.id.v) % 8 == 0)
                if (const Entity* foe = nearestFoe(e, 7)) { e.task = Task::Attack; e.target = foe->id; break; }
            if (follow(e)) {
                const bool march = e.aggressive && e.type == Type::Hunter;
                idle(e);
                e.aggressive = march;  // having marched there, they keep at it
                break;
            }
            if (e.stuck > 24) {
                if (distance(e.pos, e.goal) < 2.5_fx) idle(e);
                else { const int s = e.stuck; walkTo(e, e.goal); e.stuck = s + 20; e.best = 1000; }
            }
            break;
        case Task::Gather: gather(e); break;
        case Task::Return: bringHome(e); break;
        case Task::Build: construct(e); break;
        case Task::Attack: fight(e); break;
        case Task::Warm:
        case Task::Rest: recover(e); break;
        case Task::Tend: tend(e); break;
        case Task::Learn: learn(e); break;
        case Task::Push: heave(e); break;
        case Task::Kindle: kindle(e); break;
        case Task::Supper: {
            const Entity* fire = get(e.target);
            if (!supper(e.owner) || e.wary > now_ || !fire) {
                const Type habit = e.lastWork;
                idle(e);
                e.lastWork = habit;
                if (!longNight() || !night()) { if (habit != Type::None) e.task = Task::Gather; }
                break;
            }
            settleBy(e, *fire, seatBy(*fire, e), 1);
            break;
        }
        case Task::Hold: hold(e); break;
        case Task::Paint: paint(e); break;
        case Task::Beads: stringBeads(e); break;
        case Task::Visit: visit(e); break;
        case Task::Meet: attend(e); break;
        case Task::Bury: bury(e); break;
        case Task::Mourn: standBy(e); break;
        case Task::Menace: case Task::Down: break;
    }
}

// Everybody has a place in the half circle before the tent, the children in front.
Vec2 World::seatBy(const Entity& fire, const Entity& e) const {
    const Fixed angle = 0.785_fx + Fixed::ratio(static_cast<int>(e.seed % 23) - 11, 6);
    return fire.pos + Vec2{sin(angle), cos(angle)} * (child(e) ? 2.3_fx : 2.8_fx + Fixed::ratio(static_cast<int>(e.seed / 23 % 3), 3));
}

// To a place by the fire. Where the way there is barred, near enough will do. True once they are there.
bool World::settleBy(Entity& e, const Entity& fire, Vec2 place, Fixed close) {
    const bool free = walkable(tileOf(place)) && reachable(e.pos, place, peopleOf(e.owner));
    if (e.path.empty() && (distance(e.pos, place) < close || (gap(e.pos, fire) < 2.2_fx && (e.stuck > 20 || !free)))) { turnTo(e, fire.pos); return true; }
    if (!free) { if (approach(e, fire, 0.8_fx)) halt(e); return false; }
    if (e.path.empty() || distance(e.goal, place) > 0.5_fx) walkTo(e, place);
    if (follow(e)) halt(e);
    else if (e.stuck > 30 && gap(e.pos, fire) < 2.2_fx) { halt(e); e.stuck = 25; }
    return false;
}

// Where they lie round the hearth, their faces to the fire: ten close to it, fourteen behind them, and nobody at the back of the stone, where it does not
// warm. The nearest place that nobody has, and that one is theirs till they get up.
Vec2 World::bedBy(const Entity& fire, const Entity& e) const {
    constexpr int near = 10, all = 24;
    const auto place = [&](int k) {
        const Fixed turn = 2.45_fx * (k < near ? Fixed::ratio(2 * k, near - 1) - 1 : Fixed::ratio(2 * (k - near), all - near - 1) - 1);     // 0: right in front of it
        return fire.pos + (Vec2{cos(turn), cos(turn)} + Vec2{sin(turn), -sin(turn)}) * (k < near ? 1.9_fx : 2.75_fx);
    };
    const auto taken = [&](Vec2 at) {
        return std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
            const Entity& o = ents_[s];
            return isHuman(o.type) && o.id != e.id && !o.within && ((o.task == Task::Rest && o.goal == at) || (o.path.empty() && distance(o.pos, at) < 0.6_fx));
        });
    };
    Vec2 best = fire.pos;
    Fixed bestD = 1000;
    for (int k = 0; k < all && (k != near || best == fire.pos); ++k) {
        const Vec2 at = place(k);
        if (at == e.goal && ((e.path.empty() && distance(e.pos, at) < 1) || !taken(at))) return at;
        if (const Fixed d = distance(e.pos, at); d < bestD && !taken(at) && walkable(tileOf(at)) && reachable(e.pos, at, peopleOf(e.owner))) best = at, bestD = d;
    }
    return best;
}

bool World::firelit(Vec2 p) const {
    for (uint16_t slot : actors_)
        if (const Entity& e = ents_[slot]; (e.type == Type::Hearth || e.type == Type::Campfire) && e.lit() &&
                distance(e.pos, p) < (e.type == Type::Hearth ? 9 : 6)) return true;
    return false;
}

Entity* World::nearestShelter(const Entity& e, bool fireOnly) {
    Entity* best = nullptr;
    Fixed bestD = 60;
    for (uint16_t slot : actors_) {
        Entity& b = ents_[slot];
        const bool fire = (b.type == Type::Hearth || b.type == Type::Campfire) && b.lit();
        const bool hut = isRoof(b.type) && b.built() && !fireOnly && (warmRoof(b) || (e.task == Task::Rest && e.warmth > 500));
        if (b.owner != e.owner || (!fire && !hut) || (hut && !room(b, e))) continue;
        const bool bare = fire && !fireOnly && (e.task == Task::Rest || (e.task == Task::Warm && b.type == Type::Campfire));
        if (const Fixed d = gap(e.pos, b) + (bare ? 15 : 0); d < bestD && reachable(e.pos, b, peopleOf(e.owner))) { best = &b; bestD = d; }   // better a bed than the bare ground
    }
    return best;
}

bool World::warmRoof(const Entity& hut, bool lamp) const {
    if (lamp && lampLit(hut)) return true;
    const int far = hut.type == Type::Cave ? 6 : hut.type == Type::EarthHouse ? 20 : 13;  // embers can be carried into a hut; a cave wants its own fire at the mouth
    for (uint16_t slot : actors_)
        if (const Entity& f = ents_[slot]; (f.type == Type::Hearth || f.type == Type::Campfire) && f.owner == hut.owner && f.lit() && !f.burnt && distance(f.pos, hut.pos) < far) return true;    // burning low on fat it has no embers to spare
    return false;
}

int World::inside(const Entity& roof) const {
    return static_cast<int>(std::count_if(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].within == roof.id; }));
}

bool World::room(const Entity& roof, const Entity& e) const { return e.within == roof.id || inside(roof) < def(roof.type).pop; }

bool World::longNight() const {
    const int d = day() % 6 - (dayTick() < kDayTicks / 2 ? 1 : 0);  // the day it began on
    return d == 3 || d == 4 || d == 5 || d == -1;
}

bool World::supper(int p) const { return (longNight() || player(p).called == day()) && dayTick() >= kDayTicks * 71 / 100 && dayTick() <= kFireside; }

bool World::bedtime(const Entity& e) const {
    return longNight() && night() && !player(e.owner).marching && !e.aggressive && e.wary <= now_ && e.upTill <= now_;
}

bool World::asleep(int p) const {
    bool any = false;
    if (!night()) return false;
    for (const Entity& e : ents_) {
        if (e.type == Type::None || e.owner != p || !isHuman(e.type)) continue;
        if (!(e.task == Task::Rest && e.path.empty()) && !(e.task == Task::Tend && e.within)) return false;
        if (e.warmth < 400 || (e.sick && child(e))) return false;   // no sound sleep
        any = true;
    }
    return any;
}

// Shouts and blows wake whoever sleeps near enough and can stand.
void World::rouse(uint8_t owner, Vec2 at) {
    for (uint16_t slot : actors_) {
        Entity& e = ents_[slot];
        if (e.owner != owner || !isHuman(e.type) || e.downed() || distance(e.pos, at) > 14) continue;
        e.wary = now_ + 30 * kTicksPerSecond;
        if (e.task != Task::Rest || child(e) || e.sick || e.hp * 2 < def(e.type).hp) continue;
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        if (e.type == Type::Gatherer && habit != Type::None && !(longNight() && night())) e.task = Task::Gather;
    }
}

void World::sicken(Entity& e) {
    if (e.sick || e.downed()) return;
    e.sick = kSickTicks;
    e.pushed = false;
    Entity* own = child(e) ? ownPeople(e) : nullptr;                // mother or father come by themselves; if they are far, somebody has to be sent
    if (own) {
        const Type habit = own->lastWork;
        assign(*own, e);
        own->lastWork = habit;
    }
    emit({.kind = Event::Sick, .player = e.owner, .at = e.pos, .who = own ? own->id : Id{}, .target = e.id});
}

// Furs halve it, coats halve it again. A roof without a fire under it helps a little, thick earth and rock somewhat more. On the march they wear
// everything that lies on their beds at home, and walk themselves warm under their loads. In gentle winters it all goes half as fast.
int World::cooling(const Entity& e, bool roof, bool cave) const {
    const Player& pl = player(e.owner);
    const int cold = temperature(e.pos), worn = pl.has(Tech::FurCoats) ? 1 : pl.has(Tech::Furs) ? 2 : 4;
    const int chill = std::max(0, 12 - cold) + std::max(0, -18 - cold) * 3 + (map_.water(tileOf(e.pos)) ? 9 : 0) + (roof || cave ? 0 : (storm(e.pos) * 36).floor());
    return chill ? chill * worn * 5 / (gentle_ ? 2 : 1) / (cave ? 60 : roof ? 42 : pl.marching ? child(e) ? 64 : 80 : child(e) ? 26 : 33) + 1 : 0;
}

int World::warmthFor(const Entity& e, Fixed way) const { return 160 + cooling(e, false, false) * (2 + (way * 3 / def(e.type).speed).floor()); }

bool World::byFire(Vec2 at, int owner) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
        const Entity& f = ents_[s];
        return (f.type == Type::Hearth || f.type == Type::Campfire) && (f.owner == owner || !f.owner) && f.lit() && distance(f.pos, at) < (f.burnt ? 3 : 5);
    });
}

void World::feel(Entity& e) {
    if (e.grownAt && now_ == e.grownAt) emit({.kind = Event::Grown, .player = e.owner, .at = e.pos, .target = e.id});
    if ((now_ + e.id.v) % 10 == 0 && growOld(e)) return;
    if (e.task == Task::Down) { lieDown(e); return; }
    if (child(e) && e.seed % 3 == 0 && now_ + kFeverAt == e.grownAt) {
        e.hp = std::min(e.hp, def(e.type).hp / 2);
        sicken(e);
    }
    if ((now_ + e.id.v) % 10) return;

    const Player& pl = player(e.owner);
    const Def& d = def(e.type);
    bool fire = false, low = true, roof = false, cosy = false, cave = false;
    for (uint16_t slot : actors_) {
        const Entity& b = ents_[slot];
        if (b.owner != e.owner && (b.owner || b.type != Type::Campfire)) continue;      // the fire of the meeting is everybody's
        if (b.type == Type::Hearth || b.type == Type::Campfire) { if (b.lit() && distance(b.pos, e.pos) < (b.burnt ? 3 : 5)) fire = true, low &= b.burnt; }
        else if (b.type == Type::Cave) { if (gap(e.pos, b) < 1.4_fx) { roof = cave = true; cosy |= warmRoof(b); } }
        else if (isRoof(b.type)) { if (b.built() && gap(e.pos, b) < 1.2_fx) { roof = true; cave |= b.type != Type::Hut; cosy |= warmRoof(b); } }
    }
    const bool wet = map_.water(tileOf(e.pos));
    weary(e, fire, roof || cave);
    if (fire) players_[e.owner].embers = kEmberTicks;
    const int cold = temperature(e.pos);
    if (fire) e.warmth += low ? 12 : 40;
    else if (cosy && !wet) e.warmth += cave || e.within ? 20 : 8;
    else if (const int lost = cooling(e, roof, cave)) e.warmth -= lost;
    else e.warmth += 6;
    e.warmth = std::clamp(e.warmth, 0, kWarm);

    const uint32_t beat = now_ / 10 + (e.id.v & 0xFFFF);
    if (e.warmth == 0 && beat % (cold < -5 ? 1 : 3) == 0) {  // deep cold: a strong adult lasts twenty seconds
        if (e.hp == d.hp || beat % 20 == 0) emit({.kind = Event::Freezing, .player = e.owner, .at = e.pos, .target = e.id});
        if (rng_.range(0, 30) == 0) sicken(e);
        hurt(e, 1, Cause::Cold);
        if (e.downed()) return;
    }
    if (pl.hungry >= 2 && pl.owed * 2 > mealFor(e.owner) && beat % (16 + e.seed % 4 * 8) == 0) {  // from the second evening without food; some last longer than others
        hurt(e, 1, Cause::Hunger);
        if (e.downed()) return;
    }
    const bool resting = e.task == Task::Rest && (fire || (child(e) ? cosy : roof)) && e.path.empty();
    // In a warm house people mend twice as fast as beside a fire under the open sky. A roof without a fire keeps the wind off, and that is all.
    const int rest = !resting ? 0 : e.within && cosy ? 3 : fire ? 2 : 1;
    if (e.sick && child(e)) {
        // A child gets through a fever by the fire with a grown-up at its side, and hardly ever alone. Anybody will do.
        const Entity* carer = nullptr;
        for (uint16_t slot : actors_) {
            Entity& h = ents_[slot];
            if (h.owner != e.owner || !isHuman(h.type) || h.downed() || h.sick || child(h)) continue;
            if (h.task == Task::Tend && h.target == e.id) carer = &h;
        }
        const bool held = carer && resting;
        e.sick = std::max(0, e.sick - (held ? 25 : 10));
        if (!e.sick) {
            remember(e.owner, e.life, {.kind = Moment::Fever, .who = carer ? carer->life : -1});
            if (carer) remember(e.owner, carer->life, {.kind = Moment::Sat, .who = e.life});
        }
        if (!held && beat % (resting ? 6 : 3) == 0) {
            hurt(e, 1, Cause::Illness);
            if (e.downed()) return;
        }
    } else if (e.sick) {
        constexpr int sooner[] = {10, 14, 25, 45};
        e.sick = std::max(0, e.sick - sooner[rest]);
        if (!resting && beat % 12 == 0) {
            hurt(e, 1, Cause::Illness);
            if (e.downed()) return;
        }
    } else if (e.hp < d.hp && !pl.owed && e.warmth > 300 && beat % (rest == 3 ? 1 : rest == 2 ? 2 : rest ? 6 : 24) == 0) {
        ++e.hp;
        if (e.hp * 10 >= d.hp * 9) e.falls = 0;
    }

    // People look after themselves unless told to carry on.
    const bool working = e.task == Task::Idle || e.task == Task::Gather || e.task == Task::Return || e.task == Task::Build || e.task == Task::Bury || e.task == Task::Mourn ||
                         (e.task == Task::Attack && !e.aggressive && !e.pushed);
    if (!working) return;
    if (supper(e.owner) && (e.task == Task::Idle || e.task == Task::Gather) && !pl.marching && !e.aggressive && e.wary <= now_ && e.upTill <= now_)
        for (uint16_t slot : actors_)
            if (const Entity& b = ents_[slot]; b.owner == e.owner && b.type == Type::Hearth && b.built() && distance(b.pos, e.pos) < 40 && reachable(e.pos, b, peopleOf(e.owner))) {
                const Type habit = e.lastWork;
                idle(e);
                e.lastWork = habit;
                e.task = Task::Supper;
                e.target = b.id;
                return;
            }
    if (bedtime(e) && (e.task == Task::Idle || e.task == Task::Gather) && nearestShelter(e, false)) {
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Rest;
        return;
    }
    const bool weak = (e.sick || e.hp * 5 < d.hp * 2) && !e.hasLoot();  // a thief rests at home, not on the way
    if (weak && !e.pushed && nearestShelter(e, false)) {
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Rest;
    } else if (const Entity* refuge = e.warmth < 700 && (now_ + e.id.v) % 10 == 0 ? nearestShelter(e, false) : nullptr; refuge && e.warmth < warmthFor(e, gap(e.pos, *refuge))) {      // while there is enough left for the way
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Warm;
    }
}

void World::recover(Entity& e) {
    const bool warming = e.task == Task::Warm;
    const bool well = warming ? e.warmth > 850 : (!e.sick && e.hp * 10 >= def(e.type).hp * 9 && !night() && !e.target);
    if (well) {
        const Type habit = e.lastWork;
        idle(e);
        e.pushed = false;
        if (habit != Type::None) e.task = e.cargo ? Task::Return : Task::Gather;
        return;
    }
    if (dayTick() == kDayTicks / 5 + 1) e.target = {};              // up with the sun
    const auto fit = [&](const Entity* b) { return b && b->owner == e.owner && b->built() && (isRoof(b->type) ? warmRoof(*b) || e.warmth > 500 || e.target == b->id : b->lit()) && room(*b, e); };
    if (e.within) {
        if (fit(get(e.within))) return;
        e.within = {};
    }
    const Entity* s = e.target && fit(get(e.target)) ? get(e.target) : nearestShelter(e, false);
    if (!s) { if (warming) idle(e); return; }  // no fire, no roof: rest where you are
    if (s->type == Type::Hearth && !warming) { settleBy(e, *s, bedBy(*s, e), 0.35_fx); return; }     // under the open sky, where everybody sees them
    const bool bed = isRoof(s->type) && room(*s, e);
    const Fixed close = bed ? 0.5_fx : 1.3_fx;
    if (gap(e.pos, *s) <= close + (bed ? 0.1_fx : 0.6_fx) && e.path.empty()) {
        turnTo(e, s->pos);
        if (bed) e.within = s->id;
        return;
    }
    if (approach(e, *s, close)) e.path.clear();
}

void World::lieDown(Entity& e) {
    if (const Entity* b = get(e.bearer); !b || b->task != Task::Tend || b->target != e.id) e.bearer = {};
    const bool frozen = e.harm == Cause::Cold;                       // no hands help against that, only a fire does
    if (frozen && !e.bearer && byFire(e.pos, e.owner)) ++e.tended, ++e.downedAt;
    if (now_ >= e.diesAt()) { die(e); return; }
    if (e.tended >= kTendTicks) {
        e.downedAt = 0;
        e.tended = 0;
        e.hp = std::max(4, def(e.type).hp / 5);
        e.sick = 0;
        emit({.kind = Event::Saved, .player = e.owner, .at = e.pos, .target = e.id, .cause = e.harm});
        idle(e);
        sicken(e);  // the wound will fester; only rest helps now
        e.warmth = std::max(e.warmth, 700);  // wrapped in somebody else's hides: enough to reach a fire, if there is one
        e.task = Task::Rest;
        return;
    }
    if ((now_ + e.id.v) % 10 || (frozen && !nearestShelter(e, true))) return;
    // Whoever is closest drops what they are doing and runs. Their own people come from twice as far.
    Entity* helper = nullptr;
    Fixed best = 14;
    for (uint16_t slot : actors_) {
        Entity& h = ents_[slot];
        if (h.owner != e.owner || !isHuman(h.type) || h.id == e.id || h.downed()) continue;
        if (h.task == Task::Tend && h.target == e.id) return;
        if (h.task == Task::Attack || h.task == Task::Tend || h.task == Task::Move || child(h)) continue;
        if (const Fixed d = distance(h.pos, e.pos) / (akin(h, e) ? 2 : 1); d < best) { best = d; helper = &h; }
    }
    if (!helper) return;
    const Type habit = helper->lastWork;
    assign(*helper, e);
    helper->lastWork = habit;
}

void World::tend(Entity& e) {
    Entity* t = get(e.target);
    const bool fever = t && !t->downed() && child(*t) && t->sick;
    if (!t || (!t->downed() && !fever)) {
        const Type habit = e.lastWork;
        idle(e);
        if (habit != Type::None && e.type == Type::Gatherer) e.task = Task::Gather;
        return;
    }
    if (!fever && t->harm == Cause::Cold && (t->bearer || !byFire(t->pos, t->owner)) && !carryIn(e, *t)) return;
    if (!approach(e, *t, 0.45_fx)) return;
    e.within = t->within;
    e.work = Work::Swing;
    e.workTick = (e.workTick + 1) % 30;
    if (!fever && t->harm != Cause::Cold) ++t->tended;
}

// Whom the cold has felled is carried to the nearest fire: the warmth does there what hands cannot. True once they lie beside it.
bool World::carryIn(Entity& e, Entity& fallen) {
    const Entity* fire = nearestShelter(fallen, true);
    if (!fire || (fallen.bearer && fallen.bearer != e.id)) {        // none burns, or somebody else was quicker
        if (fallen.bearer == e.id) fallen.bearer = {};
        const Type habit = e.lastWork;
        idle(e);
        if (habit != Type::None && e.type == Type::Gatherer) e.task = Task::Gather;
        return false;
    }
    if (!fallen.bearer) {
        if (!approach(e, fallen, 0.45_fx)) return false;
        fallen.bearer = e.id;
        halt(e);
    }
    const bool there = approach(e, *fire, 0.7_fx);
    fallen.pos = e.pos;
    fallen.facing = e.facing;
    if (there) fallen.bearer = {};
    return there;
}

void World::die(Entity& e) {
    const uint16_t name = e.name;
    const uint8_t owner = e.owner;
    const Vec2 at = e.pos;
    const uint32_t seed = e.seed;
    const Type was = e.type;
    const bool young = child(e);
    const Vec2 facing = e.facing;
    Player& pl = players_[owner];
    const int life = e.life;
    pl.fallen.push_back(life);
    miss(e);
    if (pl.marching && !child(e)) {                                 // and what they carried stays with them
        const int all = std::max(2, pl.bearers + 1);
        for (int* have : {&pl.food, &pl.berries, &pl.roots, &pl.nuts, &pl.dried, &pl.parts.fat, &pl.raw, &pl.wood, &pl.stone}) *have -= *have / all;
    }
    pl.grief = std::min(pl.grief + (e.harm == Cause::Age ? kGriefTicks / 3 : kGriefTicks), kGriefTicks * 3);      // a full life is easier to let go
    emit({.kind = Event::Death, .player = owner, .at = at, .target = e.id, .type = e.type, .value = name, .cause = e.harm});
    remove(e);
    const Id cairn = spawn(Type::Grave, owner, at);  // takes over the slot just freed, so nothing moves
    Entity& g = *get(cairn);
    g.name = name;
    g.life = life;
    g.seed = seed;
    g.was = was;
    g.facing = facing;
    g.grownAt = young ? ~0u : 0;                                    // and will always be one
    entomb(g);
}

Entity* World::apprenticeFor(const Entity& lodge) {
    Entity* best = nullptr;
    Fixed bestD = 1000;
    for (uint16_t slot : actors_) {
        Entity& e = ents_[slot];
        if (e.owner != lodge.owner || e.type != Type::Gatherer || child(e) || e.sick || e.downed() || e.task == Task::Learn) continue;
        const Fixed d = distance(e.pos, lodge.pos) + (e.task == Task::Idle ? 0 : 40);
        if (d < bestD && reachable(e.pos, lodge, peopleOf(e.owner))) { best = &e; bestD = d; }
    }
    return best;
}

void World::learn(Entity& e) {
    const Entity* lodge = get(e.target);
    if (!lodge) { idle(e); return; }
    if (!approach(e, *lodge, kBuildReach)) return;
    e.work = Work::Swing;
    if (++e.workTick < def(Type::Hunter).makeTicks) return;
    e.type = Type::Hunter;
    e.darts = 3;
    e.hp += def(Type::Hunter).hp - def(Type::Gatherer).hp;
    e.cargo = 0;
    e.lastWork = Type::None;
    e.task = Task::Idle;
    idle(e);
    emit({.kind = Event::Trained, .player = e.owner, .at = e.pos, .who = e.id, .type = Type::Hunter});
}

}  // namespace sim
