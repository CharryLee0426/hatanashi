#include "Hata/Json.h"
#include <cstdio>
#include <cstdlib>

namespace hata {

const JsonValue* JsonValue::Find(std::string_view key) const {
    for (const auto& member : object) if (member.first == key) return &member.second;
    return nullptr;
}
double JsonValue::Num(std::string_view key, double fallback) const { const JsonValue* v = Find(key); return v && v->kind == Kind::Number ? v->number : fallback; }
std::string JsonValue::Str(std::string_view key, std::string_view fallback) const { const JsonValue* v = Find(key); return v && v->kind == Kind::String ? v->string : std::string(fallback); }
bool JsonValue::Bool(std::string_view key, bool fallback) const { const JsonValue* v = Find(key); return v && v->kind == Kind::Bool ? v->boolean : fallback; }
std::vector<std::string> JsonValue::StrList(std::string_view key) const {
    std::vector<std::string> out;
    if (const JsonValue* v = Find(key)) for (const auto& item : v->array) if (item.kind == Kind::String) out.push_back(item.string);
    return out;
}

namespace {

constexpr int kMaxDepth = 64;

void AppendUtf8(std::string& out, std::uint32_t c) {
    if (c < 0x80) { out += static_cast<char>(c); }
    else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
    else if (c < 0x10000) { out += static_cast<char>(0xE0 | (c >> 12)); out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F)); }
    else { out += static_cast<char>(0xF0 | (c >> 18)); out += static_cast<char>(0x80 | ((c >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F)); }
}

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    Result Run(JsonValue& out) {
        if (text_.substr(0, 3) == "\xEF\xBB\xBF") pos_ = 3;
        if (!Value(out, 0)) return Error();
        Space();
        if (pos_ != text_.size()) { Fail("unexpected text after the document"); return Error(); }
        return {};
    }

private:
    std::string_view text_;
    std::size_t pos_ = 0;
    std::string error_;

    bool Fail(const char* why) { if (error_.empty()) error_ = why; return false; }
    Result Error() const {
        int line = 1, column = 1;
        for (std::size_t i = 0; i < pos_ && i < text_.size(); ++i) { if (text_[i] == '\n') { ++line; column = 1; } else { ++column; } }
        return Result::Fail("line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + error_);
    }
    void Space() { while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\n' || text_[pos_] == '\r')) ++pos_; }
    bool Eat(char c) { if (pos_ < text_.size() && text_[pos_] == c) { ++pos_; return true; } return false; }
    bool Word(std::string_view w) { if (text_.substr(pos_, w.size()) != w) return Fail("unknown literal"); pos_ += w.size(); return true; }

    bool Value(JsonValue& out, int depth) {
        if (depth > kMaxDepth) return Fail("nesting is too deep");
        Space();
        if (pos_ >= text_.size()) return Fail("unexpected end of text");
        switch (text_[pos_]) {
            case '{': return Object(out, depth);
            case '[': return Array(out, depth);
            case '"': out.kind = JsonValue::Kind::String; return String(out.string);
            case 't': out.kind = JsonValue::Kind::Bool; out.boolean = true; return Word("true");
            case 'f': out.kind = JsonValue::Kind::Bool; out.boolean = false; return Word("false");
            case 'n': out.kind = JsonValue::Kind::Null; return Word("null");
            default: return Number(out);
        }
    }
    bool Object(JsonValue& out, int depth) {
        out.kind = JsonValue::Kind::Object; ++pos_; Space();
        if (Eat('}')) return true;
        while (true) {
            Space();
            std::string key;
            if (pos_ >= text_.size() || text_[pos_] != '"') return Fail("expected a member name");
            if (!String(key)) return false;
            if (out.Find(key)) return Fail("duplicate member name");
            Space();
            if (!Eat(':')) return Fail("expected ':'");
            JsonValue child;
            if (!Value(child, depth + 1)) return false;
            out.object.emplace_back(std::move(key), std::move(child));
            Space();
            if (Eat(',')) continue;
            return Eat('}') || Fail("expected ',' or '}'");
        }
    }
    bool Array(JsonValue& out, int depth) {
        out.kind = JsonValue::Kind::Array; ++pos_; Space();
        if (Eat(']')) return true;
        while (true) {
            JsonValue child;
            if (!Value(child, depth + 1)) return false;
            out.array.push_back(std::move(child));
            Space();
            if (Eat(',')) continue;
            return Eat(']') || Fail("expected ',' or ']'");
        }
    }
    bool Hex4(std::uint32_t& out) {
        if (pos_ + 4 > text_.size()) return Fail("incomplete \\u escape");
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[pos_++];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return Fail("invalid \\u escape");
            out = out * 16 + static_cast<std::uint32_t>(d);
        }
        return true;
    }
    bool String(std::string& out) {
        ++pos_; out.clear();
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return Fail("control character in string");
            if (c != '\\') { out += c; continue; }
            if (pos_ >= text_.size()) break;
            switch (text_[pos_++]) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    std::uint32_t code = 0, low = 0;
                    if (!Hex4(code)) return false;
                    if (code >= 0xD800 && code < 0xDC00) {
                        if (!Eat('\\') || !Eat('u') || !Hex4(low) || low < 0xDC00 || low > 0xDFFF) return Fail("invalid surrogate pair");
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    } else if (code >= 0xDC00 && code < 0xE000) { return Fail("invalid surrogate pair"); }
                    AppendUtf8(out, code);
                    break;
                }
                default: return Fail("unknown escape");
            }
        }
        return Fail("unterminated string");
    }
    bool Digits() { const std::size_t start = pos_; while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_; return pos_ > start; }
    bool Number(JsonValue& out) {
        const std::size_t start = pos_;
        Eat('-');
        const std::size_t whole = pos_;
        if (!Digits() || (pos_ - whole > 1 && text_[whole] == '0')) return Fail("invalid value");
        if (Eat('.') && !Digits()) return Fail("invalid number");
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) { ++pos_; if (!Eat('+')) Eat('-'); if (!Digits()) return Fail("invalid number"); }
        out.kind = JsonValue::Kind::Number;
        out.number = std::strtod(std::string(text_.substr(start, pos_ - start)).c_str(), nullptr);
        return std::isfinite(out.number) || Fail("number is out of range");
    }
};

