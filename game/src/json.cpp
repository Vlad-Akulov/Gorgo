#include "gorgo/game/json.h"

#include <cmath>
#include <cstdlib>
#include <limits>

namespace gorgo::game {

std::optional<bool> Json::as_bool() const {
    if (auto* p = std::get_if<bool>(&v_)) return *p;
    return std::nullopt;
}
std::optional<double> Json::as_number() const {
    if (auto* p = std::get_if<double>(&v_)) return *p;
    return std::nullopt;
}
std::optional<long long> Json::as_int() const {
    auto* p = std::get_if<double>(&v_);
    if (!p || *p != std::floor(*p) || std::fabs(*p) > 9007199254740992.0) return std::nullopt;
    return static_cast<long long>(*p);
}
const std::string* Json::as_string() const { return std::get_if<std::string>(&v_); }
const Json::Array* Json::as_array() const { return std::get_if<Array>(&v_); }
const Json::Object* Json::as_object() const { return std::get_if<Object>(&v_); }

const Json* Json::find(std::string_view key) const {
    const Object* o = as_object();
    if (!o) return nullptr;
    auto it = o->find(key);
    return it == o->end() ? nullptr : &it->second;
}

namespace {

constexpr size_t kMaxInput = 16u << 20;
constexpr int kMaxDepth = 64;

class Parser {
public:
    explicit Parser(std::string_view t) : text_(t) {}

    std::optional<Json> run(std::string* error) {
        std::optional<Json> out = value(0);
        if (out) {
            skip_space();
            if (pos_ != text_.size()) out = fail("unexpected text after the value");
        }
        if (!out && error) *error = "line " + std::to_string(line_) + ": " + message_;
        return out;
    }

private:
    std::nullopt_t fail(const char* what) {
        if (message_.empty()) message_ = what;
        return std::nullopt;
    }

    void skip_space() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == '\n') ++line_;
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
            ++pos_;
        }
    }

    bool eat(char c) {
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool literal(std::string_view word) {
        if (text_.substr(pos_, word.size()) != word) return false;
        pos_ += word.size();
        return true;
    }

    std::optional<Json> value(int depth) {
        if (depth > kMaxDepth) return fail("nesting is too deep");
        skip_space();
        if (pos_ >= text_.size()) return fail("unexpected end of input");
        const char c = text_[pos_];
        if (c == '{') return object(depth);
        if (c == '[') return array(depth);
        if (c == '"') {
            std::string s;
            if (!string(s)) return std::nullopt;
            return Json(std::move(s));
        }
        if (c == 't') return literal("true") ? std::optional<Json>(Json(true)) : fail("bad literal");
        if (c == 'f') return literal("false") ? std::optional<Json>(Json(false)) : fail("bad literal");
        if (c == 'n') return literal("null") ? std::optional<Json>(Json()) : fail("bad literal");
        if (c == '-' || (c >= '0' && c <= '9')) return number();
        return fail("unexpected character");
    }

    std::optional<Json> number() {
        const size_t start = pos_;
        eat('-');
        if (pos_ >= text_.size()) return fail("bad number");
        if (text_[pos_] == '0') {
            ++pos_;
            if (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') return fail("leading zero in number");
        } else if (text_[pos_] >= '1' && text_[pos_] <= '9') {
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        } else {
            return fail("bad number");
        }
        if (eat('.')) {
            const size_t digits = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            if (pos_ == digits) return fail("bad number: no digits after the point");
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            const size_t digits = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            if (pos_ == digits) return fail("bad number: no digits in the exponent");
        }
        const std::string copy(text_.substr(start, pos_ - start));  // strtod needs a terminated string
        const double d = std::strtod(copy.c_str(), nullptr);
        if (!std::isfinite(d)) return fail("number out of range");
        return Json(d);
    }

    static void append_utf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += char(cp);
        } else if (cp < 0x800) {
            out += char(0xC0 | (cp >> 6));
            out += char(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += char(0xE0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
        } else {
            out += char(0xF0 | (cp >> 18));
            out += char(0x80 | ((cp >> 12) & 0x3F));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
        }
    }

    bool hex4(unsigned& out) {
        if (pos_ + 4 > text_.size()) return false;
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[pos_++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') out |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= unsigned(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool string(std::string& out) {
        ++pos_;  // opening quote
        for (;;) {
            if (pos_ >= text_.size()) return fail("unterminated string"), false;
            const unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return fail("control character in string"), false;
            if (c != '\\') {
                out += char(c);
                continue;
            }
            if (pos_ >= text_.size()) return fail("unterminated string"), false;
            const char e = text_[pos_++];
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
                    unsigned cp;
                    if (!hex4(cp)) return fail("bad \\u escape"), false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {  // a surrogate pair is one character
                        unsigned low;
                        if (!literal("\\u") || !hex4(low) || low < 0xDC00 || low > 0xDFFF)
                            return fail("bad surrogate pair"), false;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        return fail("lone surrogate"), false;
                    }
                    append_utf8(out, cp);
                    break;
                }
                default: return fail("bad escape"), false;
            }
        }
    }

    std::optional<Json> array(int depth) {
        ++pos_;
        Json::Array items;
        skip_space();
        if (eat(']')) return Json(std::move(items));
        for (;;) {
            auto v = value(depth + 1);
            if (!v) return std::nullopt;
            items.push_back(std::move(*v));
            skip_space();
            if (eat(',')) continue;
            if (eat(']')) return Json(std::move(items));
            return fail("expected , or ] in array");
        }
    }

    std::optional<Json> object(int depth) {
        ++pos_;
        Json::Object members;
        skip_space();
        if (eat('}')) return Json(std::move(members));
        for (;;) {
            skip_space();
            if (pos_ >= text_.size() || text_[pos_] != '"') return fail("expected a string key");
            std::string key;
            if (!string(key)) return std::nullopt;
            skip_space();
            if (!eat(':')) return fail("expected : after key");
            auto v = value(depth + 1);
            if (!v) return std::nullopt;
            if (!members.emplace(std::move(key), std::move(*v)).second) return fail("duplicate key");
            skip_space();
            if (eat(',')) continue;
            if (eat('}')) return Json(std::move(members));
            return fail("expected , or } in object");
        }
    }

    std::string_view text_;
    size_t pos_ = 0;
    int line_ = 1;
    std::string message_;
};

}  // namespace

std::optional<Json> Json::parse(std::string_view text, std::string* error) {
    if (text.size() > kMaxInput) {
        if (error) *error = "input is larger than 16 MB";
        return std::nullopt;
    }
    return Parser(text).run(error);
}

}  // namespace gorgo::game
