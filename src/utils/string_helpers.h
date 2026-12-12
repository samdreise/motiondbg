#pragma once

#include "shared/error.h"
#include <optional>
#include <string>
#include <string_view>
#include <cassert>
#include <charconv>

namespace utl {

/*
 * @brief - pass in a string_view to decode one level of MI c-string
 * escaping
 *
 *
 * @usage - pass in a string_view of a record which has it's front and
 * back R(") removed - the string literal "Hello, world!\n" is returned
 * by gdb's mi3 interpreter as
 *
 * "\"Hello, world!\\n\""
 *
 * to unescape this string, pass it in as:
 *
 * \"Hello, world!\\n\"     <- front and back " are removed
 *
 * "Hello, world!\n" will then be returned
 *
 * generally, this function is solely called on an already extracted C-String as it
 * handles popping the "" of the front and back
*/
Result<std::string> create_unescaped_string(std::string_view sv);

/**
* @brief - pass in a string_view of a numeric field to have it converted to a
* size_t. Checks for non numeric digits in field and fails if one is read.
*/
Result<size_t> string_view_to_size_t(const std::string_view& sv);

inline bool consume_char(std::string_view& sv, const char c) { // peaks front char and consumes it
    if (!sv.empty() && sv.starts_with(c)) { sv.remove_prefix(1); return true; }
    return false;
}

inline bool consume_key(std::string_view& sv, const std::string_view key) {
    if (sv.starts_with(key)) {
        sv.remove_prefix(key.size());
        return true;
    }
    return false;

}

inline bool find_and_consume_char(std::string_view& sv, const char c) {
    size_t n = sv.find(c);
    if (n != std::string_view::npos) {
        sv.remove_prefix(n + 1);
        return true;
    }
    return false;
}

inline bool peek_next_char(std::string_view& sv, const char c) {
    return sv.front() == c;
}

inline bool peek_next_char(std::string_view& sv, const std::string_view chars) {
    for (const char c : chars) {
        if (sv.front() == c) return true;
    }

    return false;
}

} // namespace utl
