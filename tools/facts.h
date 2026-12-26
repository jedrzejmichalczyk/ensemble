// What happened in a match, in numbers. The same for a person, an agent, a script and the computer, so that they can be compared: it looks at
// the world after every tick and asks nobody. `json()` is what the lab reads (lab/README.md says what each number means).
#pragma once
#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "sim/version.h"
#include "sim/world.h"

namespace text {

// JSON, as much of it as we need: things are put down in order, and the commas come by themselves.
class Json {
public:
    std::string s;
    Json& key(const char* k) { comma(); quote(k); s += ':'; fresh_ = true; return *this; }
    Json& open(char c) { comma(); s += c; fresh_ = true; return *this; }
    Json& close(char c) { s += c; fresh_ = false; return *this; }
    Json& value(const std::string& v) { comma(); quote(v); return *this; }
    Json& value(const char* v) { return value(std::string(v)); }
    Json& value(bool v) { comma(); s += v ? "true" : "false"; return *this; }
    Json& value(double v) { comma(); char b[32]; std::snprintf(b, sizeof b, "%.2f", v); s += b; return *this; }
    template <std::integral T> Json& value(T v) { comma(); s += std::to_string(v); return *this; }
    template <class T> Json& value(const std::optional<T>& v) { if (v) return value(*v); comma(); s += "null"; return *this; }
    template <class T> Json& add(const char* k, const T& v) { return key(k).value(v); }
    template <class T> Json& add(const char* k, const std::map<std::string, T>& m) { key(k).open('{'); for (const auto& [a, b] : m) add(a.c_str(), b); return close('}'); }

private:
    bool fresh_ = true;
    void comma() { if (!fresh_) s += ','; fresh_ = false; }
    void quote(const std::string& v) {
        s += '"';
        for (const char c : v) {
            if (c == '"' || c == '\\') s += '\\', s += c;
            else if (static_cast<unsigned char>(c) < 32) s += ' ';
            else s += c;
        }
        s += '"';
    }
};

inline const char* seasonName(sim::Season s) {
    constexpr const char* names[] = {"thaw", "summer", "autumn", "winter"};
    return names[static_cast<size_t>(s)];
}

class Facts {
public:
    void order(bool led = false) { ++(led ? led_ : orders_); if (!days_.empty()) ++(led ? days_.back().led : days_.back().orders); }

    void answer(const sim::World& w) {      // after an order: what comes of it at once is told and cleared before the next tick
        Day none;
        for (const sim::Event& e : w.events()) hear(w, e, days_.empty() ? none : days_.back());
    }
    void see(const sim::World& w) {         // after every tick, before the events are cleared
        using namespace sim;
        const Player& p = w.player(1);
        if (days_.empty()) from_ = w.now() - 1;
        now_ = minute(w);
        if (days_.empty() || days_.back().day != w.day()) days_.push_back({.day = w.day(), .season = seasonName(w.season()), .people = p.pop, .food = p.eats(), .wood = p.wood, .orders = days_.empty() ? orders_ : 0, .led = days_.empty() ? led_ : 0});       // the first orders come before the first tick
        Day& d = days_.back();
        if (w.winter() && !cold_) winters_.push_back({.day = w.day(), .people = p.pop, .wood = p.wood, .food = p.eats(), .need = w.burns(1) * w.winterDays()});
        cold_ = w.winter();
        for (const Event& e : w.events()) hear(w, e, d);
        if (cold_ && !winters_.empty()) winters_.back().left = p.pop;
        peak_ = std::max(peak_, p.pop);
        if (w.now() % kTicksPerSecond) return;
        const bool day = w.dayTick() > kDayTicks * 28 / 100 && w.dayTick() < kDayTicks * 70 / 100;
        for (const Entity& e : w.entities()) {
            if (e.type == Type::None || e.owner != 1 || !isHuman(e.type)) continue;
            ++d.lived;
            d.cold += e.warmth < 350 && !e.downed();
            if (day && !w.child(e) && !e.downed() && !e.sick) ++d.awake, d.idle += e.task == Task::Idle;
        }
        friends_ += w.player(2).friends && w.now() % kDayTicks < kTicksPerSecond;
    }

