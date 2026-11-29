#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace runtime::json
{
/** @brief One parsed JSON value. Objects keep their keys in `keys` and their values in `values`, in file order. */
struct Value
{
    enum class Kind
    {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object,
    };

    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<std::string> keys;
    std::vector<Value> values; // Array items, or the values of an object.

    /** @brief The member of an object with that name, or nullptr when this is not an object or has no such key. */
    const Value* Find(std::string_view key) const;
};

/**
 * @brief Parses strict JSON (no comments, no trailing commas, nothing after the value).
 * @param[out] error Why the parse failed, with the byte offset; untouched on success.
 * @return The value, or std::nullopt on a syntax error or when nesting exceeds 64 levels.
 */
std::optional<Value> Parse(std::string_view text, std::string& error);
} // namespace runtime::json
