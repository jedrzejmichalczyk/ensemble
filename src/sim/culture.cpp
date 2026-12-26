// What people do that feeds nobody: tell in the evening what has happened, and paint it on the rock so that it stays.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr size_t kByHeart = 14;                                      // so much a tribe remembers without a wall
constexpr uint32_t kTale = 9 * kTicksPerSecond;

int weight(const Deed& d) {
    switch (d.kind) {
        case Deed::Kill: return d.type == Type::Mammoth ? 9 : d.type == Type::Bear || d.type == Type::Lion ? 8 : 4;
        case Deed::Spitted: return 8;
        case Deed::Death: return 10;
        case Deed::ToolAge: case Deed::North: return 10;
        case Deed::Famine: return 7;
        case Deed::Cave: case Deed::Caught: case Deed::Friends: case Deed::Buried: return 7;
        default: return 5;
    }
}

std::string beast(Type t) { return std::string(t == Type::Wolf ? "a wolf" : t == Type::Lion ? "a cave lion" : t == Type::Bear ? "a cave bear" : t == Type::Mammoth ? "a mammoth" : t == Type::Seal ? "the first seal" : "the first deer"); }

}  // namespace

std::string told(const Deed& d) {
    const std::string who = kNames[d.who % kNameCount];
    switch (d.kind) {
        case Deed::Kill: return who + " killed " + beast(d.type);
        case Deed::Spitted: return beast(d.type) + " ran onto " + who + "'s spear";
        case Deed::Death: {
            const char* how = d.cause == Cause::Claws ? " was taken by beasts" : d.cause == Cause::Spear ? " fell to a spear" : d.cause == Cause::Cold ? " froze" : d.cause == Cause::Hunger ? " starved" :
                              d.cause == Cause::Illness ? " died of a fever" : d.cause == Cause::Fire ? " died in the fire" : d.cause == Cause::Fall ? " fell to their death" : d.cause == Cause::Age ? " grew old and died by the fire" : " was crushed";
            return who + how;
        }
        case Deed::Robbed: return "strangers robbed our stores";
        case Deed::Caught: return who + " caught a thief";
        case Deed::Loot: return "we brought home what was theirs";
        case Deed::Winter: return "we came through the winter";
        case Deed::Famine: return "there was nothing to eat";
        case Deed::ToolAge: return "we learned to make better tools";
        case Deed::Cave: return "we found the cave";
        case Deed::Joined: return who + " came to our fire and stayed";
        case Deed::Friends: return "the neighbours became our friends";
        case Deed::Buried: return "we laid " + who + " in the earth with gifts";
        case Deed::Born: return who + " was the first child born here";
        case Deed::Pit: return beast(d.type) + " fell into our pit";
        case Deed::North: return "we walked north to " + landName(d.who);
    }
    return "";
}

// Keeps a deed, unless `most` like it are remembered already: the tenth wolf is no story any more. Too many, and one is forgotten.
void World::keep(uint8_t owner, Deed d, int most) {
    if (!owner) return;
    Player& pl = players_[owner];
    std::vector<Deed>& all = pl.deeds;
    if (std::count_if(all.begin(), all.end(), [&](const Deed& o) { return o.kind == d.kind && o.type == d.type; }) >= most) return;
    d.day = static_cast<uint16_t>(day());
    all.push_back(d);
    if (static_cast<size_t>(std::count_if(all.begin(), all.end(), [](const Deed& o) { return !o.painted; })) <= kByHeart) return;
    auto worst = all.end();
    for (auto it = all.begin(); it + 1 != all.end(); ++it)
        if (!it->painted && (worst == all.end() || weight(*it) + it->told < weight(*worst) + worst->told)) worst = it;
    const int gone = static_cast<int>(worst - all.begin());
    if (pl.tale == gone) pl.tale = -1;
    else if (pl.tale > gone) --pl.tale;
    all.erase(worst);
}

// Everything that happens passes by here; what is worth telling stays.
void World::emit(Event e) {
    events_.push_back(e);
    remember(e);
    auto nameOf = [&](Id id) { const Entity* p = find(id); return p && isHuman(p->type) ? p->name : uint16_t{0}; };
    switch (e.kind) {
        case Event::Death:
            if (isHuman(e.type)) keep(e.player, {.kind = Deed::Death, .who = static_cast<uint16_t>(e.value), .cause = e.cause}, 40);
            else if (const Entity* by = find(e.who); isAnimal(e.type) && by && isHuman(by->type))
                keep(by->owner, {.kind = Deed::Kill, .type = e.type, .who = by->name}, e.type == Type::Deer || e.type == Type::Wolf ? 1 : 4);
            break;
        case Event::Impaled: keep(e.player, {.kind = Deed::Spitted, .type = e.type, .who = nameOf(e.who)}, 2); break;
        case Event::Robbed: {
            const std::vector<Deed>& all = players_[e.player].deeds;    // several thieves on one night are one story
            const bool same = std::any_of(all.begin(), all.end(), [&](const Deed& o) { return o.kind == Deed::Robbed && o.day == day(); });
            if (!same) keep(e.player, {.kind = Deed::Robbed}, 3);
            break;
        }
        case Event::Pitfall:
            if (isAnimal(e.type) && !e.value) keep(e.player, {.kind = Deed::Pit, .type = e.type}, 1);
            break;
        case Event::Recovered: keep(e.player, {.kind = Deed::Caught, .who = nameOf(e.who)}, 3); break;
        case Event::Looted: keep(e.player, {.kind = Deed::Loot}, 2); break;
        case Event::Hungry: if (e.value == 2) keep(e.player, {.kind = Deed::Famine}, 4); break;
        case Event::Researched: if (e.tech == Tech::ToolAge) keep(e.player, {.kind = Deed::ToolAge}, 1); break;
        case Event::Built: if (e.type == Type::Cave) keep(e.player, {.kind = Deed::Cave}, 1); break;
        case Event::Befriended: if (e.value) keep(e.player, {.kind = Deed::Friends}, 1); break;
        case Event::Joined: keep(e.player, {.kind = Deed::Joined, .who = nameOf(e.target)}, 3); break;
        case Event::Born: keep(e.player, {.kind = Deed::Born, .who = nameOf(e.target)}, 1); break;
        default: break;
    }
}

