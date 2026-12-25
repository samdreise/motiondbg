#include "mdbg/utils/string_helpers.h"
#include "mdbg/format/error/error.h"


namespace {

inline bool is_octal_digit(char character) {
    return character >= '0' && character <= '7';
}

} // namespace

namespace utl {

Result<std::string> create_unescaped_string(std::string_view sv) {
    std::string buf;
    buf.reserve(sv.size());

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

        if (sv.empty()) return fail(ErrorKind::ReadBadField, "Attempted to convert a string ending on a lone \\: {}", sv); // ended on a lone \, malformed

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
            default:    return fail(ErrorKind::ReadBadField, "Unknown escape sequence '{}', could not unescape string: {}", sv.front(), sv);
        }
        buf.push_back(unescaped);
        sv.remove_prefix(1); // consume the escape identifier char to continue reading rest of string
    }

    return buf;
}


Result<size_t> string_view_to_size_t(const std::string_view& sv) {
    if (sv.empty()) return fail(ErrorKind::UnexpectedValueField, "Attempted to convert empty field to size_t");

    std::string_view::const_iterator it = sv.begin();
    size_t num = 0;
    while (it != sv.end()) {
        if (*it >= '0' && *it <= '9') {
            num = (num * 10) + static_cast<size_t>(*it - '0');
            it++;
        }
        else
        {
            return fail(ErrorKind::ReadBadField, "Non-numeric char '{}' in field: {}", *it, sv);
        }
    }
    return num;
}
} // namespace utl

