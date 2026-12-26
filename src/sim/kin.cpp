// Who belongs to whom, and what became of them. A tribe forgets none of its people: everybody has a life in Player::lives,
// with a mother and a father where they are known, and one line for each thing that befell them.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr uint32_t kInArms = kChildTicks * 2 / 3;                    // so long before it is grown a child can be left to others
constexpr Fixed kCall = 28;                                          // so far one comes running for one's own

const Life* at(const Player& p, int life) { return life >= 0 && life < static_cast<int>(p.lives.size()) ? &p.lives[static_cast<size_t>(life)] : nullptr; }
std::string nameIn(const Player& p, int life) { const Life* l = at(p, life); return l ? kNames[l->name] : "somebody"; }
bool she(const Player& p, int life) { const Life* l = at(p, life); return l && her(l->name); }

const char* word(Kin k, bool hers) {
    switch (k) {
        case Kin::Mate: return "partner";
        case Kin::Parent: return hers ? "mother" : "father";
        case Kin::Child: return hers ? "daughter" : "son";
        case Kin::Sibling: return hers ? "sister" : "brother";
        case Kin::Grandparent: return hers ? "grandmother" : "grandfather";
        case Kin::Grandchild: return hers ? "granddaughter" : "grandson";
        case Kin::None: break;
    }
    return "";
}
std::string number(int n) {
    constexpr const char* words[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"};
    return n < 13 ? words[n] : std::to_string(n);
}
std::string beasts(Type t, int n) {
    const std::string many = t == Type::Wolf ? "wolves" : t == Type::Lion ? "cave lions" : t == Type::Bear ? "cave bears" : t == Type::Mammoth ? "mammoths" : t == Type::Seal ? "seals" : "deer";
    const std::string one = t == Type::Wolf ? "a wolf" : t == Type::Lion ? "a cave lion" : t == Type::Bear ? "a cave bear" : t == Type::Mammoth ? "a mammoth" : t == Type::Seal ? "a seal" : "a deer";
    return n == 1 ? one : number(n) + " " + many;
}
std::string offspring(const Player& p, int life, bool namedOnes) {   // "Ibi and Reva", or "four"
    std::vector<int> kids;
    for (size_t i = 0; i < p.lives.size(); ++i) if (p.lives[i].mother == life || p.lives[i].father == life) kids.push_back(static_cast<int>(i));
    if (kids.empty()) return "";
    if (kids.size() == 1) return nameIn(p, kids[0]);
    return kids.size() == 2 && namedOnes ? nameIn(p, kids[0]) + " and " + nameIn(p, kids[1]) : number(static_cast<int>(kids.size()));
}

}  // namespace

Kin kinship(const Player& p, int of, int to) {
    const Life *a = at(p, of), *b = at(p, to);
    if (!a || !b || a == b) return Kin::None;
    if (a->mate == to) return Kin::Mate;
    if (a->mother == to || a->father == to) return Kin::Parent;
    if (b->mother == of || b->father == of) return Kin::Child;
    if ((a->mother >= 0 && a->mother == b->mother) || (a->father >= 0 && a->father == b->father)) return Kin::Sibling;
    const auto above = [&](const Life& l, int who) { const Life *m = at(p, l.mother), *f = at(p, l.father); return (m && (m->mother == who || m->father == who)) || (f && (f->mother == who || f->father == who)); };
    return above(*a, to) ? Kin::Grandparent : above(*b, of) ? Kin::Grandchild : Kin::None;
}

std::string kinOf(const Player& p, int life) {
    const Life* l = at(p, life);
    if (!l) return "";
    const bool hers = her(l->name);
    std::string s;
    const auto add = [&](const std::string& t) { s += (s.empty() ? "" : ", ") + t; };
    if (l->came) add(l->from >= 0 ? "came from the neighbours" : "came from another fire");
    if (l->away) add("lives with the neighbours");
    if (l->mother >= 0 && l->father >= 0) add(std::string(word(Kin::Child, hers)) + " of " + nameIn(p, l->mother) + " and " + nameIn(p, l->father));
    else if (l->mother >= 0 || l->father >= 0) add(std::string(word(Kin::Child, hers)) + " of " + nameIn(p, std::max(l->mother, l->father)));
    if (const Life* m = at(p, l->mate)) add((m->gone ? hers ? "widow of " : "widower of " : "with ") + std::string(kNames[m->name]));
    if (const std::string kids = offspring(p, life, false); !kids.empty()) add(std::string(word(Kin::Parent, hers)) + " of " + kids);
    int young = 0, last = -1;
    for (size_t i = 0; i < p.lives.size(); ++i) if (kinship(p, life, static_cast<int>(i)) == Kin::Grandchild) { ++young; last = static_cast<int>(i); }
    if (young) add(std::string(word(Kin::Grandparent, hers)) + " of " + (young == 1 ? nameIn(p, last) : number(young)));
    return s;
}

