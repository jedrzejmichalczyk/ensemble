#include <algorithm>
#include <array>
#include <cstdlib>
#include "sim/world.h"

namespace sim {

void Bot::think(World& w) {
    if (w.now() % 20 != 7 || !w.player(me_).alive) return;
    const Player& pl = w.player(me_);
    const Entity* hearth = nullptr;
    const Entity* lodge = nullptr;
    std::vector<const Entity*> gatherers, idle, hunters, stores;
    std::array<int, static_cast<size_t>(Type::Count)> have{};
    std::array<int, 3> busy{};
    int kids = 0, old = 0, aged = 0, sites = 0, training = 0, builders = 0;
    for (const Entity& e : w.entities()) {
        if (e.type == Type::None || e.owner != me_) continue;
        ++have[static_cast<size_t>(e.type)];
        for (const Job& j : e.queue) training += j.unit != Type::None;
        if (e.type == Type::Hearth && e.built()) hearth = &e;
        if (e.type == Type::Lodge && e.built()) lodge = &e;
        if (isBuilding(e.type) && !e.built()) ++sites;
        aged += isHuman(e.type) && e.old;
        if (e.type == Type::Hunter) hunters.push_back(&e);
        if (e.type == Type::Gatherer) {
            if (w.child(e)) { if (e.task == Task::Idle) idle.push_back(&e); ++kids; continue; }
            gatherers.push_back(&e);
            old += e.old;
            if (e.task == Task::Idle) idle.push_back(&e);
            else if (e.task == Task::Build) ++builders;
            else if (e.task == Task::Attack) ++busy[0];
            else if (e.lastWork != Type::None) ++busy[static_cast<size_t>(def(e.lastWork).res)];
        }
    }
    if (!hearth) { if (pl.marching) settle(w); return; }
    // Whoever wants to go further makes ready first: coats and lamps before the trees end, people enough to spare, and most of them young. Beyond the trees nobody grows younger by waiting. Early in the year, or winter is there before the roofs are.
    const bool ready = roaming_ == 2 || (pl.has(Tech::Furs) && (w.north() < 1 || (pl.has(Tech::Lamps) && pl.has(Tech::FurCoats) && (w.north() >= kOpen || aged * 3 <= pl.pop))) && pl.pop >= (w.north() < 1 || w.north() >= kOpen ? 9 : 14) && (pl.wood >= kFirstFire + 10 || (w.north() >= kOpen && pl.parts.bone >= 12 && pl.parts.fat >= 150)) && pl.eats() >= w.mealFor(me_) * 2);
    const bool late = w.day() % 6 == 2 && gatherers.size() < 7;      // they would arrive in autumn: with hands enough for a hearth, roofs and the winter's wood, or not this year
    const bool courting = w.day() % 6 == 0 && w.player(3 - me_).alive && w.player(3 - me_).met && !w.unmarried(me_).empty();       // first to the meeting
    if (roaming_ && ready && !courting && !late && due(w, 100) && w.canGo(me_) == Deny::None && w.day() % 6 < (w.north() && roaming_ == 1 ? 2 : 3) && w.dayTick() < kDayTicks / 2) {
        w.apply({.kind = Command::North, .player = me_, .units = {hearth->id}, .type = pl.eats() < w.mealFor(me_) * 3 ? Type::BerryBush : Type::Tree});
        return;
    }
    const bool abed = (w.supper(me_) || (w.longNight() && w.night())) && pl.wood >= 40;     // orders would only keep people up
    auto send = [&](Command c) { c.player = me_; w.apply(c); };
    auto countOf = [&](Type t) { return have[static_cast<size_t>(t)]; };

    // --- what to produce
    const int wantGatherers = pl.has(Tech::ToolAge) ? 20 : 15;
    // Once there are hands enough, everything is put aside for the Tool Age.
    const bool saving = !roaming_ && gatherers.size() >= 9 && !pl.has(Tech::ToolAge) && pl.has(Tech::Furs);
    if (!saving && static_cast<int>(gatherers.size()) - old + kids + training < wantGatherers && hearth->queue.empty() && pl.eats() >= def(Type::Gatherer).cost.food + pl.pop * (w.winter() ? 25 : 14))
        if (w.canQueue(me_, *hearth, Type::Gatherer, Tech::Count) == Deny::None)
            send({.kind = Command::Train, .units = {hearth->id}, .type = Type::Gatherer});
    // Without a fire nobody lives through a winter night. So from the second summer day on people cut wood for it, and what they put by is not for
    // building or learning: a quarter of the winter's wood in summer, two thirds from autumn on.
    const int date = w.day() % 6, winterWood = date >= 2 ? w.burns(me_) * w.winterDays() : 0, putBy = date == 2 ? winterWood / 4 : winterWood * 2 / 3;
    auto research = [&](const Entity& at, Tech t) {
        if (at.queue.empty() && w.canQueue(me_, at, Type::None, t) == Deny::None && (!def(t).cost.wood || pl.wood >= def(t).cost.wood + putBy)) {
            send({.kind = Command::Research, .units = {at.id}, .tech = t});
            return true;
        }
        return false;
    };
    std::vector<Id> owned;
    for (const Entity& e : w.entities())
        if (e.owner == me_ && isBuilding(e.type) && e.built()) owned.push_back(e.id);
    // An axe pays for itself within a day, so it comes before the winter's wood is cut, not after.
    if (gatherers.size() >= 5 && !saving && w.north() < kOpen)
        for (Id id : owned) if (const Entity* b = w.find(id); b && b->queue.empty() && pl.canPay(def(Tech::HaftedAxe).cost) && w.canQueue(me_, *b, Type::None, Tech::HaftedAxe) == Deny::None) { send({.kind = Command::Research, .units = {id}, .tech = Tech::HaftedAxe}); break; }
    if (gatherers.size() >= (roaming_ ? 5u : 7u) && !saving)
        for (Id id : owned)
            for (Tech t : {Tech::Furs, roaming_ ? Tech::Lamps : Tech::Furs, roaming_ ? Tech::FurCoats : Tech::Furs, Tech::HaftedAxe, Tech::Baskets, w.north() ? Tech::Lamps : Tech::Grindstone, Tech::Grindstone, Tech::BoneHooks, Tech::Boiling, Tech::Atlatl, Tech::FurCoats, Tech::Harpoons, Tech::Lamps, Tech::Shields, Tech::Boots, Tech::BonePicks, Tech::Figures, Tech::Flute})
                if (const Entity* b = w.find(id); b && (lodge || t == Tech::Furs) && research(*b, t)) break;      // clothes first, then hunters, then the finer things
    // What the learners eat is not to be missing in the evening, or for the rest of the winter.
    if (gatherers.size() >= 9 && pl.eats() >= def(Tech::ToolAge).cost.food + w.mealFor(me_) * (w.winter() ? w.winterDays() : 1)) research(*hearth, Tech::ToolAge);
    const size_t wantHunters = pl.has(Tech::ToolAge) || (w.north() >= kOpen && gatherers.size() >= 7) ? 8 : gatherers.size() >= 8 ? 4 : w.day() >= 6 && gatherers.size() >= 5 ? 3 : 1;
    // Not more than two of five go hunting where things grow: somebody has to fetch the wood.
    const bool enoughSpears = w.north() < kOpen && hunters.size() * 5 >= (hunters.size() + gatherers.size()) * 2;
    if (lodge && hunters.size() < wantHunters && !enoughSpears && due(w, 400))
        if (w.canQueue(me_, *lodge, Type::Hunter, Tech::Count) == Deny::None)
            send({.kind = Command::Train, .units = {lodge->id}, .type = Type::Hunter});

    // --- where to build
    const Vec2 home = hearth->pos;
    // Where beasts are about people stand in a ring instead of working, so they rather walk a little farther.
    std::vector<Vec2> beasts;
    for (const Entity& e : w.entities())
        if ((e.type == Type::Wolf || e.type == Type::Bear || e.type == Type::Lion) && w.visible(me_, tileOf(e.pos))) beasts.push_back(e.pos);
    const auto haunted = [&](Vec2 at) { return std::any_of(beasts.begin(), beasts.end(), [&](Vec2 b) { return distance(b, at) < 9; }); };
    auto nearest = [&](Type t, Vec2 from, Fixed radius) {
        const Entity* best = nullptr;
        Fixed least = radius + 12;
        for (const Entity& e : w.entities()) {
            if (e.type != t || (isPlant(t) && (!w.ripe(t) || e.amount < 5)) || !w.explored(me_, tileOf(e.pos))) continue;
            const Fixed d = distance(e.pos, from);
            if (d >= radius || d >= least) continue;
            if (const Fixed way = d + (isPlant(t) && haunted(e.pos) ? 12 : 0); way < least && w.reachable(home, e, peopleOf(me_))) { least = way; best = &e; }
        }
        return best;
    };
    auto plants = [&](Fixed radius) -> const Entity* {
        const Entity* best = nullptr;
        for (const Type t : {Type::Hazel, Type::BerryBush, Type::Reeds})
            if (const Entity* e = nearest(t, home, radius); e && (!best || distance(e->pos, home) + 6 < distance(best->pos, home))) best = e;
        return best;
    };
    auto build = [&](Type t, Vec2 around, int minGap, size_t hands = 2) {
        const Cost price = w.costOf(me_, t);
        const bool now = t == Type::Campfire || (def(t).pop && pl.pop > pl.popCap) || (t == Type::Lodge && w.north() >= kOpen);     // who has no bed freezes beside the finest pile of wood
        if (gatherers.empty() || !pl.canPay(price) || pl.wood < price.wood + 15 + (now ? 0 : putBy)) return false;  // the fire comes first
        for (int r = 0; r < 14; ++r)
            for (int y = -r; y <= r; ++y)
                for (int x = -r; x <= r; ++x) {
                    if (std::max(std::abs(x), std::abs(y)) != r) continue;
                    const Vec2 at = around + Vec2{x, y};
                    if (t == Type::Campfire && distance(at, around - Vec2{3, 3}) > 5.4_fx) continue;      // further from the cave it warms nobody
                    if (distance(at, home) < minGap || !w.canPlace(me_, t, World::cornerFor(t, at)) || !w.reachable(home + Vec2{0, 2}, at, peopleOf(me_))) continue;
                    // Leave a walkable lane around every building.
                    bool open = true;
                    const Tile c = World::cornerFor(t, at);
                    const int n = def(t).footprint;
                    if (t != Type::Campfire)
                        for (int j = -1; j <= n && open; ++j)
                            for (int i = -1; i <= n && open; ++i) open = w.walkable({c.x + i, c.y + j});
                    if (!open) continue;
                    std::vector<const Entity*> crew = gatherers;
                    std::sort(crew.begin(), crew.end(), [&](const Entity* a, const Entity* b) {
                        const Fixed da = distance(a->pos, at), db = distance(b->pos, at);
                        return da != db ? da < db : a->id.v < b->id.v;
                    });
                    Command c2{.kind = Command::Build, .at = at, .type = t};
                    for (size_t i = 0; i < std::min(hands, crew.size()); ++i) c2.units.push_back(crew[i]->id);
                    send(c2);
                    return true;
                }
        return false;
    };
    // Whoever was called away from a building site does not come back by themselves.
    if (sites && !builders && !abed && due(w, 100))
        for (const Entity& s : w.entities()) {
            if (s.owner != me_ || !isBuilding(s.type) || s.built()) continue;
            const Entity* who = nullptr;
            for (const Entity* g : gatherers)
                if (!g->sick && g->task != Task::Tend && g->task != Task::Warm && (!who || distance(g->pos, s.pos) < distance(who->pos, s.pos))) who = g;
            if (who) send({.kind = Command::Target, .units = {who->id}, .target = s.id});
            break;
        }
    if (abed) idle.clear();
    bool placed = false;  // a new building may move everything in memory: `hearth`, `idle` and the rest are void after it
    if (sites == 0 && !abed) {
        const bool tight = pl.pop + training + 3 > pl.popCap && pl.popCap < kMaxPop;
        const Entity* berries = plants(16);
        const Entity* trees = nearest(Type::Tree, home, 24);
        auto covered = [&](Vec2 at, Res r) {
            for (const Entity& e : w.entities())
                if (e.owner == me_ && w.accepts(e.type, r) && distance(e.pos, at) < 6) return true;
            return false;
        };
        // An own cave without a fire at its mouth is only a hole in the rock.
        const Entity* dark = nullptr;
        for (const Entity& e : w.entities())
            if (e.type == Type::Cave && e.owner == me_ && !w.warmRoof(e)) dark = &e;
        if (dark && std::any_of(w.entities().begin(), w.entities().end(), [&](const Entity& f) { return f.type == Type::Campfire && f.owner == me_ && distance(f.pos, dark->pos) < 6; })) dark = nullptr;  // it only wants wood
        const bool bones = (w.needs(Type::BoneHouse) == Tech::Count || pl.has(w.needs(Type::BoneHouse))) && pl.canPay(w.costOf(me_, Type::BoneHouse));
        const bool sew = gatherers.size() >= 5 && !countOf(Type::HideFrame) && w.day() >= 2;
        // Where nothing grows a tribe lives on its hunters, and hunters grow old.
        if (w.north() >= kOpen && !countOf(Type::Lodge) && pl.canPay(w.costOf(me_, Type::Lodge))) placed = build(Type::Lodge, home, 6);
        else if (tight && bones) placed = build(Type::BoneHouse, home, 6);
        else if (sew && !tight) placed = build(Type::HideFrame, home, 5);
        else if (tight && pl.has(Tech::BonePicks) && pl.canPay(w.costOf(me_, Type::EarthHouse))) placed = build(Type::EarthHouse, home, 5);
        else if (tight && pl.canPay(w.costOf(me_, Type::Hut))) placed = build(Type::Hut, home, 5);
        else if (dark && pl.wood > 80 && w.night()) placed = build(Type::Campfire, dark->pos + Vec2{3, 3}, 0);
        else if (trees && !covered(trees->pos, Res::Wood)) placed = build(Type::Stockpile, trees->pos, 0);
        else if (pl.raw > 70 * countOf(Type::DryingRack) && countOf(Type::DryingRack) < 4 && !w.winter()) placed = build(Type::DryingRack, home, 5);
        else if (pl.raw > 40 + w.cold(me_) && countOf(Type::StoragePit) * 10 < static_cast<int>(gatherers.size()) && !w.winter()) placed = build(Type::StoragePit, home, 4);
        else if (pl.raw > 30 && pl.has(Tech::ToolAge) && !countOf(Type::RoastPit)) placed = build(Type::RoastPit, home, 4);
        else if (berries && countOf(Type::DryingRack) < 6 && !covered(berries->pos, Res::Food)) placed = build(Type::DryingRack, berries->pos, 0);
        else if (gatherers.size() >= 5 && !countOf(Type::DryingRack)) placed = build(Type::DryingRack, home, 5);
        else if (gatherers.size() >= 5 && countOf(Type::Snare) < 5) {
            constexpr Vec2 ring[] = {{11, 0}, {8, 8}, {0, 11}, {-8, 8}, {-11, 0}, {-8, -8}, {0, -11}, {8, -8}};
            placed = build(Type::Snare, home + ring[(w.now() / 40 + static_cast<uint32_t>(me_) * 3) % 8], 9, 1);
        }
        else if (gatherers.size() >= 7 && !countOf(Type::Lodge)) placed = build(Type::Lodge, home, 6);
        else if (sew) placed = build(Type::HideFrame, home, 5);
        else if (const Entity* deer = gatherers.size() >= 8 && countOf(Type::TrapPit) < 3 && !w.winter() ? nearest(Type::Deer, home, 26) : nullptr) placed = build(Type::TrapPit, deer->home, 0, 2);
        else if (gatherers.size() >= (roaming_ || w.north() ? 6u : 9u) && !countOf(Type::Workshop)) placed = build(Type::Workshop, home, 5);
        else if (pl.raw > 120 && !countOf(Type::Smokehouse) && pl.has(Tech::Furs)) placed = build(Type::Smokehouse, home, 5);
        else if (pl.grief > 0 && !countOf(Type::SpiritPole) && pl.has(Tech::ToolAge) && pl.canPay(def(Type::SpiritPole).cost)) placed = build(Type::SpiritPole, home, 4);
        else if (const Entity* fish = nearest(Type::Shoal, home, 36); fish && gatherers.size() >= 9 && countOf(Type::DryingRack) < 7 && !covered(fish->pos, Res::Food))
            placed = build(Type::DryingRack, fish->pos, 0);
    }
    if (placed) return;

    // --- caves: move into the empty ones, and spear the bear in its winter sleep to get the others
    if (due(w, 400) && gatherers.size() >= 6 && !w.night()) {
        const Entity* cave = nullptr;
        Fixed far = 30;
        for (const Entity& e : w.entities())
            if (e.type == Type::Cave && !e.owner && w.explored(me_, tileOf(e.pos)) && distance(e.pos, home) < far && w.reachable(home, e, peopleOf(me_))) { far = distance(e.pos, home); cave = &e; }
        if (cave && !w.denned(*cave)) {
            const Entity* who = *std::min_element(gatherers.begin(), gatherers.end(), [&](const Entity* a, const Entity* b) { return distance(a->pos, cave->pos) < distance(b->pos, cave->pos); });
            if (who->task != Task::Build) send({.kind = Command::Target, .units = {who->id}, .target = cave->id});
        } else if (cave && w.winter() && hunters.size() >= 3 && !m_.stage) {
            const Entity* bear = nullptr;
            for (const Entity& e : w.entities()) if (e.type == Type::Bear && distance(e.pos, cave->pos) < 8) bear = &e;
            Command c{.kind = Command::Target};
            for (const Entity* h : hunters) if (!h->sick && h->hp * 10 > def(h->type).hp * 8) c.units.push_back(h->id);
            if (bear && c.units.size() >= 3) { c.target = bear->id; send(c); }
        }
    }

    if (due(w, 1000) && !w.night() && !w.winter() && pl.parts.fat > 30 && w.nextDeed(me_, true) >= 0)
        for (const Entity& e : w.entities())
            if ((e.type == Type::Cave || e.type == Type::SpiritPole) && e.owner == me_ && e.built()) { send({.kind = Command::Paint, .units = {e.id}}); break; }

    // --- somebody sits with every feverish child
    for (const Entity& kid : w.entities()) {
        if (kid.owner != me_ || !kid.sick || !w.child(kid) || kid.downed()) continue;
        const Entity* carer = nullptr;
        bool held = false;
        for (const Entity* g : gatherers) {
            held |= g->task == Task::Tend && g->target == kid.id;
            if (!g->sick && g->task != Task::Tend && !g->cargo && (!carer || distance(g->pos, kid.pos) < distance(carer->pos, kid.pos))) carer = g;
        }
        if (!held && carer) send({.kind = Command::Target, .units = {carer->id}, .target = kid.id});
    }

    // --- who does what: keep food : wood : flint near 6 : 3 : 1
    const int evenings = pl.eats() / std::max(w.mealFor(me_), 1);      // in the snow there is little to find: whoever has enough until the thaw cuts wood
    const int weight[3] = {w.winter() && evenings > w.winterDays() ? 1 : evenings >= (date == 3 ? 3 : 6) ? 3 : 6, pl.wood < (date == 2 ? putBy : winterWood) || (roaming_ && w.season() == Season::Spring && pl.wood < 150) ? 9 : pl.wood > 500 && !w.winter() ? 1 : 3, pl.stone < 90 && gatherers.size() > 5 ? 2 : gatherers.size() > 8 && pl.stone < 150 ? 1 : 0};
    const bool cold = pl.wood < (w.winter() ? w.burns(me_) / 2 : 40);  // a fire without wood kills faster than hunger: enough for the night that comes
    if (!abed && idle.empty() && (gatherers.size() > 6 || cold || (date >= 2 && pl.wood < putBy)) && due(w, 200)) {
        // Nobody is free: call one person off the most crowded job if another is short of hands.
        int share[3];
        for (int r = 0; r < 3; ++r) share[r] = weight[r] ? busy[static_cast<size_t>(r)] * 100 / weight[r] : busy[static_cast<size_t>(r)] * 10000;
        const int most = static_cast<int>(std::max_element(share, share + 3) - share);
        const int least = static_cast<int>(std::min_element(share, share + 3) - share);
        if (share[most] > share[least] + 40)
            for (const Entity* g : gatherers)
                if (g->task == Task::Gather && (!g->cargo || cold) && g->lastWork != Type::None && static_cast<int>(def(g->lastWork).res) == most) {
                    send({.kind = Command::Stop, .units = {g->id}});
                    --busy[static_cast<size_t>(most)];
                    idle.push_back(g);
                    break;
                }
    }
    if (!abed && !beasts.empty() && due(w, 200))                     // not back to the same wood, if there is another
        for (const Entity* g : gatherers) {
            const Entity* t = g->task == Task::Gather ? w.find(g->target) : nullptr;
            if (!t || t->type != Type::Tree || !haunted(t->pos)) continue;
            if (const Entity* other = nearest(Type::Tree, home, 38); other && !haunted(other->pos)) send({.kind = Command::Target, .units = {g->id}, .target = other->id});
        }
    int moved = 0;
    for (const Entity* g : idle) {
        if (g->task != Task::Idle) continue;
        if (moved >= 3) break;
        if (w.child(*g)) {                      // in winter there is nothing for them to do, and nobody waits for that
            if (const Entity* b = plants(18)) ++moved, send({.kind = Command::Target, .units = {g->id}, .target = b->id});
            continue;
        }
        std::array<int, 3> order{0, 1, 2};
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            const int na = weight[a] ? busy[static_cast<size_t>(a)] * 100 / weight[a] : 100000;
            const int nb = weight[b] ? busy[static_cast<size_t>(b)] * 100 / weight[b] : 100000;
            return na != nb ? na < nb : a < b;
        });
        for (int r : order) {
            const Entity* t = nullptr;
            if (r == 0) {
                // Spread the food work: every third pair of hands goes hunting or fishing.
                bool trapper = false;
                for (const Entity* o : gatherers) trapper |= o->lastWork == Type::Snare;
                if (!trapper && countOf(Type::Snare) > 1) t = nearest(Type::Snare, home, 20);
                if (!t && pl.parts.hide < 10) t = nearest(Type::Deer, home, 28);  // no hides, no huts
                if (!t && busy[0] % 3 == 2) t = nearest(Type::Shoal, home, 24);
                if (!t && busy[0] % 3 == 1) t = nearest(Type::Deer, home, 24);
                if (!t) t = plants(30);
                if (!t) t = nearest(Type::Shoal, home, 36);
                if (!t) t = nearest(Type::Deer, home, 34);
            } else {
                t = nearest(r == 1 ? Type::Tree : Type::Flint, home, 38);
            }
            if (!t) continue;
            send({.kind = Command::Target, .units = {g->id}, .target = t->id});
            ++busy[static_cast<size_t>(r)], ++moved;
            break;
        }
    }

    // By the sea most of the hunters sit at the holes, two to each, until there is oil enough for the dark.
    if (w.north() == kFarthest && !w.map().holes.empty() && due(w, 100) && pl.parts.fat < 260) {
        size_t n = 0;
        for (const Entity* h : hunters) {
            const size_t post = n++ / 2 % w.map().holes.size();
            if (h->task != Task::Idle || h->sick || h->hp * 10 < def(h->type).hp * 6) continue;
            std::vector<Vec2> holes;
            for (const Map::Hole& o : w.map().holes) if (w.reachable(home, o.shore, peopleOf(me_))) holes.push_back(o.shore);
            std::sort(holes.begin(), holes.end(), [&](Vec2 a, Vec2 c) { return distance(a, home) < distance(c, home); });
            if (!holes.empty()) send({.kind = Command::Seals, .units = {h->id}, .at = holes[std::min(post, holes.size() - 1)]});
        }
    }

    // Where little grows, the great beasts are food, light and walls.
    if (w.north() >= 2 && !m_.stage && !w.night() && !w.winter() && due(w, 400) && hunters.size() >= 4) {
        Command c{.kind = Command::Target};
        for (const Entity* h : hunters) if (!h->sick && !h->cargo && h->task != Task::Attack && h->hp * 10 > def(h->type).hp * 7) c.units.push_back(h->id);
        if (c.units.size() >= 4)
            if (const Entity* prey = nearest(Type::Mammoth, home, 45)) { c.target = prey->id; send(c); }
    }

    // --- spears that have nothing to guard against bring in hides and meat
    if (!m_.stage && !w.night() && pl.parts.hide < 40 && due(w, 100))
        for (const Entity* h : hunters)
            if (h->task == Task::Idle && !h->sick && !h->cargo && h->hp * 10 > def(h->type).hp * 6)
                if (const Entity* deer = nearest(Type::Deer, home, 26)) send({.kind = Command::Target, .units = {h->id}, .target = deer->id});

    // --- scouting: one hunter keeps pushing back the edge of the known world
    if (due(w, 300) && !m_.stage && !w.winter() && !hunters.empty() && hunters[0]->task == Task::Idle) {
        Vec2 edge;
        Fixed best = 70;
        for (int y = 6; y < Map::N - 6; y += 2)
            for (int x = 6; x < Map::N - 6; x += 2)
                if (const Tile t{x, y}; !w.explored(me_, t) && w.walkable(t))
                    if (const Fixed d = distance(center(t), home) + distance(center(t), hunters[0]->pos) * 0.5_fx; d < best) {
                        best = d;
                        edge = center(t);
                    }
        if (best < 70) send({.kind = Command::Move, .units = {hunters[0]->id}, .at = edge});
    }

    mingle(w);
    give(w, *hearth);
    if (warlike_) raid(w, *hearth, hunters);
    fresh = false;
}

