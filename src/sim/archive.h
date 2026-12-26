// Turns values into little-endian bytes, bytes into values, or values into a fingerprint.
//
// What is written tells the names of all it holds (shapes.h), so a file outlives the program that wrote it: what the reader does not
// know it skips, and what the file does not have keeps the value it has in a new one. Fields and values may come, go and change places.
// Only a new name for an old thing has to be told to the reader (`Renamed`), or the old thing is forgotten.
//
// A type takes part by having an `io(archive, value)` that lists its fields with SAVED; save.cpp has them for the parts of the world.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>
#include "sim/shapes.h"
#include "sim/world.h"

namespace sim {

inline uint64_t hash(std::span<const uint8_t> bytes) {
    uint64_t h = 1469598103934665603ULL;
    for (uint8_t b : bytes) h = (h ^ b) * 1099511628211ULL;
    return h;
}

template <class T> concept Number = std::is_integral_v<T> || std::is_enum_v<T>;

template <class E, class C> struct By { C& of; };                    // an array with a place for each value of an enum
template <class E, class C> By<E, C> by(C& of) { return {of}; }
template <class T> struct Slots { std::vector<T>& of; };             // things with a type, or free places without one
template <class T> Slots<T> slots(std::vector<T>& of) { return {of}; }

struct Writer {
    std::vector<uint8_t> bytes;
    Shapes shapes;
    static constexpr bool reading = false;
    template <Number T> void number(T& v) {
        const auto u = static_cast<uint64_t>(v);
        for (size_t i = 0; i < sizeof(T); ++i) bytes.push_back(static_cast<uint8_t>(u >> (8 * i)));
    }
    bool first(const void* type) {                                   // time to describe it?
        if (std::find(known_.begin(), known_.end(), type) != known_.end()) return false;
        known_.push_back(type);
        return true;
    }

private:
    std::vector<const void*> known_;
};
// Adds everything up instead of writing it down: the same walk over the world gives its fingerprint.
struct Hasher {
    uint64_t sum = 1469598103934665603ULL;
    static constexpr bool reading = false;
    template <Number T> void number(T& v) { sum = (sum ^ static_cast<uint64_t>(v)) * 1099511628211ULL; sum ^= sum >> 29; }
};

struct Renamed { std::string_view of, was, is; };       // a field or value of `of`; or, with that empty, a type

class Reader {
public:
    static constexpr bool reading = true;
    bool ok = true;
    bool lost = false;                                  // there was a value of an enum that has no name any more

    Reader(std::span<const uint8_t> bytes, const Shapes& shapes, std::span<const Renamed> renamed = {});
    bool atEnd() const { return ok && at_ == bytes_.size(); }

    template <class T> void begin(T& v) {               // something that is written by itself, and not part of anything
        node_ = named(kTypeName<T>);
        if (node_ < 0) { ok = false; return; }
        io(*this, v);
    }

    // For the functions below. Each reads what the file has at this place, if it is what they expect, and otherwise passes over it.
    struct Node { char kind = 0; int width = 0, ref = -1, of = -1; uint32_t count = 0; };
    bool expects(char kind) {
        if (nodes_[static_cast<size_t>(node_)].kind == kind && ok) return true;
        skip(node_);
        return false;
    }
    const Node& node() const { return nodes_[static_cast<size_t>(node_)]; }
    template <class T> void part(int node, T&& v) { const int back = std::exchange(node_, node); io(*this, v); node_ = back; }
    void skip(int node, int deep = 0);
    uint32_t count();                                   // of what follows in a list
    bool flag();                                        // whether the one that may be there is
    int occupied(int node);                             // the shape of the thing at this place, -1 if the place is free
    void words(std::string& v);

