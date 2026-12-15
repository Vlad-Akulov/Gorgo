// A small strict JSON reader, for map files and configuration.
//
// Strict means: standard JSON only (no comments, no trailing commas, no
// duplicate keys, no leading zeros), nesting limited to 64 levels, input
// limited to 16 MB. Bad input produces an error message with a line number,
// never a crash. Numbers are doubles.
#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace gorgo::game {

class Json {
public:
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json, std::less<>>;

    Json() = default;
    explicit Json(bool v) : v_(v) {}
    explicit Json(double v) : v_(v) {}
    explicit Json(std::string v) : v_(std::move(v)) {}
    explicit Json(Array v) : v_(std::move(v)) {}
    explicit Json(Object v) : v_(std::move(v)) {}

    bool is_null() const { return std::holds_alternative<std::monostate>(v_); }
    bool is_bool() const { return std::holds_alternative<bool>(v_); }
    bool is_number() const { return std::holds_alternative<double>(v_); }
    bool is_string() const { return std::holds_alternative<std::string>(v_); }
    bool is_array() const { return std::holds_alternative<Array>(v_); }
    bool is_object() const { return std::holds_alternative<Object>(v_); }

    // Typed access. These return nullptr / nullopt if the type is different,
    // so callers check what they got instead of crashing on a wrong file.
    std::optional<bool> as_bool() const;
    std::optional<double> as_number() const;
    // A number that is a whole number within the range of int64.
    std::optional<long long> as_int() const;
    const std::string* as_string() const;
    const Array* as_array() const;
    const Object* as_object() const;

    // Member of an object, or nullptr.
    const Json* find(std::string_view key) const;

    // Parses `text`. On failure returns nullopt and sets `error`.
    static std::optional<Json> parse(std::string_view text, std::string* error = nullptr);

private:
    std::variant<std::monostate, bool, double, std::string, Array, Object> v_;
};

}  // namespace gorgo::game