void WriteString(std::string& out, const std::string& s) {
    out += '"';
    for (const char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", static_cast<unsigned>(c)); out += buf; }
                else { out += c; }
        }
    }
    out += '"';
}

void Write(std::string& out, const JsonValue& v, bool pretty, int indent) {
    const auto line = [&](int n) { if (pretty) { out += '\n'; out.append(static_cast<std::size_t>(n) * 2, ' '); } };
    switch (v.kind) {
        case JsonValue::Kind::Null: out += "null"; break;
        case JsonValue::Kind::Bool: out += v.boolean ? "true" : "false"; break;
        case JsonValue::Kind::Number: {
            char buf[40];
            const bool integral = std::fabs(v.number) < 9.0e15 && std::floor(v.number) == v.number;
            std::snprintf(buf, sizeof buf, integral ? "%.0f" : "%.17g", v.number);
            out += buf; break;
        }
        case JsonValue::Kind::String: WriteString(out, v.string); break;
        case JsonValue::Kind::Array:
            out += '[';
            for (std::size_t i = 0; i < v.array.size(); ++i) { if (i) out += ','; line(indent + 1); Write(out, v.array[i], pretty, indent + 1); }
            if (!v.array.empty()) line(indent);
            out += ']'; break;
        case JsonValue::Kind::Object:
            out += '{';
            for (std::size_t i = 0; i < v.object.size(); ++i) { if (i) out += ','; line(indent + 1); WriteString(out, v.object[i].first); out += pretty ? ": " : ":"; Write(out, v.object[i].second, pretty, indent + 1); }
            if (!v.object.empty()) line(indent);
            out += '}'; break;
    }
}

}  // namespace

Result ParseJson(std::string_view text, JsonValue& out) { JsonValue parsed; Result r = Parser(text).Run(parsed); if (r.ok) out = std::move(parsed); return r; }
std::string WriteJson(const JsonValue& value, bool pretty) { std::string out; Write(out, value, pretty, 0); return out; }

}  // namespace hata
