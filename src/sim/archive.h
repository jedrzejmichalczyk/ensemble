// Turns values into little-endian bytes, bytes into values, or values into a fingerprint.
// A type takes part by having an `io(archive, value)`; save.cpp has them for the parts of the world.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>
#include "sim/world.h"

namespace sim {

inline uint64_t hash(std::span<const uint8_t> bytes) {
    uint64_t h = 1469598103934665603ULL;
    for (uint8_t b : bytes) h = (h ^ b) * 1099511628211ULL;
    return h;
}

template <class T> concept Number = std::is_integral_v<T> || std::is_enum_v<T>;

struct Writer {
    std::vector<uint8_t> bytes;
    static constexpr bool reading = false;
    template <Number T> void number(T& v) {
        const auto u = static_cast<uint64_t>(v);
        for (size_t i = 0; i < sizeof(T); ++i) bytes.push_back(static_cast<uint8_t>(u >> (8 * i)));
    }
};
// Adds everything up instead of writing it down: the same walk over the world gives its fingerprint.
struct Hasher {
    uint64_t sum = 1469598103934665603ULL;
    static constexpr bool reading = false;
    template <Number T> void number(T& v) { sum = (sum ^ static_cast<uint64_t>(v)) * 1099511628211ULL; sum ^= sum >> 29; }
};
struct Reader {
    std::span<const uint8_t> bytes;
    size_t at = 0;
    bool ok = true;
    static constexpr bool reading = true;
    template <Number T> void number(T& v) {
        if (bytes.size() - at < sizeof(T)) { ok = false; v = T{}; return; }
        uint64_t u = 0;
        for (size_t i = 0; i < sizeof(T); ++i) u |= uint64_t{bytes[at++]} << (8 * i);
        if constexpr (std::is_same_v<T, bool>) v = u != 0;
        else v = static_cast<T>(u);
    }
};

template <class A, Number T> void io(A& a, T& v) { a.number(v); }
template <class A> void io(A& a, Fixed& v) { io(a, v.raw); }
template <class A> void io(A& a, Vec2& v) { io(a, v.x); io(a, v.y); }
template <class A> void io(A& a, Id& v) { io(a, v.v); }
template <class A, class T, size_t N> void io(A& a, std::array<T, N>& v) { for (T& x : v) io(a, x); }
template <class A, class T, size_t N> void io(A& a, T (&v)[N]) { for (T& x : v) io(a, x); }
template <class A, class T> void io(A& a, std::optional<T>& v) {
    bool has = v.has_value();
    io(a, has);
    if constexpr (A::reading) { if (has) v.emplace(); else v.reset(); }
    if (has) io(a, *v);
}
template <class A, class T> void io(A& a, std::vector<T>& v) {
    auto n = static_cast<uint32_t>(v.size());
    io(a, n);
    if constexpr (A::reading) {
        if (n > a.bytes.size() - a.at) { a.ok = false; return; }  // every element takes at least a byte
        v.assign(n, T{});
    }
    for (T& x : v) io(a, x);
}
template <class A, class... T> void all(A& a, T&... v) { (io(a, v), ...); }

}  // namespace sim