std::string told(const Player& p, int life, const Moment& m) {
    const std::string who = nameIn(p, m.who);
    const bool hers = she(p, life);
    switch (m.kind) {
        case Moment::Grew: return "Is a child no longer";
        case Moment::Spear: return "Took up the spear";
        case Moment::Kill: return "Killed " + beasts(m.type, m.times);
        case Moment::Spitted: return "Held the spear that " + beasts(m.type, 1) + " ran onto";
        case Moment::Saved: return std::string("Struck down by ") + fate(m.cause) + ". " + who + " came and saved " + (hers ? "her" : "him");
        case Moment::Helped: return "Saved " + who + "'s life" + (m.times > 1 ? ", " + number(m.times) + " times" : "");
        case Moment::Fever: return m.who < 0 ? "Got over a fever, alone" : "Got over a fever, with " + who + " by the bed";
        case Moment::Sat: return "Sat with " + who + " through a fever";
        case Moment::Paired: return "Became a couple with " + who;
        case Moment::Child: return who + " was born";
        case Moment::Lost: {
            const Kin k = kinship(p, life, m.who);
            return std::string("Lost ") + (hers ? "her " : "his ") + word(k == Kin::None ? Kin::Mate : k, she(p, m.who)) + " " + who + " to " + fate(m.cause);
        }
        case Moment::Buried: return "Buried " + who;
        case Moment::Thief: return m.times > 1 ? "Caught " + number(m.times) + " thieves" : "Caught a thief";
        case Moment::Painted: return "Painted what happened on the wall";
        case Moment::Gift: return m.times > 1 ? "Carried gifts to the neighbours" : "Carried a gift to the neighbours";
        case Moment::Ran: return m.times > 1 ? "Lost heart and ran, more than once" : "Lost heart and ran";
        case Moment::Aged: return "Grew old";
        case Moment::Farewell: return std::string("Sat with ") + (hers ? "her " : "his ") + word(kinship(p, life, m.who), she(p, m.who)) + " " + who + " at the end";
        case Moment::Left: return std::string("Went to live with ") + kNames[m.who] + " at the neighbours' fire";
        case Moment::North: return "Walked north to " + landName(m.who);
    }
    return "";
}

std::string farewell(const Player& p, int life) {
    const Life* l = at(p, life);
    if (!l) return "";
    const bool hers = her(l->name);
    const Moment* best = nullptr;
    const auto weighs = [](const Moment& m) {
        return m.kind == Moment::Kill || m.kind == Moment::Spitted ? m.type == Type::Mammoth ? 5 : m.type == Type::Bear ? 4 : m.type == Type::Lion ? 3 : 0 : m.kind == Moment::Helped ? 2 : 0;
    };
    for (const Moment& m : l->story) if (weighs(m) > (best ? weighs(*best) : 0)) best = &m;
    if (best && best->kind != Moment::Helped) return "slayer of " + beasts(best->type, best->times);
    if (const std::string kids = offspring(p, life, true); !kids.empty()) return std::string(word(Kin::Parent, hers)) + " of " + kids;
    if (best) return "who saved " + nameIn(p, best->who);
    if (l->mother >= 0 || l->father >= 0) return nameIn(p, l->mother >= 0 ? l->mother : l->father) + "'s " + word(Kin::Child, hers);
    return l->came ? "who came from another fire" : at(p, l->mate) ? nameIn(p, l->mate) + "'s partner" : "";
}

const Entity* World::bodyOf(int p, int life) const {
    for (uint16_t s : actors_) if (const Entity& e = ents_[s]; e.owner == p && isHuman(e.type) && e.life == life) return &e;
    return nullptr;
}

