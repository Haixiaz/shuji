#pragma once
// Clean, zero-dependency UTF-8 JSON DOM/Parser/Serializer for ShuJi Native v1.0
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace shuji {

class Json {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json>;

private:
    Type type_ = Type::Null;
    bool b_ = false;
    int64_t i_ = 0;
    double d_ = 0.0;
    std::string s_;
    Array a_;
    Object o_;

public:
    Json() = default;
    Json(std::nullptr_t) : type_(Type::Null) {}
    Json(bool v) : type_(Type::Bool), b_(v) {}
    Json(int v) : type_(Type::Int), i_(v) {}
    Json(int64_t v) : type_(Type::Int), i_(v) {}
    Json(size_t v) : type_(Type::Int), i_(static_cast<int64_t>(v)) {}
    Json(double v) : type_(Type::Double), d_(v) {}
    Json(const char* v) : type_(Type::String), s_(v ? v : "") {}
    Json(std::string v) : type_(Type::String), s_(std::move(v)) {}
    Json(Array v) : type_(Type::Array), a_(std::move(v)) {}
    Json(Object v) : type_(Type::Object), o_(std::move(v)) {}

    static Json array() { return Json(Array{}); }
    static Json object() { return Json(Object{}); }

    Type type() const { return type_; }
    bool is_null() const { return type_ == Type::Null; }
    bool is_bool() const { return type_ == Type::Bool; }
    bool is_number() const { return type_ == Type::Int || type_ == Type::Double; }
    bool is_string() const { return type_ == Type::String; }
    bool is_array() const { return type_ == Type::Array; }
    bool is_object() const { return type_ == Type::Object; }

    bool as_bool(bool def = false) const {
        if (type_ == Type::Bool) return b_;
        if (type_ == Type::Int) return i_ != 0;
        return def;
    }
    int64_t as_int(int64_t def = 0) const {
        if (type_ == Type::Int) return i_;
        if (type_ == Type::Double) return static_cast<int64_t>(d_);
        if (type_ == Type::Bool) return b_ ? 1 : 0;
        if (type_ == Type::String) {
            try { return std::stoll(s_); } catch (...) { return def; }
        }
        return def;
    }
    double as_double(double def = 0.0) const {
        if (type_ == Type::Double) return d_;
        if (type_ == Type::Int) return static_cast<double>(i_);
        if (type_ == Type::String) {
            try { return std::stod(s_); } catch (...) { return def; }
        }
        return def;
    }
    const std::string& as_string() const {
        static const std::string empty;
        return type_ == Type::String ? s_ : empty;
    }
    std::string as_string_or(const std::string& def) const {
        return type_ == Type::String ? s_ : def;
    }
    Array& as_array() {
        if (type_ != Type::Array) { type_ = Type::Array; a_.clear(); }
        return a_;
    }
    const Array& as_array() const {
        static const Array empty;
        return type_ == Type::Array ? a_ : empty;
    }
    Object& as_object() {
        if (type_ != Type::Object) { type_ = Type::Object; o_.clear(); }
        return o_;
    }
    const Object& as_object() const {
        static const Object empty;
        return type_ == Type::Object ? o_ : empty;
    }

    void push_back(Json v) { as_array().push_back(std::move(v)); }

    bool contains(const std::string& k) const {
        return type_ == Type::Object && o_.find(k) != o_.end();
    }
    Json& operator[](const std::string& k) {
        return as_object()[k];
    }
    const Json& at_or_null(const std::string& k) const {
        static const Json nullv;
        if (type_ != Type::Object) return nullv;
        auto it = o_.find(k);
        return it == o_.end() ? nullv : it->second;
    }
    std::string get_str(const std::string& k, const std::string& def = "") const {
        const auto& v = at_or_null(k);
        return v.is_string() ? v.as_string() : def;
    }
    int64_t get_int(const std::string& k, int64_t def = 0) const {
        const auto& v = at_or_null(k);
        return v.is_null() ? def : v.as_int(def);
    }
    double get_double(const std::string& k, double def = 0.0) const {
        const auto& v = at_or_null(k);
        return v.is_null() ? def : v.as_double(def);
    }
    bool get_bool(const std::string& k, bool def = false) const {
        const auto& v = at_or_null(k);
        return v.is_null() ? def : v.as_bool(def);
    }

    static std::string escape_string(const std::string& in) {
        std::string out;
        out.reserve(in.size() + 8);
        out.push_back('"');
        for (unsigned char c : in) {
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    } else {
                        out.push_back(static_cast<char>(c));
                    }
            }
        }
        out.push_back('"');
        return out;
    }

    std::string dump() const {
        switch (type_) {
            case Type::Null:   return "null";
            case Type::Bool:   return b_ ? "true" : "false";
            case Type::Int:    return std::to_string(i_);
            case Type::Double: {
                if (!std::isfinite(d_)) return "0";
                std::ostringstream oss;
                oss << std::setprecision(15) << d_;
                return oss.str();
            }
            case Type::String: return escape_string(s_);
            case Type::Array: {
                std::string out = "[";
                for (size_t i = 0; i < a_.size(); ++i) {
                    if (i) out.push_back(',');
                    out += a_[i].dump();
                }
                out.push_back(']');
                return out;
            }
            case Type::Object: {
                std::string out = "{";
                bool first = true;
                for (const auto& [k, v] : o_) {
                    if (!first) out.push_back(',');
                    first = false;
                    out += escape_string(k);
                    out.push_back(':');
                    out += v.dump();
                }
                out.push_back('}');
                return out;
            }
        }
        return "null";
    }

    static bool parse(const std::string& src, Json& out, std::string* err = nullptr) {
        Parser p(src);
        if (!p.parse_value(out)) {
            if (err) *err = p.error;
            return false;
        }
        p.skip_ws();
        return true;
    }

    static Json parse_or_null(const std::string& src) {
        Json out;
        if (parse(src, out)) return out;
        return Json(nullptr);
    }