    template <Number T> void number(T& v) {
        const Node n = node();
        if constexpr (std::is_enum_v<T>) {
            if (!expects('e')) return;
            const std::vector<int>& to = values<T>(n.ref);
            const uint64_t was = raw(n.width);
            if (was < to.size() && to[was] >= 0) v = static_cast<T>(to[was]);
            else v = T{}, lost = true;
        } else {
            if (n.kind != 'i' && n.kind != 'u' && n.kind != 'b') { skip(node_); return; }
            uint64_t u = raw(n.width);
            if (n.kind == 'i' && n.width < 8 && u >> (8 * n.width - 1)) u |= ~uint64_t{0} << (8 * n.width);
            if constexpr (std::is_same_v<T, bool>) v = u != 0;
            else v = static_cast<T>(u);
        }
    }
    // Where each value of an enum in the file has its place today; -1: nowhere.
    template <class E> const std::vector<int>& values(int ref) {
        std::vector<int>& to = values_[static_cast<size_t>(ref)];
        if (to.empty()) to = match(enums_[static_cast<size_t>(ref)].values, kTypeName<E>, {kValueNames<E>.begin(), kValueNames<E>.end()});
        return to;
    }
    template <class S, class... T> void record(const char* names, T&&... v) {
        const Node n = node();
        if (!expects('s')) return;
        if (records_[static_cast<size_t>(n.ref)].name != kTypeName<S>) { skip(node_); return; }
        const auto [plan, fresh] = plans_.try_emplace(&kTypeName<S>);
        if (fresh) {
            const std::vector<std::string> now = fieldNames(names);
            plan->second = match(records_[static_cast<size_t>(n.ref)].was, kTypeName<S>, {now.begin(), now.end()});
        }
        const std::vector<int>& children = records_[static_cast<size_t>(n.ref)].of;
        for (size_t i = 0; i < children.size() && ok; ++i) {
            const int to = plan->second[i];
            int k = 0;
            if (to < 0) skip(children[i]);
            else (void)((k++ == to && (part(children[i], v), true)) || ...);
        }
    }

private:
    struct Struct { std::string name; std::vector<std::string> was; std::vector<int> of; };
    std::span<const uint8_t> bytes_;
    std::span<const Renamed> renamed_;
    size_t at_ = 0;
    int node_ = 0;
    std::vector<Node> nodes_;
    std::vector<Struct> records_;
    std::vector<Shapes::Enum> enums_;
    std::vector<std::vector<int>> values_;
    std::map<const void*, std::vector<int>> plans_;