Id World::person(Type t, uint8_t owner, Vec2 at, Sex sex) {
    const Id id = spawn(t, owner, at);
    Entity& e = *get(id);
    Player& pl = players_[owner];
    // Nobody is named after the living or the mourned, unless every name has been given.
    const auto fits = [&](int n) { return sex == Sex::Any || her(n) == (sex == Sex::Her); };
    const auto alive = [&](int n) { return std::any_of(ents_.begin(), ents_.end(), [&](const Entity& o) { return isHuman(o.type) && o.id != id && o.name == n; }); };
    const auto known = [&](int n) { return std::any_of(pl.lives.begin(), pl.lives.end(), [&](const Life& l) { return l.name == n; }); };
    const int from = rng_.range(0, kNameCount - 1);
    int name = -1;
    for (int i = 0; i < kNameCount && name < 0; ++i) if (const int n = (from + i * 37) % kNameCount; fits(n) && !alive(n) && !known(n)) name = n;
    for (int i = 0; i < kNameCount && name < 0; ++i) if (const int n = (from + i * 37) % kNameCount; fits(n) && !alive(n)) name = n;
    e.name = static_cast<uint16_t>(std::max(name, 0));
    e.life = static_cast<int>(pl.lives.size());
    pl.lives.push_back({.name = e.name, .day = static_cast<uint16_t>(day())});
    aged(pl.lives.back(), rng_.range(kDayTicks * 2, kDayTicks * 5));
    return id;
}

// --- How long a life is --------------------------------------------------------------------------------

int World::evening(int day) { return (day - 1) * kDayTicks - kDayTicks * 3 / 10 + kMealtime + kDayTicks * rng_.range(2, 6) / 100; }

// Nobody dies of old age in the middle of the day: it is in the evening, by the fire.
void World::aged(Life& l, int age) {
    l.born = static_cast<int>(now_) - age;
    l.dies = evening((l.born + rng_.range(kLifetime, kLongLife) + kDayTicks * 3 / 10) / kDayTicks + 1);
}

bool World::growOld(Entity& e) {
    if (e.life < 0) return false;
    const int now = static_cast<int>(now_), born = lifeOf(e).born, dies = lifeOf(e).dies;
    if (!e.old && now - born >= kOldAt) {
        e.old = true;
        emit({.kind = Event::Aged, .player = e.owner, .at = e.pos, .target = e.id});
    }
    if (now >= dies && !e.airborne && !e.downed()) {
        e.harm = Cause::Age;
        die(e);
        return true;
    }
    if (const int gone = now - (dies - kFading); gone >= 0 && gone < 10) {      // home, to the fire
        emit({.kind = Event::Fading, .player = e.owner, .at = e.pos, .target = e.id});
        if (const Entity* camp = campOf(e.owner); camp && !e.downed() && e.task != Task::Attack && reachable(e.pos, *camp, peopleOf(e.owner))) {
            idle(e);
            e.lastWork = Type::None;
            e.task = Task::Move;
            walkTo(e, seatBy(*camp, e));
        }
    }
    return false;
}

// Everybody has one place they come from, whichever fire they sit at now. Cousins share a grandparent, an uncle's parents are his niece's grandparents.
bool World::related(int p, int a, int q, int b) const {
    std::vector<int> mine, theirs;
    const auto above = [&](auto& self, int of, int life, int deep, std::vector<int>& out) -> void {
        for (int moves = 0; moves < 8 && at(player(of), life) && at(player(of), life)->from >= 0; ++moves) life = at(player(of), life)->from, of = 3 - of;
        const Life* l = at(player(of), life);
        if (!l) return;
        out.push_back(life * kPlayers + of);
        if (deep) self(self, of, l->mother, deep - 1, out), self(self, of, l->father, deep - 1, out);
    };
    above(above, p, a, 2, mine), above(above, q, b, 2, theirs);
    return std::any_of(mine.begin(), mine.end(), [&](int i) { return std::find(theirs.begin(), theirs.end(), i) != theirs.end(); });
}

