#include "sim/archive.h"
#include <cctype>
#include <charconv>
#include <sstream>

namespace sim {

std::vector<std::string> fieldNames(std::string_view code) {
    std::vector<std::string> out;
    const auto letter = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    while (!code.empty()) {
        const size_t cut = std::min(code.find(','), code.size());
        std::string_view one = code.substr(0, cut);
        code.remove_prefix(std::min(cut + 1, code.size()));
        while (!one.empty() && (!letter(one.back()) || one.back() == '_')) one.remove_suffix(1);
        size_t from = one.size();
        while (from && letter(one[from - 1])) --from;
        out.emplace_back(one.substr(from));
    }
    return out;
}

// --- the text at the beginning

std::string Shapes::text() const {
    std::string s;
    for (const Record& r : records) {
        s += r.name;
        for (const Field& f : r.fields) s += ' ' + f.name + ' ' + f.shape;
        s += '\n';
    }
    for (const Enum& e : enums) {
        s += "= " + e.name;
        for (const std::string& v : e.values) s += ' ' + v;
        s += '\n';
    }
    return s;
}

std::optional<Shapes> Shapes::parse(std::string_view text) {
    Shapes out;
    std::istringstream lines{std::string(text)};
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        std::string name, value;
        if (!(words >> name)) continue;
        if (name == "=") {
            if (!(words >> name)) return {};
            Enum e{name, {}};
            while (words >> value) e.values.push_back(value);
            out.enums.push_back(std::move(e));
        } else {
            Record r{name, {}};
            for (std::string shape; words >> value;) {
                if (!(words >> shape)) return {};
                r.fields.push_back({value, shape});
            }
            out.records.push_back(std::move(r));
        }
    }
    return out;
}

// --- reading what may have been written by an older game

Reader::Reader(std::span<const uint8_t> bytes, const Shapes& shapes, std::span<const Renamed> renamed) : bytes_(bytes), renamed_(renamed) {
    enums_ = shapes.enums;
    for (Shapes::Enum& e : enums_) e.name = today({}, e.name);
    values_.resize(enums_.size());
    for (const Shapes::Record& r : shapes.records) records_.push_back({std::string(today({}, r.name)), {}, {}});
    for (size_t i = 0; i < records_.size(); ++i)
        for (const Shapes::Field& f : shapes.records[i].fields) {
            std::string_view shape = f.shape;
            records_[i].was.push_back(f.name);
            records_[i].of.push_back(compile(shape));
            ok &= shape.empty();
        }
    for (size_t i = 0; i < records_.size(); ++i) nodes_.push_back({.kind = 's', .ref = static_cast<int>(i)});       // for begin()
    if (nodes_.empty()) ok = false;
}

std::string_view Reader::today(std::string_view of, std::string_view was) const {
    for (const Renamed& r : renamed_) if (r.of == of && r.was == was) return r.is;
    return was;
}

int Reader::named(std::string_view record) const {
    for (size_t i = 0; i < records_.size(); ++i) if (records_[i].name == record) return static_cast<int>(nodes_.size() - records_.size() + i);
    return -1;
}

std::vector<int> Reader::match(const std::vector<std::string>& then, std::string_view of, const std::vector<std::string_view>& now) const {
    std::vector<int> to;
    for (const std::string& was : then) {
        const auto it = std::find(now.begin(), now.end(), today(of, was));
        to.push_back(it == now.end() ? -1 : static_cast<int>(it - now.begin()));
    }
    return to;
}