    uint64_t raw(int width);
    int named(std::string_view record) const;           // the node of a struct
    int compile(std::string_view& shape);
    std::string_view today(std::string_view of, std::string_view was) const;
    std::vector<int> match(const std::vector<std::string>& then, std::string_view of, const std::vector<std::string_view>& now) const;
};

// --- the shape of everything that is not a struct of our own

template <class A, class T> struct Shape {
    static void tell(A&, std::string& out) { out += 's'; out += kTypeName<T>; out += ';'; }
};
template <class A, class T> std::string shapeOf(A& a) { std::string s; Shape<A, T>::tell(a, s); return s; }
template <class A, class E> void tellEnum(A& a) {
    if (!a.first(&kValueNames<E>)) return;
    Shapes::Enum e{std::string(kTypeName<E>), {}};
    for (const std::string_view v : kValueNames<E>) if (v.empty()) break; else e.values.emplace_back(v);
    a.shapes.enums.push_back(std::move(e));
}
template <class A, Number T> struct Shape<A, T> {
    static void tell(A& a, std::string& out) {
        out += std::is_enum_v<T> ? 'e' : std::is_same_v<T, bool> ? 'b' : std::is_signed_v<T> ? 'i' : 'u';
        out += static_cast<char>('0' + sizeof(T));
        if constexpr (std::is_enum_v<T>) { tellEnum<A, T>(a); out += kTypeName<T>; out += ';'; }
    }
};
template <class A> struct Shape<A, Fixed> { static void tell(A&, std::string& out) { out += "i8"; } };
template <class A> struct Shape<A, Id> { static void tell(A&, std::string& out) { out += "u4"; } };
template <class A> struct Shape<A, Vec2> { static void tell(A&, std::string& out) { out += "#2:i8"; } };
template <class A> struct Shape<A, Vec3> { static void tell(A&, std::string& out) { out += "#3:i8"; } };
template <class A> struct Shape<A, Tile> { static void tell(A&, std::string& out) { out += "#2:i4"; } };
template <class A> struct Shape<A, std::string> { static void tell(A&, std::string& out) { out += '$'; } };
template <class A, class T> struct Shape<A, std::vector<T>> { static void tell(A& a, std::string& out) { out += '*'; Shape<A, T>::tell(a, out); } };
template <class A, class T> struct Shape<A, std::optional<T>> { static void tell(A& a, std::string& out) { out += '?'; Shape<A, T>::tell(a, out); } };
template <class A, class T> struct Shape<A, Slots<T>> { static void tell(A& a, std::string& out) { out += "*!"; Shape<A, T>::tell(a, out); } };
template <class A, class T, size_t N> struct Shape<A, std::array<T, N>> { static void tell(A& a, std::string& out) { out += '#' + std::to_string(N) + ':'; Shape<A, T>::tell(a, out); } };
template <class A, class T, size_t N> struct Shape<A, T[N]> { static void tell(A& a, std::string& out) { out += '#' + std::to_string(N) + ':'; Shape<A, T>::tell(a, out); } };
template <class C> inline constexpr size_t kPlaces = std::tuple_size_v<C>;
template <class T, size_t N> inline constexpr size_t kPlaces<T[N]> = N;
template <class A, class E, class C> struct Shape<A, By<E, C>> {
    static void tell(A& a, std::string& out) {
        tellEnum<A, E>(a);
        out += '@' + std::string(kTypeName<E>) + ';' + std::to_string(kPlaces<C>) + ':';
        Shape<A, std::remove_cvref_t<decltype(std::declval<C&>()[0])>>::tell(a, out);
    }
};

// --- how each of them goes in and out

template <class S, class A, class... T> void record(A& a, const char* names, T&&... v) {
    static_assert(kTypeName<S>.find_first_of(" {(`") == std::string_view::npos, "every compiler has another word for an unnamed namespace, and saved games travel");
    if constexpr (A::reading) a.template record<S>(names, v...);
    else {
        if constexpr (std::is_same_v<A, Writer>) {
            if (a.first(&kTypeName<S>)) {
                const std::vector<std::string> name = fieldNames(names);
                Shapes::Record r{std::string(kTypeName<S>), {}};
                size_t i = 0;
                (r.fields.push_back({name[i++], shapeOf<A, std::remove_cvref_t<T>>(a)}), ...);
                a.shapes.records.push_back(std::move(r));
            }
        }
        (io(a, v), ...);
    }
}
// The fields of `of`, each as one would write it: SAVED(a, v, v.food, v.wood)
#define SAVED(a, of, ...) ::sim::record<std::remove_cvref_t<decltype(of)>>(a, #__VA_ARGS__, __VA_ARGS__)

template <class A, class T> void row(A& a, std::span<T* const> v) {   // a fixed number of the same
    if constexpr (A::reading) {
        const auto n = a.node();
        if (!a.expects('#')) return;
        for (uint32_t i = 0; i < n.count; ++i) if (i < v.size()) a.part(n.of, *v[i]); else a.skip(n.of);
    } else for (T* x : v) io(a, *x);
}
template <class A, Number T> void io(A& a, T& v) { a.number(v); }
template <class A> void io(A& a, Fixed& v) { io(a, v.raw); }
template <class A> void io(A& a, Id& v) { io(a, v.v); }
template <class A> void io(A& a, Vec2& v) { row<A, Fixed>(a, std::array{&v.x, &v.y}); }
template <class A> void io(A& a, Vec3& v) { row<A, Fixed>(a, std::array{&v.x, &v.y, &v.z}); }
template <class A> void io(A& a, Tile& v) { row<A, int>(a, std::array{&v.x, &v.y}); }
template <class A, class T, size_t N> void io(A& a, std::array<T, N>& v) { std::array<T*, N> at; for (size_t i = 0; i < N; ++i) at[i] = &v[i]; row<A, T>(a, at); }
template <class A, class T, size_t N> void io(A& a, T (&v)[N]) { std::array<T*, N> at; for (size_t i = 0; i < N; ++i) at[i] = &v[i]; row<A, T>(a, at); }
template <class A> void io(A& a, std::string& v) {
    if constexpr (A::reading) a.words(v);
    else {
        auto n = static_cast<uint32_t>(v.size());
        io(a, n);
        for (char c : v) { auto b = static_cast<uint8_t>(c); io(a, b); }
    }
}
template <class A, class T> void io(A& a, std::optional<T>& v) {
    if constexpr (A::reading) {
        const auto n = a.node();
        if (!a.expects('?')) return;
        v.reset();
        if (a.flag()) a.part(n.of, v.emplace());
    } else {
        bool has = v.has_value();
        io(a, has);
        if (has) io(a, *v);
    }
}
template <class A, class T> void io(A& a, std::vector<T>& v) {
    if constexpr (A::reading) {
        const auto n = a.node();
        if (!a.expects('*')) return;
        v.assign(a.count(), T{});
        for (T& x : v) a.part(n.of, x);
    } else {
        auto n = static_cast<uint32_t>(v.size());
        io(a, n);
        for (T& x : v) io(a, x);
    }
}
template <class A, class T> void io(A& a, Slots<T>& v) {
    if constexpr (A::reading) {
        const auto n = a.node();
        if (!a.expects('*')) return;
        v.of.assign(a.count(), T{});
        for (T& x : v.of) if (const int thing = a.occupied(n.of); thing >= 0) a.part(thing, x);
    } else {
        auto n = static_cast<uint32_t>(v.of.size());
        io(a, n);
        for (T& x : v.of) if (x.type == decltype(x.type){}) io(a, x.type); else io(a, x);
    }
}
template <class A, class E, class C> void io(A& a, By<E, C>& v) {
    if constexpr (A::reading) {
        const auto n = a.node();
        if (!a.expects('@')) return;
        const std::vector<int>& to = a.template values<E>(n.ref);
        for (uint32_t i = 0; i < n.count; ++i)
            if (i < to.size() && to[i] >= 0 && static_cast<size_t>(to[i]) < std::size(v.of)) a.part(n.of, v.of[static_cast<size_t>(to[i])]);
            else a.skip(n.of);
    } else for (auto& x : v.of) io(a, x);
}

// --- whole files: what is in it, then the things themselves, then a fingerprint of all that

struct Opened { Shapes shapes; std::span<const uint8_t> rest; };
std::vector<uint8_t> sealed(uint32_t magic, const Writer& w);
std::optional<Opened> opened(uint32_t magic, std::span<const uint8_t> bytes);      // nothing if it is damaged or something else

}  // namespace sim