// In autumn, when there is no bad blood, the unmarried go to the meeting. The first tribe is asked who moves: what is fair.
void Bot::mingle(World& w) {
    const Meeting& m = w.meeting();
    if (!mingles || !m.on || m_.stage || !due(w, 40)) return;
    if (w.willing(me_) && !w.wentToMeet(me_) && !w.unmarried(me_).empty()) w.apply({.kind = Command::Meet, .player = me_});
    if (me_ != 1 || !m.asking()) return;
    const Id mover = w.fairMover();
    w.apply({.kind = Command::Wed, .player = me_, .units = mover ? std::vector<Id>{mover} : std::vector<Id>{}});
}

// A gift is returned, sooner or later, and hungry friends are fed.
void Bot::give(World& w, const Entity& hearth) {
    const Player &pl = w.player(me_), &them = w.player(3 - me_);
    if (!due(w, 200) || m_.stage || w.dayTick() < kDayTicks * 28 / 100 || w.dayTick() > kDayTicks * 55 / 100 || !them.alive) return;
    for (const Entity& e : w.entities())
        if (e.type == Type::Grave && e.owner == me_ && e.unburied() && e.was == Type::Hunter && w.player(me_).stone > 150 && w.canLay(me_, e, Type::Hunter) == Deny::None) {
            w.apply({.kind = Command::Lay, .player = me_, .units = {e.id}, .type = Type::Hunter});
            break;
        }
    for (const Entity& e : w.entities()) if (e.type != Type::None && e.owner == me_ && (e.gift != Gift::None || e.task == Task::Beads)) return;     // one at a time
    const int meal = w.mealFor(me_);
    const bool help = pl.friends && them.owed && pl.eats() > meal * 3, back = pl.owes && w.day() >= pl.owes, first = generous_ && them.regard < 70 && them.giftOn != w.day();
    if (!help && !back && !first) return;
    const Gift g = help ? Gift::Food : first && pl.beads ? Gift::Beads : pl.parts.fur >= 14 ? Gift::Furs : pl.eats() > meal * 2 ? Gift::Food : pl.beads ? Gift::Beads : Gift::None;
    if (g != Gift::None && w.canGive(me_, g) == Deny::None && !(first && !back && g == Gift::Food)) {
        w.apply({.kind = Command::Give, .player = me_, .units = {hearth.id}, .type = signOf(g)});
        return;
    }
    if (first && pl.beads < 2 && pl.parts.bone >= 10)
        for (const Entity& e : w.entities())
            if (e.type == Type::Workshop && e.owner == me_ && e.built()) { w.apply({.kind = Command::Beads, .player = me_, .units = {e.id}}); return; }
}