private:
    struct Parser {
        const std::string& s;
        size_t pos = 0;
        std::string error;
        explicit Parser(const std::string& str) : s(str) {}

        void skip_ws() {
            while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n'))
                ++pos;
        }
        static void append_utf8(std::string& out, uint32_t cp) {
            if (cp <= 0x7F) {
                out.push_back(static_cast<char>(cp));
            } else if (cp <= 0x7FF) {
                out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            } else if (cp <= 0xFFFF) {
                out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            }
        }
        bool parse_hex4(uint32_t& v) {
            if (pos + 4 > s.size()) return false;
            v = 0;
            for (int i = 0; i < 4; ++i) {
                char c = s[pos++];
                v <<= 4;
                if (c >= '0' && c <= '9') v |= (c - '0');
                else if (c >= 'a' && c <= 'f') v |= (c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') v |= (c - 'A' + 10);
                else return false;
            }
            return true;
        }
        bool parse_string(std::string& out) {
            if (pos >= s.size() || s[pos] != '"') { error = "expected '\"'"; return false; }
            ++pos;
            out.clear();
            while (pos < s.size()) {
                char c = s[pos++];
                if (c == '"') return true;
                if (c == '\\') {
                    if (pos >= s.size()) { error = "unterminated escape"; return false; }
                    char e = s[pos++];
                    switch (e) {
                        case '"': out.push_back('"'); break;
                        case '\\': out.push_back('\\'); break;
                        case '/': out.push_back('/'); break;
                        case 'b': out.push_back('\b'); break;
                        case 'f': out.push_back('\f'); break;
                        case 'n': out.push_back('\n'); break;
                        case 'r': out.push_back('\r'); break;
                        case 't': out.push_back('\t'); break;
                        case 'u': {
                            uint32_t cp = 0;
                            if (!parse_hex4(cp)) { error = "bad \\u escape"; return false; }
                            if (cp >= 0xD800 && cp <= 0xDBFF && pos + 2 <= s.size() && s[pos] == '\\' && s[pos + 1] == 'u') {
                                pos += 2;
                                uint32_t lo = 0;
                                if (!parse_hex4(lo)) { error = "bad surrogate"; return false; }
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                            }
                            append_utf8(out, cp);
                            break;
                        }
                        default: out.push_back(e); break;
                    }
                } else {
                    out.push_back(c);
                }
            }
            error = "unterminated string";
            return false;
        }
        bool parse_value(Json& out) {
            skip_ws();
            if (pos >= s.size()) { error = "unexpected EOF"; return false; }
            char c = s[pos];
            if (c == '"') {
                std::string str;
                if (!parse_string(str)) return false;
                out = Json(std::move(str));
                return true;
            }
            if (c == '{') {
                ++pos;
                Object obj;
                skip_ws();
                if (pos < s.size() && s[pos] == '}') { ++pos; out = Json(std::move(obj)); return true; }
                while (pos < s.size()) {
                    skip_ws();
                    std::string k;
                    if (!parse_string(k)) return false;
                    skip_ws();
                    if (pos >= s.size() || s[pos] != ':') { error = "expected ':'"; return false; }
                    ++pos;
                    Json v;
                    if (!parse_value(v)) return false;
                    obj[std::move(k)] = std::move(v);
                    skip_ws();
                    if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
                    if (pos < s.size() && s[pos] == '}') { ++pos; out = Json(std::move(obj)); return true; }
                    error = "expected ',' or '}'";
                    return false;
                }
                error = "unterminated object";
                return false;
            }
            if (c == '[') {
                ++pos;
                Array arr;
                skip_ws();
                if (pos < s.size() && s[pos] == ']') { ++pos; out = Json(std::move(arr)); return true; }
                while (pos < s.size()) {
                    Json v;
                    if (!parse_value(v)) return false;
                    arr.push_back(std::move(v));
                    skip_ws();
                    if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
                    if (pos < s.size() && s[pos] == ']') { ++pos; out = Json(std::move(arr)); return true; }
                    error = "expected ',' or ']'";
                    return false;
                }
                error = "unterminated array";
                return false;
            }
            if (s.compare(pos, 4, "true") == 0)  { pos += 4; out = Json(true); return true; }
            if (s.compare(pos, 5, "false") == 0) { pos += 5; out = Json(false); return true; }
            if (s.compare(pos, 4, "null") == 0)  { pos += 4; out = Json(nullptr); return true; }
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
                size_t start = pos;
                bool is_float = false;
                if (s[pos] == '-') ++pos;
                while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
                if (pos < s.size() && s[pos] == '.') {
                    is_float = true; ++pos;
                    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
                }
                if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
                    is_float = true; ++pos;
                    if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) ++pos;
                    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
                }
                std::string num = s.substr(start, pos - start);
                try {
                    if (is_float) out = Json(std::stod(num));
                    else out = Json(static_cast<int64_t>(std::stoll(num)));
                    return true;
                } catch (...) {
                    error = "invalid number";
                    return false;
                }
            }
            error = "unexpected char";
            return false;
        }
    };
};

} // namespace shuji