int Reader::compile(std::string_view& s) {
    if (s.empty()) { ok = false; return 0; }
    Node n{.kind = s[0]};
    s.remove_prefix(1);
    const auto word = [&] {
        const size_t cut = std::min(s.find(';'), s.size());
        const std::string name(today({}, s.substr(0, cut)));
        s.remove_prefix(std::min(cut + 1, s.size()));
        return name;
    };
    const auto find = [&](const auto& all) {
        const std::string name = word();
        const auto it = std::find_if(all.begin(), all.end(), [&](const auto& x) { return x.name == name; });
        return it == all.end() ? -1 : static_cast<int>(it - all.begin());
    };
    const auto number = [&] {
        uint32_t v = 0;
        const auto end = std::from_chars(s.data(), s.data() + s.size(), v);
        s.remove_prefix(std::min(static_cast<size_t>(end.ptr - s.data()) + 1, s.size()));       // and the colon
        return v;
    };
    switch (n.kind) {
        case 'i': case 'u': case 'b': case 'e':
            n.width = s.empty() ? 0 : s[0] - '0';
            if (n.width != 1 && n.width != 2 && n.width != 4 && n.width != 8) { ok = false; return 0; }
            s.remove_prefix(1);
            if (n.kind == 'e') { n.ref = find(enums_); ok &= n.ref >= 0; }
            break;
        case '$': break;
        case 's': n.ref = find(records_); break;        // may be missing, if there was none of it
        case '@': n.ref = find(enums_); ok &= n.ref >= 0; n.count = number(); n.of = compile(s); break;
        case '#': n.count = number(); n.of = compile(s); break;
        case '*': case '?': case '!': n.of = compile(s); break;
        default: ok = false; break;
    }
    nodes_.push_back(n);
    return static_cast<int>(nodes_.size()) - 1;
}

uint64_t Reader::raw(int width) {
    if (bytes_.size() - at_ < static_cast<size_t>(width)) { ok = false; at_ = bytes_.size(); return 0; }
    uint64_t u = 0;
    for (int i = 0; i < width; ++i) u |= uint64_t{bytes_[at_++]} << (8 * i);
    return u;
}

bool Reader::flag() { return raw(1) != 0; }

uint32_t Reader::count() {
    const auto n = static_cast<uint32_t>(raw(4));
    if (n <= bytes_.size() - at_) return n;             // whatever it is, each takes at least a byte
    ok = false;
    return 0;
}

int Reader::occupied(int node) {
    const Node n = nodes_[static_cast<size_t>(node)];
    if (n.kind != '!') return node;
    if (at_ < bytes_.size() && bytes_[at_]) return n.of;
    raw(1);
    return -1;
}

void Reader::words(std::string& v) {
    if (!expects('$')) return;
    const uint32_t n = count();
    v.assign(bytes_.begin() + static_cast<std::ptrdiff_t>(at_), bytes_.begin() + static_cast<std::ptrdiff_t>(at_ + n));
    at_ += n;
}

void Reader::skip(int node, int deep) {
    if (!ok) return;
    if (deep > 40) { ok = false; return; }              // a struct in itself
    const Node n = nodes_[static_cast<size_t>(node)];
    switch (n.kind) {
        case 'i': case 'u': case 'b': case 'e': raw(n.width); break;
        case '$': at_ += count(); break;
        case '?': if (flag()) skip(n.of, deep + 1); break;
        case '!': if (const int thing = occupied(node); thing >= 0) skip(thing, deep + 1); break;
        case '*': for (uint32_t left = count(); left && ok; --left) skip(n.of, deep + 1); break;
        case '#': case '@': for (uint32_t i = 0; i < n.count && ok; ++i) skip(n.of, deep + 1); break;
        case 's':
            if (n.ref < 0) { ok = false; break; }
            for (const int of : records_[static_cast<size_t>(n.ref)].of) skip(of, deep + 1);
            break;
        default: ok = false; break;
    }
}

// --- whole files

std::vector<uint8_t> sealed(uint32_t magic, const Writer& w) {
    Writer out;
    std::string names = w.shapes.text();
    uint32_t container = 1;
    io(out, magic), io(out, container), io(out, names);
    out.bytes.insert(out.bytes.end(), w.bytes.begin(), w.bytes.end());
    uint64_t sum = hash(out.bytes);
    io(out, sum);
    return std::move(out.bytes);
}

std::optional<Opened> opened(uint32_t magic, std::span<const uint8_t> bytes) {
    const auto number = [&](size_t at, size_t width) { uint64_t u = 0; for (size_t i = 0; i < width; ++i) u |= uint64_t{bytes[at + i]} << (8 * i); return u; };
    if (bytes.size() < 20 || number(0, 4) != magic || number(4, 4) != 1) return {};
    const size_t end = bytes.size() - 8, length = number(8, 4);
    if (length > end - 12 || number(end, 8) != hash(bytes.first(end))) return {};
    std::optional<Shapes> shapes = Shapes::parse({reinterpret_cast<const char*>(bytes.data()) + 12, length});
    if (!shapes) return {};
    return Opened{std::move(*shapes), bytes.subspan(12 + length, end - 12 - length)};
}

}  // namespace sim
