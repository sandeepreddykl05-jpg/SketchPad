#include "sketchpad/Json.hpp"

#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace sketchpad {

// ---- value construction / access ------------------------------------------------
JsonValue JsonValue::boolean(bool b) { JsonValue v; v.type_ = Type::Bool; v.bool_ = b; return v; }
JsonValue JsonValue::number(double d) { JsonValue v; v.type_ = Type::Number; v.number_ = d; return v; }
JsonValue JsonValue::string(std::string s) { JsonValue v; v.type_ = Type::String; v.string_ = std::move(s); return v; }
JsonValue JsonValue::array(Array a) { JsonValue v; v.type_ = Type::Array; v.array_ = std::move(a); return v; }
JsonValue JsonValue::object(Object o) { JsonValue v; v.type_ = Type::Object; v.object_ = std::move(o); return v; }

bool JsonValue::asBool() const {
    if (type_ != Type::Bool) throw JsonError("expected boolean");
    return bool_;
}
double JsonValue::asNumber() const {
    if (type_ != Type::Number) throw JsonError("expected number");
    return number_;
}
const std::string& JsonValue::asString() const {
    if (type_ != Type::String) throw JsonError("expected string");
    return string_;
}
const JsonValue::Array& JsonValue::asArray() const {
    if (type_ != Type::Array) throw JsonError("expected array");
    return array_;
}
const JsonValue::Object& JsonValue::asObject() const {
    if (type_ != Type::Object) throw JsonError("expected object");
    return object_;
}
const JsonValue* JsonValue::get(const std::string& key) const {
    for (const auto& kv : asObject())
        if (kv.first == key) return &kv.second;
    return nullptr;
}
const JsonValue& JsonValue::at(const std::string& key) const {
    const JsonValue* v = get(key);
    if (!v) throw JsonError("missing key \"" + key + "\"");
    return *v;
}

// ---- writer ---------------------------------------------------------------------
namespace {

void writeString(std::ostream& os, const std::string& s) {
    os << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) os << "\\u" << std::hex << std::setw(4) << std::setfill('0') << int(c) << std::dec << std::setfill(' ');
                else os << static_cast<char>(c);
        }
    }
    os << '"';
}

void write(std::ostream& os, const JsonValue& v) {
    switch (v.type()) {
        case JsonValue::Type::Null: os << "null"; break;
        case JsonValue::Type::Bool: os << (v.asBool() ? "true" : "false"); break;
        case JsonValue::Type::Number:
            if (!std::isfinite(v.asNumber())) throw JsonError("cannot serialize NaN or Infinity");
            os << v.asNumber();  // stream is configured by dump(): classic locale, precision 17
            break;
        case JsonValue::Type::String: writeString(os, v.asString()); break;
        case JsonValue::Type::Array: {
            os << '[';
            bool first = true;
            for (const auto& e : v.asArray()) { if (!first) os << ','; first = false; write(os, e); }
            os << ']';
            break;
        }
        case JsonValue::Type::Object: {
            os << '{';
            bool first = true;
            for (const auto& kv : v.asObject()) {
                if (!first) os << ',';
                first = false;
                writeString(os, kv.first);
                os << ':';
                write(os, kv.second);
            }
            os << '}';
            break;
        }
    }
}

// ---- parser ---------------------------------------------------------------------
class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}

    JsonValue parseDocument() {
        JsonValue v = parseValue(0);
        skipWs();
        if (i_ != s_.size()) fail("unexpected trailing characters");
        return v;
    }