// Two families: a couple with the mother or father of one of them, and a couple with a child who is grown.
void World::family(uint8_t owner, std::span<const Vec2> at, int hunters) {
    const bool flip = rng_.range(0, 1);
    const Sex one = flip ? Sex::Her : Sex::Him, other = flip ? Sex::Him : Sex::Her;
    const Sex sex[6] = {other, rng_.range(0, 1) ? Sex::Her : Sex::Him, Sex::Her, Sex::Him, Sex::Any, one};
    int life[6];
    for (int i = 0; i < 6; ++i) {
        Entity& e = *get(person(i >= 6 - hunters ? Type::Hunter : Type::Gatherer, owner, at[static_cast<size_t>(i)], sex[i]));
        life[i] = e.life;
        e.old = i == 1;
    }
    std::vector<Life>& all = players_[owner].lives;
    constexpr int age[] = {30, 153, 46, 46, 18, 30};                // tenths of a day: the old one lives to see the spring
    for (int i = 0; i < 6; ++i) aged(all[static_cast<size_t>(life[i])], kDayTicks / 10 * age[i] + rng_.range(-kDayTicks / 4, kDayTicks / 4));
    all[static_cast<size_t>(life[1])].dies = evening(day() + 5);
    const auto of = [&](int i) -> Life& { return all[static_cast<size_t>(life[i])]; };
    of(0).mate = life[5], of(5).mate = life[0];
    of(2).mate = life[3], of(3).mate = life[2];
    of(4).mother = life[2], of(4).father = life[3];
    Life& young = of(rng_.range(0, 1) ? 0 : 5);
    (her(of(1).name) ? young.mother : young.father) = life[1];
}

// Whose child would be the next: a couple, and she has no small one to carry about. The one with the fewest comes first.
int World::motherToBe(int p, int after) const {
    const Player& pl = player(p);
    std::vector<uint8_t> can(pl.lives.size()), small(pl.lives.size());
    std::vector<int> kids(pl.lives.size());
    for (const Entity& e : ents_) {
        if (!isHuman(e.type) || e.owner != p || e.life < 0) continue;
        const auto i = static_cast<size_t>(e.life);
        can[i] = !child(e) && !e.old;
        if (const int m = pl.lives[i].mother; m >= 0) small[static_cast<size_t>(m)] |= now_ + kInArms < e.grownAt;
    }
    for (const Life& l : pl.lives) if (l.mother >= 0) ++kids[static_cast<size_t>(l.mother)];
    std::vector<int> all;
    for (size_t i = 0; i < pl.lives.size(); ++i)
        if (const int m = pl.lives[i].mate; can[i] && !small[i] && her(pl.lives[i].name) && m >= 0 && can[static_cast<size_t>(m)] && pl.lives[i].since < day()) all.push_back(static_cast<int>(i));
    std::stable_sort(all.begin(), all.end(), [&](int a, int b) { return kids[static_cast<size_t>(a)] < kids[static_cast<size_t>(b)]; });
    return after < static_cast<int>(all.size()) ? all[static_cast<size_t>(after)] : -1;
}

void World::bear(Entity& baby, int mother) {
    std::vector<Life>& all = players_[baby.owner].lives;
    const int father = all[static_cast<size_t>(mother)].mate;
    all[static_cast<size_t>(baby.life)].mother = mother;
    all[static_cast<size_t>(baby.life)].father = father;
    aged(all[static_cast<size_t>(baby.life)], 0);
    for (const int parent : {mother, father}) remember(baby.owner, parent, {.kind = Moment::Child, .who = baby.life});
}

void World::remember(uint8_t owner, int life, Moment m) {
    if (!owner || !at(player(owner), life)) return;
    std::vector<Moment>& story = players_[owner].lives[static_cast<size_t>(life)].story;
    for (Moment& o : story) if (o.kind == m.kind && o.type == m.type && o.who == m.who) { ++o.times; return; }
    m.day = static_cast<uint16_t>(day());
    story.push_back(m);
}

// What is worth a line in somebody's life. Everything that happens passes by here, see World::emit.
void World::remember(const Event& e) {
    const auto of = [&](Id id, Moment m) { if (const Entity* p = find(id); p && isHuman(p->type)) remember(p->owner, p->life, m); };
    const auto lifeOf = [&](Id id) { const Entity* p = find(id); return p ? p->life : -1; };
    switch (e.kind) {
        case Event::Grown: of(e.target, {.kind = Moment::Grew}); break;
        case Event::Aged: of(e.target, {.kind = Moment::Aged}); break;
        case Event::Trained: of(e.who, {.kind = Moment::Spear}); break;
        case Event::Death: if (isAnimal(e.type)) of(e.who, {.kind = Moment::Kill, .type = e.type}); break;
        case Event::Impaled: of(e.who, {.kind = Moment::Spitted, .type = e.type}); break;
        case Event::Saved:
            for (uint16_t s : actors_)
                if (const Entity& h = ents_[s]; isHuman(h.type) && h.task == Task::Tend && h.target == e.target) {
                    of(h.id, {.kind = Moment::Helped, .who = lifeOf(e.target)});
                    of(e.target, {.kind = Moment::Saved, .who = h.life, .cause = e.cause});
                    break;
                }
            break;
        case Event::Recovered: of(e.who, {.kind = Moment::Thief}); break;
        case Event::Painted: of(e.who, {.kind = Moment::Painted}); break;
        case Event::Gave: of(e.who, {.kind = Moment::Gift}); break;
        case Event::Buried: of(e.who, {.kind = Moment::Buried, .who = lifeOf(e.target)}); break;
        case Event::Broke: if (!e.value) of(e.target, {.kind = Moment::Ran}); break;
        case Event::Paired:
            of(e.who, {.kind = Moment::Paired, .who = lifeOf(e.target)});
            of(e.target, {.kind = Moment::Paired, .who = lifeOf(e.who)});
            break;
        default: break;
    }
}

