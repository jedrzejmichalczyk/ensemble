// What a file says about itself: for every struct the names and shapes of its fields, for every enum the names of its values. The names
// are those in the code; the compiler tells them. It is a plain text at the beginning of the file:
//
//   Job unit e1Type; tech e1Tech; ticks i4
//   = Type None Gatherer Hunter Deer ...
//
// A shape is   i4 u2 b1    a number, and how many bytes it has
//              e1Type;     one of an enum
//              $           words
//              sJob;       a struct
//              *X ?X #3:X  a list of X, perhaps an X, three X
//              @Tech;17:X  17 X, one for each value of an enum
//              !X          a struct that begins with its type, or a single 0 where there is none
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sim {

namespace detail {
constexpr std::string_view between(std::string_view s, std::string_view from, std::string_view to) {
    const size_t a = s.find(from) + from.size();
    return s.substr(a, s.find_first_of(to, a) - a);
}
#if defined(_MSC_VER) && !defined(__clang__)
constexpr std::string_view inside(std::string_view s, std::string_view from) {
    const size_t a = s.find(from) + from.size();
    return s.substr(a, s.rfind(">(void)") - a);
}
template <class T> constexpr std::string_view typeText() { return inside(__FUNCSIG__, "typeText<"); }
template <auto V> constexpr std::string_view valueText() { return inside(__FUNCSIG__, "valueText<"); }
#else
template <class T> constexpr std::string_view typeText() { return between(__PRETTY_FUNCTION__, "T = ", ";]"); }
template <auto V> constexpr std::string_view valueText() { return between(__PRETTY_FUNCTION__, "V = ", ";]"); }
#endif
constexpr std::string_view plainType(std::string_view s) {
    for (const std::string_view word : {"struct ", "enum ", "class ", "sim::"}) if (s.starts_with(word)) s.remove_prefix(word.size());
    return s;
}
constexpr std::string_view plainValue(std::string_view s) {      // empty: there is no such value
    if (s.find('(') != s.npos || (s[0] >= '0' && s[0] <= '9')) return {};
    const size_t cut = s.rfind(':');
    return cut == s.npos ? s : s.substr(cut + 1);
}
template <class E, size_t... I> constexpr auto valueNames(std::index_sequence<I...>) {
    return std::array<std::string_view, sizeof...(I)>{plainValue(valueText<static_cast<E>(I)>())...};
}
}  // namespace detail

template <class T> inline constexpr std::string_view kTypeName = detail::plainType(detail::typeText<T>());
constexpr size_t kMostValues = 100;     // an enum that is saved may have
template <class E> inline constexpr auto kValueNames = detail::valueNames<E>(std::make_index_sequence<kMostValues>());

struct Shapes {
    struct Field { std::string name, shape; };
    struct Record { std::string name; std::vector<Field> fields; };
    struct Enum { std::string name; std::vector<std::string> values; };
    std::vector<Record> records;
    std::vector<Enum> enums;

    std::string text() const;
    static std::optional<Shapes> parse(std::string_view text);
};

// "e.pos, players_, by<Tech>(p.tech)" -> pos, players, tech
std::vector<std::string> fieldNames(std::string_view code);

extern const char* const kShapes28;     // of the last saved games that did not say it themselves

}  // namespace sim
