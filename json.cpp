#include "scan.hpp"
#include <cstdint>

namespace json {
namespace {
bool digit(char c) { return c >= '0' && c <= '9'; }

void append_utf8(std::string& out, unsigned cp) {
    if (cp < 0x80) { out += static_cast<char>(cp); return; }
    int shift = cp < 0x800 ? 6 : cp < 0x10000 ? 12 : 18;
    unsigned lead = shift == 6 ? 0xc0 : shift == 12 ? 0xe0 : 0xf0;
    out += static_cast<char>(lead | (cp >> shift));
    while (shift) {
        shift -= 6;
        out += static_cast<char>(0x80 | ((cp >> shift) & 63));
    }
}

class Parser {
    std::string_view s;
    std::vector<std::size_t> marks;
    std::size_t pos{}, mark{};
    char peek() const { return pos < s.size() ? s[pos] : '\0'; }
    [[noreturn]] void fail(const char* why) const { throw Error(pos, why); }
    void space() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r') ++pos;
    }
    bool consume(char c) {
        if (mark == marks.size() || marks[mark] != pos || peek() != c) return false;
        ++pos; ++mark;
        return true;
    }
    unsigned hex4(std::size_t end) {
        unsigned cp = 0;
        for (int i = 0; i < 4; ++i) {
            char c = peek();
            if (pos == end) fail("incomplete Unicode escape");
            unsigned n;
            if (digit(c)) n = c - '0';
            else if (c >= 'a' && c <= 'f') n = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') n = c - 'A' + 10;
            else fail("expected hex digit");
            cp = cp * 16 + n;
            ++pos;
        }
        return cp;
    }
    void escape(std::string& out, std::size_t end) {
        if (pos >= end) fail("incomplete escape");
        switch (s[pos++]) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
            unsigned cp = hex4(end);
            if (cp >= 0xd800 && cp <= 0xdbff) {
                if (end - pos < 2 || s.substr(pos, 2) != "\\u") fail("expected low surrogate");
                pos += 2;
                unsigned low = hex4(end);
                if (low < 0xdc00 || low > 0xdfff) fail("invalid low surrogate");
                cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
            } else if (cp >= 0xdc00 && cp <= 0xdfff) fail("unpaired low surrogate");
            append_utf8(out, cp);
            break;
        }
        default: throw Error(pos - 1, "invalid string escape");
        }
    }
    void raw_utf8(std::string& out, std::size_t end) {
        auto start = pos;
        unsigned lead = static_cast<unsigned char>(s[pos++]);
        if (lead < 0xc2 || lead > 0xf4) throw Error(start, "invalid UTF-8 lead byte");
        int count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        unsigned cp = lead & (0x7f >> (count + 1));
        for (int i = 0; i < count; ++i) {
            if (pos == end || (static_cast<unsigned char>(s[pos]) & 0xc0) != 0x80)
                fail("invalid UTF-8 continuation");
            cp = (cp << 6) | (static_cast<unsigned char>(s[pos++]) & 63);
        }
        if ((count == 2 && cp < 0x800) || (count == 3 && cp < 0x10000) ||
            (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff)
            throw Error(start, "invalid Unicode scalar");
        out.append(s.substr(start, pos - start));
    }
    std::string string() {
        if (!consume('"')) fail("expected string");
        if (mark == marks.size()) throw Error(s.size(), "unterminated string");
        const auto end = marks[mark];
        std::string out;
        while (pos < end) {
            auto c = static_cast<unsigned char>(peek());
            if (c < 32) fail("control byte in string");
            if (c >= 128) raw_utf8(out, end);
            else if (s[pos++] == '\\') escape(out, end);
            else out += static_cast<char>(c);
        }
        if (!consume('"')) fail("expected closing quote");
        return out;
    }
    void digits() {
        if (!digit(peek())) fail("expected digit");
        do { ++pos; } while (digit(peek()));
    }
    Value number() {
        auto begin = pos;
        if (peek() == '-') ++pos;
        if (peek() == '0') ++pos;
        else digits();
        if (peek() == '.') { ++pos; digits(); }
        if (peek() == 'e' || peek() == 'E') {
            ++pos;
            if (peek() == '+' || peek() == '-') ++pos;
            digits();
        }
        return {Number{std::string(s.substr(begin, pos - begin))}};
    }
    Value value(unsigned depth) {
        space();
        if (peek() == '[' || peek() == '{') {
            if (depth == 256) fail("nesting exceeds 256 containers");
            if (consume('[')) {
                Value::Array a;
                space();
                if (!consume(']')) {
                    do { a.push_back(value(depth + 1)); space(); } while (consume(','));
                    if (!consume(']')) fail("expected ',' or ']'");
                }
                return {std::move(a)};
            }
            if (!consume('{')) fail("expected object");
            Value::Object o;
            space();
            if (!consume('}')) {
                do {
                    space(); auto key = string(); space();
                    if (!consume(':')) fail("expected ':'");
                    o.emplace_back(std::move(key), value(depth + 1)); space();
                } while (consume(','));
                if (!consume('}')) fail("expected ',' or '}'");
            }
            return {std::move(o)};
        }
        if (peek() == '"') return {string()};
        if (digit(peek()) || peek() == '-') return number();
        if (s.substr(pos, 4) == "null") { pos += 4; return {nullptr}; }
        if (s.substr(pos, 4) == "true") { pos += 4; return {true}; }
        if (s.substr(pos, 5) == "false") { pos += 5; return {false}; }
        fail("expected JSON value");
    }
public:
    Parser(std::string_view input, Scanner scanner) : s(input), marks(detail::index(s, scanner)) {}
    Value document() {
        Value root = value(0); space();
        if (pos != s.size()) fail("unexpected trailing input");
        return root;
    }
};

void quote(std::string& out, std::string_view s) {
    constexpr char hex[] = "0123456789abcdef";
    out += '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += static_cast<char>(c);
    }
    out += '"';
}
void write(std::string& out, const Value& v) {
    if (std::holds_alternative<std::nullptr_t>(v.data)) out += "null";
    else if (auto b = std::get_if<bool>(&v.data)) out += *b ? "true" : "false";
    else if (auto n = std::get_if<Number>(&v.data)) out += n->spelling;
    else if (auto s = std::get_if<std::string>(&v.data)) quote(out, *s);
    else if (auto a = std::get_if<Value::Array>(&v.data)) {
        out += '[';
        for (auto& x : *a) { if (&x != &a->front()) out += ','; write(out, x); }
        out += ']';
    } else {
        auto& o = std::get<Value::Object>(v.data);
        out += '{';
        for (auto& kv : o) {
            if (&kv != &o.front()) out += ',';
            quote(out, kv.first); out += ':'; write(out, kv.second);
        }
        out += '}';
    }
}
}
Value parse(std::string_view input, Scanner scanner) { return Parser(input, scanner).document(); }
std::string stringify(const Value& value) { std::string out; write(out, value); return out; }
}