// In a new land: to the place the elders know, unless a wood on the way is thicker, and a fire there.
void Bot::settle(World& w) {
    Command all{.kind = Command::Move, .player = me_, .at = center(w.map().start[me_]) + Vec2{0, 2}};
    bool there = false, busy = false;
    const Entity* begun = nullptr;
    for (const Entity& e : w.entities()) {
        if (e.type == Type::Hearth && e.owner == me_ && !e.built()) begun = &e;
        if (e.type == Type::None || e.owner != me_ || !isHuman(e.type)) continue;
        busy |= e.task == Task::Build;
        there |= distance(e.pos, all.at) < 5 && !w.child(e);
        if (e.task == Task::Idle && !e.downed()) all.units.push_back(e.id);
    }
    if (busy || all.units.empty()) return;
    // A beast has called them away from it: back to the hearth they have paid for. There is no wood for another.
    if (begun && w.reachable(w.find(all.units[0])->pos, *begun, peopleOf(me_))) {
        all.kind = Command::Target, all.target = begun->id;
        w.apply(all);
        return;
    }
    if (there) {
        for (int r = 0; r < 12; ++r)
            for (int k = 0; k < 8 * std::max(r, 1); ++k) {
                const Fixed a = Fixed::ratio(6283 * k, 8000 * std::max(r, 1));
                const Vec2 at = center(w.map().start[me_]) + Vec2{sin(a), cos(a)} * r;
                if (!w.canPlace(me_, Type::Hearth, World::cornerFor(Type::Hearth, at))) continue;
                all.kind = Command::Build, all.at = at, all.type = Type::Hearth;
                w.apply(all);
                return;
            }
    }
    w.apply(all);
}