// What the next tale, or the next painting, is about.
int World::nextDeed(int p, bool toPaint) const {
    const std::vector<Deed>& all = player(p).deeds;
    int best = -1, most = -1000;
    for (size_t i = 0; i < all.size(); ++i) {
        const Deed& d = all[i];
        if (toPaint && d.painted) continue;
        const int score = weight(d) - (toPaint ? 0 : d.told * 6) - (day() - d.day) / 2;
        if (score > most) { most = score; best = static_cast<int>(i); }
    }
    return best;
}

// After the meal, those who are full, safe and together listen. It costs them nothing but the evening.
void World::tales() {
    if (now_ % 10) return;
    for (uint8_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        if (day() % 6 == 0 && dayTick() >= kDayTicks / 4 && dayTick() < kDayTicks / 4 + 10 && pl.alive && !pl.marching)
            keep(p, {.kind = Deed::Winter}, 100);
        const bool time = supper(p) && dayTick() > kMealtime + 2 * kTicksPerSecond;
        if (!time && pl.tale < 0) continue;
        std::vector<Entity*> round;
        const Entity* fire = nullptr;
        for (uint16_t s : actors_) {
            Entity& e = ents_[s];
            if (e.owner != p) continue;
            if (isHuman(e.type) && e.task == Task::Supper && e.path.empty()) round.push_back(&e);
            if (e.type == Type::Hearth && e.lit()) fire = &e;
        }
        const Entity* teller = find(pl.teller);
        if (pl.tale >= 0) {
            if (!time || !fire || !teller || teller->task != Task::Supper) { pl.tale = -1; pl.teller = {}; continue; }   // an alarm, or bed
            if (now_ < pl.taleEnds) continue;
            Deed& d = pl.deeds[static_cast<size_t>(pl.tale)];
            if (d.told < 100) ++d.told;
            for (Entity* e : round) {
                e->heart = now_ + kDayTicks;
                if (child(*e)) e->grownAt -= std::min(e->grownAt - now_, uint32_t{8 * kTicksPerSecond} * (teller->old ? 2 : 1));   // they learn how the world goes, and most from the old
            }
            pl.grief -= std::min(pl.grief, kGriefTicks / (pl.has(Tech::Flute) ? 5 : 10));
            pl.tale = -1;
            pl.teller = {};
        }
        if (dayTick() + static_cast<int>(kTale) > kFireside || pl.owed || !fire || round.size() < 3) continue;
        const int next = nextDeed(p, false);
        if (next < 0) continue;
        const uint16_t hero = pl.deeds[static_cast<size_t>(next)].who;
        const bool last = teller == nullptr;
        const auto since = [&](const Entity* e) { return e->life >= 0 ? lifeOf(*e).born : 0; };
        Entity* who = nullptr;                                      // the hero, if they are here; or the oldest
        for (Entity* e : round) if (!child(*e) && !e->sick && (!who || (e->name == hero) > (who->name == hero) || ((e->name == hero) == (who->name == hero) && since(e) < since(who)))) who = e;
        if (!who || !last) continue;
        pl.teller = who->id;
        pl.tale = next;
        pl.taleEnds = now_ + kTale;
        emit({.kind = Event::Tale, .player = p, .at = fire->pos, .who = who->id, .value = next});
    }
}

void World::paint(Entity& e) {
    const Entity* wall = get(e.target);
    if (!wall || nextDeed(e.owner, true) < 0) {
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        if (habit != Type::None) e.task = Task::Gather;
        return;
    }
    if (!approach(e, *wall, kBuildReach)) return;
    e.work = Work::Swing;
    if (++e.workTick < 20 * kTicksPerSecond) return;
    const int which = nextDeed(e.owner, true);
    Player& pl = players_[e.owner];
    pl.deeds[static_cast<size_t>(which)].painted = true;
    emit({.kind = Event::Painted, .player = e.owner, .at = wall->pos, .who = e.id, .target = wall->id, .value = which});
    const Type habit = e.lastWork;
    idle(e);
    e.lastWork = habit;
    if (habit != Type::None) e.task = Task::Gather;
}

// Stories make brave, and pictures make braver.
int World::spirit(const Entity& e) const {
    const std::vector<Deed>& all = player(e.owner).deeds;
    return (e.heart > now_ ? 10 : 0) + std::min(8, 2 * static_cast<int>(std::count_if(all.begin(), all.end(), [](const Deed& d) { return d.painted; })));
}

}  // namespace sim
