#include "utils/string_helpers.h"



namespace {

inline bool is_octal_digit(char character) {
    return character >= '0' && character <= '7';
}

inline constexpr std::string_view kQuoteOrBackslash = R"("\)";

} // namespace

namespace utl {


std::optional<std::string> create_unescaped_string(std::string_view sv) {
    std::string buf;
    buf.reserve(sv.size()); // unescaped output is never longer than the input, so this is the only allocation

    while (!sv.empty()) {
        size_t escape_pos = sv.find('\\');
        buf.append(sv.substr(0, escape_pos)); // copy everything up to the first \ char (or the rest of sv if none)

        if (escape_pos == std::string_view::npos) break;

        // R"(hello\\non a newline)" -> R"(nnon a newline)"
        // ^^ we then read first char 'n' and determine course of action
        sv.remove_prefix(escape_pos + 1);

        // checking if the escape is an octal escape
        if (sv.size() >= 3      &&
            is_octal_digit(sv[0]) &&
            is_octal_digit(sv[1]) &&
            is_octal_digit(sv[2])) {

            // calculating the numeric value of an octal escape w char arithmatic
            int byte_value  = (sv[0] - '0') * 64     // c0 * 8^2
                            + (sv[1] - '0') * 8      // c1 * 8^1
                            + (sv[2] - '0');         // c2 * 8^0

            buf.push_back(static_cast<char>(byte_value & 0xFF));   // converted to numeric value so it can be appended as an octal escape byte
            sv.remove_prefix(3); // consume all 3 chars in the octal and read from next
            continue;
        }

        if (sv.empty()) return std::nullopt; // ended on a lone \, malformed

        char unescaped;
        switch (sv.front()) {   // append all other escape types
            case 'n':   unescaped = '\n'; break;
            case 't':   unescaped = '\t'; break;
            case 'r':   unescaped = '\r'; break;
            case 'a':   unescaped = '\a'; break;
            case 'b':   unescaped = '\b'; break;
            case 'f':   unescaped = '\f'; break;
            case 'v':   unescaped = '\v'; break;
            case '\\':  unescaped = '\\'; break;
            case '"':   unescaped = '"';  break;
            default:    return std::nullopt;
        }
        buf.push_back(unescaped);
        sv.remove_prefix(1); // consume the escape identifier char to continue reading rest of string
    }

    return buf; // implicitly moved into the optional, no copy
}

std::optional<std::string> take_quoted_field(std::string_view& sv) {
    if (sv.empty() || sv.front() != '"') return std::nullopt;

    std::optional<std::string> result;

    size_t n = 1;
    bool string_was_escaped = false;
    while (true) {
        n = sv.find_first_of(kQuoteOrBackslash, n);
        if (n == std::string_view::npos) return std::nullopt; // did not find an R(") or R(\)

        if (sv[n] == '"') break; // found an R(") with no preceding R(\) so this is string end
        n += 2; // found an R(\) first, skip it and it's escaped char (in case it is an R("))

        string_was_escaped = true; // additionally update flag so that create_unescaped_string will be called
    }

    std::string_view quoted_field = sv.substr(1, n - 1);


    if (string_was_escaped) {
        result = create_unescaped_string(quoted_field);
    } else {
        result = std::optional<std::string>{std::in_place, quoted_field};
    }
    if (!result) return std::nullopt; // malformed escape, leave sv untouched


    sv.remove_prefix(n + 1); // pop quoted_field and it's terminating R(")
    return result;

}

size_t take_quoted_field_as_size_t(std::string_view &sv) {
    auto quoted_field = take_quoted_field(sv);
    if (!quoted_field) { // nullopt
        return kINVALID_NUMERIC_FIELD;
    }


    std::string_view contents = *quoted_field; // valid std::string - get string view onto the quoted_field
    if (contents.empty()) return kINVALID_NUMERIC_FIELD; // "" is not a number

    size_t num = 0;

    for (auto& c: contents) {
        if (c < '0' || c > '9') { // char in field is NOT an integer
            return kINVALID_NUMERIC_FIELD;
        }

        num = num * 10 + static_cast<size_t>(c - '0');
    }

    return num;
}

} // namespace utl

