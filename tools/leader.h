// Leads a tribe across the mountains, well or badly, by the orders a player could give. What it knows of the land is the way
// it has chosen; what it sees of its people is what the screen shows. Used to find out how deadly a crossing is, and why.
#pragma once
#include <algorithm>
#include "sim/world.h"

struct Leader {
    const char* name;
    int way;                    // 0 the pass, 1 the gorge
    double leave;               // in days after the start; until then they gather and hunt
    sim::Type most;             // what to pack
    bool careful;               // stops for the night, for the tired and for the cold
    bool wise = false;          // ... sleeps below the pass, leaves at first light and never stops on the heights

    enum { Home, March, Camp, There } phase = Home;
    size_t next = 0;
    uint32_t since = 0, went = 0, stuck = 0;
    sim::Id fire;
    int camps = 0;

    void think(sim::World& w) {
        using namespace sim;
        if (w.now() % 20 != 3 || !w.player(1).alive || phase == There) return;
        if (!went) went = w.now();
        std::vector<const Entity*> all, grown, hunters, down;
        const Entity* hearth = nullptr;
        for (const Entity& e : w.entities()) {
            if (e.owner != 1 || e.type == Type::None) continue;
            if (e.type == Type::Hearth && e.built()) hearth = &e;
            if (!isHuman(e.type)) continue;
            if (e.downed()) { down.push_back(&e); continue; }
            all.push_back(&e);
            if (!w.child(e)) grown.push_back(&e);
            if (e.type == Type::Hunter) hunters.push_back(&e);
        }
        if (all.empty()) return;
        auto send = [&](Command c) { c.player = 1; w.apply(c); };
        auto ids = [](const std::vector<const Entity*>& who) { std::vector<Id> out; for (const Entity* e : who) out.push_back(e->id); return out; };
        const Player& pl = w.player(1);
        if (w.player(1).arrived) { phase = There; return; }

        if (phase == Home) {
            for (const Entity* e : all) {
                if (e->task != Task::Idle) continue;
                const Type wish[2][2] = {{Type::Tree, Type::BerryBush}, {Type::BerryBush, Type::Tree}};
                const Entity* best = nullptr;
                for (const Type t : wish[w.child(*e) || pl.wood > 170]) {
                    const Type like = e->type == Type::Hunter ? Type::Deer : t;
                    for (const Entity& r : w.entities())
                        if (r.type == like && (isAnimal(like) || r.amount > 0) && w.explored(1, tileOf(r.pos)) && w.reachable(e->pos, r) && distance(r.pos, e->pos) < 26 && (!best || distance(r.pos, e->pos) < distance(best->pos, e->pos))) best = &r;
                    if (best) break;
                }
                if (best) send({.kind = Command::Target, .units = {e->id}, .target = best->id});
            }
            if (w.now() < went + static_cast<uint32_t>(leave * kDayTicks) || !hearth) return;
            send({.kind = Command::Pack, .units = {hearth->id}, .type = most});
            phase = March;
            since = w.now();
            return;
        }

        Vec2 mid;
        int tired = 0, cold = kWarm;
        for (const Entity* e : all) { mid += e->pos; tired = std::max(tired, e->tired); cold = std::min(cold, e->warmth); }
        mid = mid * (Fixed(1) / static_cast<int>(all.size()));
        // A beast close by: every spear against it. Somebody fallen: everybody stops until they are on their feet.
        const Entity* beast = nullptr;
        for (const Entity& e : w.entities())
            if ((e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear) && w.visible(1, tileOf(e.pos)) && distance(e.pos, mid) < 9 && (e.task == Task::Attack || distance(e.pos, mid) < 5)) beast = &e;
        if (beast && !hunters.empty()) {
            for (const Entity* e : careful ? grown : hunters) if (e->task != Task::Attack) send({.kind = Command::Target, .units = {e->id}, .target = beast->id});
            if (careful) return;
        }
        // Against the cold only a fire helps: one is lit beside them, if there is wood for it and room, and everybody waits for it. Where none can burn,
        // nobody can be helped, and the others go on.
        for (size_t i = down.size(); i--;) {
            const Entity& d = *down[i];
            if (d.harm != Cause::Cold) continue;
            bool burns = false;
            for (const Entity& f : w.entities()) {
                if (f.owner != 1 || (f.type != Type::Campfire && f.type != Type::Hearth) || distance(f.pos, d.pos) > 14) continue;
                if (!f.built() && std::any_of(grown.begin(), grown.end(), [&](const Entity* e) { return e->task == Task::Build && e->target == f.id; })) return;
                burns |= f.built() && f.lit();
            }
            for (int k = 0; k < 16 && !burns && pl.wood >= 20 && !grown.empty(); ++k) {
                const Vec2 at = d.pos + kAround[k % 8] * (k < 8 ? 1 : 2);
                if (!w.canPlace(1, Type::Campfire, World::cornerFor(Type::Campfire, at))) continue;
                send({.kind = Command::Build, .units = ids(grown), .at = at, .type = Type::Campfire});
                return;                                 // it may have moved everything in memory
            }
            if (!burns) down.erase(down.begin() + static_cast<std::ptrdiff_t>(i));
        }
        if (!down.empty() && (careful || down.size() > 1)) {
            for (const Entity* d : down) {
                const Entity* helper = nullptr;
                bool helped = false;
                for (const Entity* e : grown) {
                    helped |= e->task == Task::Tend && e->target == d->id;
                    if (e->task != Task::Tend && (!helper || distance(e->pos, d->pos) < distance(helper->pos, d->pos))) helper = e;
                }
                if (!helped && helper) send({.kind = Command::Target, .units = {helper->id}, .target = d->id});
            }
            return;
        }
        const double hour = static_cast<double>(w.dayTick()) / kDayTicks;       // 0.25 dawn, 0.75 dusk
        const auto& path = w.map().ways[static_cast<size_t>(way)];
        const Vec2 goal = center(w.map().start[2]);

        if (phase == Camp) {
            const Entity* f = w.find(fire);
            if (f && !f->built() && std::none_of(grown.begin(), grown.end(), [](const Entity* e) { return e->task == Task::Build; })) send({.kind = Command::Target, .units = ids(grown), .target = fire});
            const bool lit = f && f->lit();
            for (const Entity* e : all)
                if (lit && e->task != Task::Rest && e->task != Task::Warm && e->task != Task::Tend) send({.kind = Command::Rest, .units = {e->id}});
            const bool well = tired < 120 && cold > 850, day = hour > 0.22 && hour < (way == 0 && next == 3 ? 0.33 : 0.62);
            if ((well && day) || (!lit && w.now() - since > 1500 && (day || !pl.wood)) || w.now() - since > 6000) { phase = March; since = w.now(); stuck = 0; }
            return;
        }
        const Vec2 to = next < path.size() ? center(path[next]) : goal;
        if (distance(mid, to) < 4.5_fx && next < path.size()) { ++next; stuck = 0; return; }
        if (careful && distance(mid, goal) > 20 && !(wise && w.map().height(mid) > 5)) {
            const bool dusk = hour > 0.66 || hour < 0.24, foot = next == 3 && (hour > 0.33 || (wise && tired > 250)) && way == 0;      // up the pass only at dawn, before the storms
            if ((dusk || foot || tired > 780 || cold < 420) && pl.wood >= 30 && w.now() - since > 400) {
                for (int r = 1; r < 6; ++r)
                    for (int k = 0; k < 8; ++k) {
                        const Vec2 at = mid + kAround[k] * r;
                        if (!w.canPlace(1, Type::Campfire, World::cornerFor(Type::Campfire, at))) continue;
                        send({.kind = Command::Build, .units = ids(grown), .at = at, .type = Type::Campfire});
                        for (const Entity& e : w.entities()) if (e.type == Type::Campfire && e.owner == 1 && !e.built()) fire = e.id;
                        phase = Camp;
                        since = w.now();
                        ++camps;
                        return;
                    }
            }
        }
        if (w.now() % 100 < 20) {                       // keep together: those ahead wait
            std::vector<Id> go;
            for (const Entity* e : all) if (!careful || distance(e->pos, to) + 6 > distance(mid, to)) go.push_back(e->id);
            send({.kind = Command::Move, .units = go, .at = to});
            if (++stuck > 30 && next < path.size()) { ++next; stuck = 0; }
        }
    }

    static constexpr sim::Vec2 kAround[8] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
};

inline const Leader kLeaders[] = {
    {"careless, pass, at once", 0, 0.0, sim::Type::None, false},
    {"careless, gorge, at once", 1, 0.0, sim::Type::None, false},
    {"careless, pass, in winter", 0, 2.0, sim::Type::BerryBush, false},
    {"careful, pass, wood", 0, 0.95, sim::Type::Tree, true},
    {"careful, pass, food", 0, 0.95, sim::Type::BerryBush, true},
    {"wise, pass, wood", 0, 0.28, sim::Type::Tree, true, true},
    {"wise, pass, light", 0, 0.28, sim::Type::None, true, true},
    {"wise, pass, food", 0, 0.28, sim::Type::BerryBush, true, true},
    {"careful, gorge, wood", 1, 0.95, sim::Type::Tree, true},
    {"careful, gorge, food", 1, 0.95, sim::Type::BerryBush, true},
    {"careful, pass, in winter", 0, 2.0, sim::Type::Tree, true},
    {"careful, gorge, in winter", 1, 2.0, sim::Type::Tree, true},
};