private:
    static constexpr int kMaxDepth = 256;
    const std::string& s_;
    std::size_t i_ = 0;

    [[noreturn]] void fail(const std::string& msg) const {
        throw JsonError(msg + " at offset " + std::to_string(i_));
    }
    void skipWs() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\n' || s_[i_] == '\r')) ++i_;
    }
    char peek() const { return i_ < s_.size() ? s_[i_] : '\0'; }
    void expect(char c) {
        if (peek() != c) fail(std::string("expected '") + c + "'");
        ++i_;
    }
    bool consumeWord(const char* w) {
        const std::string word(w);
        if (s_.compare(i_, word.size(), word) == 0) { i_ += word.size(); return true; }
        return false;
    }

    JsonValue parseValue(int depth) {
        if (depth > kMaxDepth) fail("nesting too deep");
        skipWs();
        if (i_ >= s_.size()) fail("unexpected end of input");
        const char c = s_[i_];
        if (c == '{') return parseObject(depth);
        if (c == '[') return parseArray(depth);
        if (c == '"') return JsonValue::string(parseString());
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        if (consumeWord("true")) return JsonValue::boolean(true);
        if (consumeWord("false")) return JsonValue::boolean(false);
        if (consumeWord("null")) return JsonValue();
        fail("unexpected character");
    }

    JsonValue parseObject(int depth) {
        expect('{');
        JsonValue::Object members;
        skipWs();
        if (peek() == '}') { ++i_; return JsonValue::object(std::move(members)); }
        for (;;) {
            skipWs();
            if (peek() != '"') fail("expected string key");
            std::string key = parseString();
            skipWs();
            expect(':');
            members.emplace_back(std::move(key), parseValue(depth + 1));
            skipWs();
            if (peek() == ',') { ++i_; continue; }
            expect('}');
            return JsonValue::object(std::move(members));
        }
    }

    JsonValue parseArray(int depth) {
        expect('[');
        JsonValue::Array items;
        skipWs();
        if (peek() == ']') { ++i_; return JsonValue::array(std::move(items)); }
        for (;;) {
            items.push_back(parseValue(depth + 1));
            skipWs();
            if (peek() == ',') { ++i_; continue; }
            expect(']');
            return JsonValue::array(std::move(items));
        }
    }

    unsigned parseHex4() {
        if (i_ + 4 > s_.size()) fail("truncated \\u escape");
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) {
            const char h = s_[i_++];
            v <<= 4;
            if (h >= '0' && h <= '9') v |= static_cast<unsigned>(h - '0');
            else if (h >= 'a' && h <= 'f') v |= static_cast<unsigned>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') v |= static_cast<unsigned>(h - 'A' + 10);
            else fail("bad hex digit in \\u escape");
        }
        return v;
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::string parseString() {
        expect('"');
        std::string out;
        for (;;) {
            if (i_ >= s_.size()) fail("unterminated string");
            const char c = s_[i_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in string");
            if (c != '\\') { out += c; continue; }
            if (i_ >= s_.size()) fail("unterminated escape");
            const char e = s_[i_++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned cp = parseHex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF) {  // surrogate pair
                        if (!consumeWord("\\u")) fail("lone high surrogate");
                        const unsigned lo = parseHex4();
                        if (lo < 0xDC00 || lo > 0xDFFF) fail("invalid low surrogate");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        fail("lone low surrogate");
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: fail("invalid escape");
            }
        }
    }

    JsonValue parseNumber() {
        const std::size_t start = i_;
        if (peek() == '-') ++i_;
        auto digits = [&] {
            const std::size_t b = i_;
            while (peek() >= '0' && peek() <= '9') ++i_;
            if (i_ == b) fail("expected digit");
        };
        digits();
        if (peek() == '.') { ++i_; digits(); }
        if (peek() == 'e' || peek() == 'E') {
            ++i_;
            if (peek() == '+' || peek() == '-') ++i_;
            digits();
        }
        std::istringstream in(s_.substr(start, i_ - start));
        in.imbue(std::locale::classic());  // never depend on the user's decimal separator
        double d = 0.0;
        in >> d;
        if (in.fail() || !std::isfinite(d)) fail("number out of range");
        return JsonValue::number(d);
    }
};

}  // namespace

JsonValue JsonValue::parse(const std::string& text) { return Parser(text).parseDocument(); }

std::string JsonValue::dump() const {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(17);
    write(os, *this);
    return os.str();
}

}  // namespace sketchpad
