// Fixed-point maths. Every number that can influence the outcome of a match goes through
// these types, so a match replays bit-for-bit on any CPU, compiler or optimisation level.
#pragma once
#include <compare>
#include <cstdint>

namespace sim {

struct Fixed {
    int64_t raw = 0;  // 48.16
    static constexpr int kShift = 16;
    static constexpr int64_t kOne = int64_t{1} << kShift;

    constexpr Fixed() = default;
    constexpr Fixed(int v) : raw(int64_t{v} * kOne) {}
    static constexpr Fixed fromRaw(int64_t r) { Fixed f; f.raw = r; return f; }
    static constexpr Fixed ratio(int64_t num, int64_t den) { return fromRaw(num * kOne / den); }

    constexpr int floor() const { return static_cast<int>(raw >> kShift); }
    // For presentation only: never feed the result back into the simulation.
    constexpr float toFloat() const { return static_cast<float>(raw) / static_cast<float>(kOne); }

    constexpr Fixed operator-() const { return fromRaw(-raw); }
    constexpr Fixed& operator+=(Fixed o) { raw += o.raw; return *this; }
    constexpr Fixed& operator-=(Fixed o) { raw -= o.raw; return *this; }
    friend constexpr Fixed operator+(Fixed a, Fixed b) { return fromRaw(a.raw + b.raw); }
    friend constexpr Fixed operator-(Fixed a, Fixed b) { return fromRaw(a.raw - b.raw); }
    friend constexpr Fixed operator*(Fixed a, Fixed b) { return fromRaw((a.raw * b.raw) >> kShift); }
    friend constexpr Fixed operator/(Fixed a, Fixed b) { return fromRaw(a.raw * kOne / b.raw); }
    friend constexpr auto operator<=>(Fixed, Fixed) = default;
};

// Compile-time literal, e.g. 0.45_fx. The conversion happens in the compiler, not at run time.
consteval Fixed operator""_fx(long double v) {
    return Fixed::fromRaw(static_cast<int64_t>(v * Fixed::kOne + 0.5L));
}
consteval Fixed operator""_fx(unsigned long long v) { return Fixed(static_cast<int>(v)); }

constexpr Fixed abs(Fixed a) { return a.raw < 0 ? -a : a; }
constexpr Fixed min(Fixed a, Fixed b) { return a < b ? a : b; }
constexpr Fixed max(Fixed a, Fixed b) { return a > b ? a : b; }
constexpr Fixed clamp(Fixed v, Fixed lo, Fixed hi) { return min(max(v, lo), hi); }
constexpr Fixed lerp(Fixed a, Fixed b, Fixed t) { return a + (b - a) * t; }

constexpr int64_t isqrt(int64_t v) {
    if (v <= 0) return 0;
    uint64_t n = static_cast<uint64_t>(v), root = 0, bit = uint64_t{1} << 62;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= root + bit) { n -= root + bit; root = (root >> 1) + bit; }
        else root >>= 1;
        bit >>= 2;
    }
    return static_cast<int64_t>(root);
}
constexpr Fixed sqrt(Fixed v) { return Fixed::fromRaw(isqrt(v.raw * Fixed::kOne)); }

struct Vec2 {
    Fixed x, y;
    friend constexpr Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
    friend constexpr Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
    friend constexpr Vec2 operator*(Vec2 a, Fixed s) { return {a.x * s, a.y * s}; }
    constexpr Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    friend constexpr bool operator==(Vec2, Vec2) = default;
};
constexpr Fixed length(Vec2 v) { return sqrt(v.x * v.x + v.y * v.y); }
constexpr Fixed distance(Vec2 a, Vec2 b) { return length(a - b); }
constexpr Vec2 normalize(Vec2 v) {
    const Fixed l = length(v);
    return l.raw == 0 ? Vec2{1, 0} : Vec2{v.x / l, v.y / l};
}

constexpr Fixed dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

struct Vec3 {             // z points up
    Fixed x, y, z;
    constexpr Vec3() = default;
    constexpr Vec3(Fixed a, Fixed b, Fixed c) : x(a), y(b), z(c) {}
    constexpr Vec3(Vec2 flat, Fixed up) : x(flat.x), y(flat.y), z(up) {}
    constexpr Vec2 flat() const { return {x, y}; }
    friend constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend constexpr Vec3 operator*(Vec3 a, Fixed s) { return {a.x * s, a.y * s, a.z * s}; }
    constexpr Vec3& operator+=(Vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3& operator-=(Vec3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    friend constexpr bool operator==(Vec3, Vec3) = default;
};
constexpr Fixed dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Fixed length(Vec3 v) { return sqrt(dot(v, v)); }
constexpr Vec3 normalize(Vec3 v) {
    const Fixed l = length(v);
    return l.raw == 0 ? Vec3{0, 0, 1} : Vec3{v.x / l, v.y / l, v.z / l};
}

constexpr Fixed kPi = Fixed::fromRaw(205887), kHalfPi = Fixed::fromRaw(102944);
// Good to about one part in ten thousand between -pi and pi.
constexpr Fixed sin(Fixed a) {
    if (a > kHalfPi) a = kPi - a;
    else if (a < -kHalfPi) a = -kPi - a;
    const Fixed q = a * a;
    return a * (Fixed(1) - q * (Fixed::ratio(1, 6) - q * (Fixed::ratio(1, 120) - q * Fixed::ratio(1, 5040))));
}
constexpr Fixed cos(Fixed a) { return sin(kHalfPi - (a.raw < 0 ? -a : a)); }

// A number from 0 to 1 that always goes with the same seed. The picture uses the same one, so both agree on sizes.
constexpr Fixed chance(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return Fixed::fromRaw((n & 0xFFFFFF) >> 8);
}

struct Rng {  // PCG32
    uint64_t state = 0x853c49e6748fea9bULL;
    explicit Rng(uint64_t seed = 1) { state += seed * 0x9E3779B97F4A7C15ULL; next(); next(); }
    uint32_t next() {
        const uint64_t old = state;
        state = old * 6364136223846793005ULL + 0xda3e39cb94b95bdbULL;
        const auto xs = static_cast<uint32_t>(((old >> 18) ^ old) >> 27);
        const auto rot = static_cast<uint32_t>(old >> 59);
        return (xs >> rot) | (xs << ((32 - rot) & 31));
    }
    int range(int lo, int hi) { return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo + 1)); }
    Fixed unit() { return Fixed::fromRaw(next() & 0xFFFF); }                  // [0, 1)
    Fixed between(Fixed lo, Fixed hi) { return lo + (hi - lo) * unit(); }
};

}  // namespace sim
