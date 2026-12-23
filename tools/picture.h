// A small canvas that can be saved as PNG, for tools that must run without a graphics card.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct Ink { float r = 0, g = 0, b = 0; };
inline Ink mix(Ink a, Ink b, float t) { t = std::clamp(t, 0.0f, 1.0f); return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Ink operator*(Ink a, float k) { return {a.r * k, a.g * k, a.b * k}; }

class Picture {
public:
    Picture(int w, int h) : w_(w), h_(h), px_(static_cast<size_t>(w) * static_cast<size_t>(h)) {}
    int width() const { return w_; }
    int height() const { return h_; }
    void set(int x, int y, Ink c) { if (x >= 0 && y >= 0 && x < w_ && y < h_) px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)] = c; }
    void dot(float x, float y, float r, Ink c) {
        for (int j = static_cast<int>(y - r); j <= static_cast<int>(y + r); ++j)
            for (int i = static_cast<int>(x - r); i <= static_cast<int>(x + r); ++i)
                if ((static_cast<float>(i) - x) * (static_cast<float>(i) - x) + (static_cast<float>(j) - y) * (static_cast<float>(j) - y) <= r * r) set(i, j, c);
    }
    void line(float x0, float y0, float x1, float y1, float r, Ink c) {
        const int n = 1 + static_cast<int>(std::max(std::abs(x1 - x0), std::abs(y1 - y0)));
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            dot(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, c);
        }
    }
    bool save(const std::string& path) const {
        std::vector<uint8_t> raw;                                   // rows of RGB, each after a filter byte
        for (int y = 0; y < h_; ++y) {
            raw.push_back(0);
            for (int x = 0; x < w_; ++x) {
                const Ink& c = px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)];
                for (float v : {c.r, c.g, c.b}) raw.push_back(static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f));
            }
        }
        std::vector<uint8_t> z{0x78, 0x01};                         // stored, not compressed: simple, and good enough for a tool
        uint32_t a = 1, b = 0;
        for (size_t i = 0; i < raw.size(); i += 65535) {
            const auto n = static_cast<uint32_t>(std::min<size_t>(65535, raw.size() - i));
            for (uint32_t v : {uint32_t{i + n >= raw.size()}, n & 255, n >> 8, ~n & 255, (~n >> 8) & 255}) z.push_back(static_cast<uint8_t>(v));
            z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(i), raw.begin() + static_cast<std::ptrdiff_t>(i + n));
        }
        for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
        word(z, b << 16 | a);
        std::vector<uint8_t> out{0x89, 'P', 'N', 'G', 13, 10, 26, 10}, head;
        word(head, static_cast<uint32_t>(w_));
        word(head, static_cast<uint32_t>(h_));
        head.insert(head.end(), {8, 2, 0, 0, 0});
        chunk(out, "IHDR", head);
        chunk(out, "IDAT", z);
        chunk(out, "IEND", {});
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return false;
        const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
        return std::fclose(f) == 0 && ok;
    }

private:
    static void word(std::vector<uint8_t>& to, uint32_t v) { for (int s = 24; s >= 0; s -= 8) to.push_back(static_cast<uint8_t>(v >> s)); }
    static void chunk(std::vector<uint8_t>& to, const char* name, const std::vector<uint8_t>& data) {
        word(to, static_cast<uint32_t>(data.size()));
        const size_t from = to.size();
        to.insert(to.end(), name, name + 4);
        to.insert(to.end(), data.begin(), data.end());
        uint32_t c = ~0u;
        for (size_t i = from; i < to.size(); ++i) {
            c ^= to[i];
            for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
        }
        word(to, ~c);
    }
    int w_, h_;
    std::vector<Ink> px_;
};