void World::miss(const Entity& dead) {
    Player& pl = players_[dead.owner];
    if (!at(pl, dead.life)) return;
    Life& l = pl.lives[static_cast<size_t>(dead.life)];
    l.gone = static_cast<uint16_t>(day());
    l.end = dead.harm;
    for (uint16_t s : actors_) {
        Entity& e = ents_[s];
        if (e.id == dead.id || !isHuman(e.type) || !akin(e, dead)) continue;
        const bool there = dead.harm == Cause::Age && distance(e.pos, dead.pos) < 9;       // whoever could say goodbye
        e.missing = now_ + (there ? kMissing / 3 : kMissing);
        if (there) remember(e.owner, e.life, {.kind = Moment::Farewell, .who = dead.life});
        else remember(e.owner, e.life, {.kind = Moment::Lost, .who = dead.life, .cause = dead.harm});
    }
}

// Whoever can be spared comes to one of their own who lies there bleeding or burning with fever.
Entity* World::ownPeople(const Entity& e) {
    Entity* best = nullptr;
    for (uint16_t s : actors_) {
        Entity& h = ents_[s];
        if (h.owner != e.owner || !isHuman(h.type) || h.id == e.id || child(h) || h.downed() || h.sick || h.within || !akin(h, e)) continue;
        if (h.task != Task::Idle && h.task != Task::Gather && h.task != Task::Return && h.task != Task::Build) continue;
        if (const Fixed d = distance(h.pos, e.pos); d < (best ? distance(best->pos, e.pos) : kCall) && reachable(h.pos, e.pos, peopleOf(h.owner))) best = &h;
    }
    return best;
}

// In the evening, by the fire, somebody moves over to sit beside somebody else.
void World::pairUp() {
    if (dayTick() != kMealtime) return;
    for (uint8_t p = 1; p < kPlayers; ++p) {
        const std::vector<Life>& all = player(p).lives;
        std::vector<const Entity*> women, men;
        for (uint16_t s : actors_) {
            const Entity& e = ents_[s];
            if (e.owner != p || !isHuman(e.type) || child(e) || e.old || e.downed() || e.life < 0) continue;
            const Life* mate = at(player(p), all[static_cast<size_t>(e.life)].mate);
            if (mate && (!mate->gone || mate->gone + 2 > day())) continue;    // taken, or not over it yet
            if (std::find(meeting_.going.begin(), meeting_.going.end(), e.id) != meeting_.going.end()) continue;       // tomorrow they will see who else there is
            (her(e.name) ? women : men).push_back(&e);
        }
        const Entity *she = nullptr, *he = nullptr;
        int most = -1;
        for (const Entity* a : women)
            for (const Entity* b : men) {
                if (kinship(player(p), a->life, b->life) != Kin::None || related(p, a->life, p, b->life)) continue;
                int warm = 0;                                       // what they have been through together
                for (const Moment& m : all[static_cast<size_t>(a->life)].story) warm += m.who == b->life ? m.times : 0;
                for (const Moment& m : all[static_cast<size_t>(b->life)].story) warm += m.who == a->life ? m.times : 0;
                if (warm > most) { most = warm; she = a; he = b; }
            }
        if (!she) continue;
        for (const auto& [one, other] : {std::pair{she, he}, std::pair{he, she}}) {
            Life& l = players_[p].lives[static_cast<size_t>(one->life)];
            l.mate = other->life;
            l.since = static_cast<uint16_t>(day());
        }
        emit({.kind = Event::Paired, .player = p, .at = she->pos, .who = she->id, .target = he->id});
    }
}

}  // namespace sim