    std::string json(const sim::World& w) const {
        using namespace sim;
        const Player &p = w.player(1), &them = w.player(2);
        Json j;
        j.open('{');
        j.add("version", kVersion).add("rules", kRules).add("land", w.map().kind == Land::Crossing ? "crossing" : "valley").add("north", w.north()).add("gentle", w.gentle());
        j.add("from", from_ / 1200.0).add("minutes", now_).add("day", w.day()).add("alive", p.alive).add("fell", fell_).add("won", won_).add("arrived", arrived_);
        j.add("people", p.pop).add("beds", p.popCap).add("peak", peak_).add("born", born_).add("died", deaths_.size()).add("downed", falls_.size()).add("saved", saved_).add("joined", joined_);
        j.add("orders", orders_).add("led", led_).add("hungry", hungry_).add("fires_out", fires_).add("robbed", robbed_).add("stolen", stolen_).add("looted", looted_).add("spoiled", spoiled_);
        j.add("gifts", gifts_).add("given", given_).add("friends", friends_).add("couples", couples_).add("refused", refused_);
        j.add("food", p.eats()).add("wood", p.wood).add("flint", p.stone);
        j.key("rival").open('{').add("alive", them.alive).add("people", them.pop).add("died", theirs_).close('}');
        j.add("built", built_).add("learned", learned_).add("brought", brought_);
        j.key("days").open('[');
        for (const Day& d : days_)
            j.open('{').add("day", d.day).add("season", d.season).add("people", d.people).add("food", d.food).add("wood", d.wood).add("orders", d.orders).add("led", d.led).add("lived", d.lived).add("awake", d.awake)
                .add("idle", d.idle).add("cold", d.cold).add("downed", d.downed).add("died", d.died).add("born", d.born).close('}');
        j.close(']').key("winters").open('[');
        for (const Winter& v : winters_) j.open('{').add("day", v.day).add("people", v.people).add("left", v.left).add("wood", v.wood).add("need", v.need).add("food", v.food).add("died", v.died).add("fires_out", v.fires).close('}');
        j.close(']').key("deaths").open('[');
        for (const Death& x : deaths_) j.open('{').add("day", x.day).add("minute", x.minute).add("season", x.season).add("name", x.name).add("age", x.age).add("cause", x.cause).add("by", x.by).close('}');
        j.close(']').key("falls").open('[');
        for (const Fall& x : falls_) j.open('{').add("day", x.day).add("minute", x.minute).add("season", x.season).add("name", x.name).add("cause", x.cause).add("by", x.by).add("saved", x.saved).close('}');
        return j.close(']').close('}').s;
    }

private:
    struct Day { int day = 0; const char* season = ""; int people = 0, food = 0, wood = 0, orders = 0, led = 0, lived = 0, awake = 0, idle = 0, cold = 0, downed = 0, died = 0, born = 0; };
    struct Winter { int day = 0, people = 0, left = 0, wood = 0, food = 0, need = 0, died = 0, fires = 0; };
    struct Death { int day; double minute; const char* season; std::string name; int age; std::string cause, by; };
    struct Fall { int day; double minute; const char* season; std::string name, cause, by; bool saved = false; uint32_t who; };
    std::vector<Day> days_;
    std::vector<Winter> winters_;
    std::vector<Death> deaths_;
    std::vector<Fall> falls_;
    std::map<std::string, double> built_, learned_;     // the first of its kind, in minutes
    std::map<std::string, int> brought_;
    std::map<uint32_t, std::string> hit_;               // who struck last
    uint32_t from_ = 0;
    double now_ = 0;
    bool cold_ = false;
    int orders_ = 0, led_ = 0, peak_ = 0, born_ = 0, saved_ = 0, joined_ = 0, hungry_ = 0, fires_ = 0, robbed_ = 0, stolen_ = 0, looted_ = 0, spoiled_ = 0, gifts_ = 0, given_ = 0, friends_ = 0, couples_ = 0, refused_ = 0, theirs_ = 0;
    std::optional<double> fell_, won_, arrived_;

    double minute(const sim::World& w) const { return (w.now() - from_) / 1200.0; }
    std::string by(sim::Id who) const { const auto it = hit_.find(who.v); return it == hit_.end() ? "" : it->second; }

    void hear(const sim::World& w, const sim::Event& e, Day& d) {
        using namespace sim;
        if (e.kind == Event::PlayerFallen) { (e.player == 1 ? fell_ : won_) = now_; return; }
        if (e.kind == Event::Hit) { if (const Entity* from = w.find(e.who)) hit_[e.target.v] = from->owner ? "rival" : def(from->type == Type::Carcass ? from->was : from->type).name; return; }
        if (e.kind == Event::Death && e.player == 2 && isHuman(e.type)) ++theirs_;
        if (e.player != 1) return;
        const char* season = seasonName(w.season());
        switch (e.kind) {
            case Event::Death: {
                if (!isHuman(e.type)) break;
                int age = 0;
                Cause end = e.cause;
                for (const int i : w.player(1).fallen) if (const Life& l = w.player(1).lives[static_cast<size_t>(i)]; l.name == e.value) age = (static_cast<int>(w.now()) - l.born) / kDayTicks, end = l.end;
                deaths_.push_back({w.day(), now_, season, kNames[e.value], age, fate(end), by(e.target)});
                ++d.died;
                if (cold_ && !winters_.empty()) ++winters_.back().died;
                break;
            }
            case Event::Downed: {
                const Entity* who = w.find(e.target);
                falls_.push_back({w.day(), now_, season, who ? kNames[who->name] : "", e.value ? fate(Cause::Hunger) : fate(e.cause), by(e.target), false, e.target.v});
                ++d.downed;
                break;
            }
            case Event::Saved:
                ++saved_, hit_.erase(e.target.v);
                for (auto it = falls_.rbegin(); it != falls_.rend(); ++it) if (it->who == e.target.v) { it->saved = true; break; }
                break;
            case Event::Born: ++born_, ++d.born; break;
            case Event::Joined: ++joined_; break;
            case Event::Hungry: ++hungry_; break;
            case Event::FireOut: ++fires_; if (cold_ && !winters_.empty()) ++winters_.back().fires; break;
            case Event::Robbed: ++robbed_; break;
            case Event::Stolen: stolen_ += e.value; break;
            case Event::Looted: looted_ += e.value; break;
            case Event::Spoiled: spoiled_ += e.value; break;
            case Event::Gave: ++gifts_; break;
            case Event::Given: ++given_; break;
            case Event::Paired: ++couples_; break;
            case Event::Denied: ++refused_; break;
            case Event::Arrived: arrived_ = now_; break;
            case Event::Deposit: brought_[def(e.type).name] += e.value; break;
            case Event::Built: built_.try_emplace(def(e.type).name, now_); break;
            case Event::Researched: learned_.try_emplace(def(e.tech).name, now_); break;
            default: break;
        }
    }
};

}  // namespace text