// The neighbours leave everybody alone for the first year. After that they come every other day or so: first two of
// them, then more. They camp within sight of smoke, wait, attack, and go home when it gets too hot for them.
void Bot::raid(World& w, const Entity& hearth, const std::vector<const Entity*>& hunters) {
    auto order = [&](Command::Kind kind, Vec2 at, const std::vector<const Entity*>& who) {
        Command c{.kind = kind, .player = me_, .at = at};
        for (const Entity* h : who) c.units.push_back(h->id);
        if (!c.units.empty()) w.apply(c);
    };
    // Thieves in the camp: every spear at home goes after them, once anybody has seen them.
    const bool known = std::any_of(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.type != Type::None && e.owner == me_ && e.wary > w.now(); });
    if (known) for (const Entity& e : w.entities()) {
        if (e.type != Type::Hunter || e.owner == me_ || e.downed() || !(e.aggressive || e.hasLoot() || e.task == Task::Attack) || distance(e.pos, hearth.pos) > 16) continue;
        Command c{.kind = Command::Target, .player = me_, .target = e.id};
        for (const Entity* h : hunters)
            if (h->task != Task::Attack && !h->scared(w.now()) && h->task != Task::Tend && !h->sick && !h->hasLoot() && distance(h->pos, hearth.pos) < 40) c.units.push_back(h->id);
        if (!c.units.empty()) w.apply(c);
        break;
    }
    const Entity* foe = nullptr;
    for (const Entity& e : w.entities())
        if (e.type == Type::Hearth && e.owner != me_) foe = &e;
    const Vec2 camp = center({static_cast<int>(m_.place & 0xFFFF), static_cast<int>(m_.place >> 16 & 0xFF)});
    std::vector<const Entity*> party;
    const uint32_t age = w.now() - m_.since;
    auto next = [&](uint32_t stage) { m_.stage = stage; m_.since = w.now(); };

    if (m_.stage == 0) {
        const size_t size = std::min({size_t{2} + m_.raids, size_t{6}, std::max<size_t>(hunters.size(), 3) - 1});
        if (w.player(me_).friends || (w.unmarried(me_).size() >= 6 && w.wentToMeet(3 - me_))) return;       // whoever needs partners for so many keeps the peace with those who come to the fire
        if (w.day() % 6 % 3 == 0 && w.willing(1) && w.willing(2) && !w.unmarried(me_).empty()) return;     // nobody goes to war on the day of the meeting
        if (!foe || w.day() < 7 || (w.north() && !w.wintersHere()) || w.winter() || w.night() || age < static_cast<uint32_t>(kDayTicks) * (w.player(me_).regard >= 15 ? 3 : 1) * 3 / 2 || hunters.size() < size + 1) return;
        const Vec2 dir = normalize(hearth.pos - foe->pos);
        for (int out = 20; out < 26; ++out) {
            const Vec2 at = foe->pos + dir * out;
            if (!Map::inside(tileOf(at)) || !w.walkable(tileOf(at)) || !w.reachable(at, hearth, peopleOf(me_))) continue;
            m_.place = static_cast<uint32_t>(size) << 24 | static_cast<uint32_t>(tileOf(at).y) << 16 | static_cast<uint32_t>(tileOf(at).x);
            party = hunters;
            std::sort(party.begin(), party.end(), [](const Entity* a, const Entity* b) { return a->hp != b->hp ? a->hp > b->hp : a->id.v < b->id.v; });
            party.resize(size);
            order(Command::Move, at, party);
            next(1);
            return;
        }
        return;
    }
    if (m_.stage == 1) {
        if (w.player(me_).friends) { order(Command::Move, hearth.pos + Vec2{0, 4}, hunters); next(0); return; }    // a gift came in time
        for (const Entity* h : hunters) if (distance(h->pos, camp) < 6) party.push_back(h);
        if (age < (w.night() ? 100 : 230) * kTicksPerSecond) return;   // when it gets dark, if that is not too long to wait
        if (party.empty() || !foe) { order(Command::Move, hearth.pos + Vec2{0, 4}, hunters); next(0); return; }
        order(Command::AttackMove, foe->pos + Vec2{0, 3}, party);
        ++m_.raids;
        next(2);
        return;
    }
    for (const Entity* h : hunters) if (distance(h->pos, hearth.pos) > 24 && !h->downed()) party.push_back(h);
    const size_t came = m_.place >> 24;
    // Whoever has begun to break down a wall wants to see what is behind it.
    const bool breaking = std::any_of(party.begin(), party.end(), [&](const Entity* h) { const Entity* t = w.find(h->target); return t && isBarrier(t->type); });
    if (age > (breaking ? 100 : 55) * kTicksPerSecond || party.size() * 2 <= came) {
        order(Command::Move, hearth.pos + Vec2{0, 4}, party);
        next(0);
    }
}

}  // namespace sim
