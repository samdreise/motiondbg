#pragma once

#include <algorithm>
#include <format>
#include <ostream>
#include <print>
#include <string>
#include <string_view>
#include <utility>


namespace ansi {

inline bool enabled = true;

constexpr std::string_view reset = "\033[0m";
constexpr std::string_view colour_off = "\033[39m";

constexpr std::string_view bold = "\033[1m";
constexpr std::string_view dim = "\033[2m";
constexpr std::string_view italic = "\033[3m";
constexpr std::string_view underline = "\033[4m";

constexpr std::string_view red = "\033[31m";
constexpr std::string_view green = "\033[32m";
constexpr std::string_view yellow = "\033[33m";
constexpr std::string_view blue = "\033[34m";
constexpr std::string_view magenta = "\033[35m";
constexpr std::string_view cyan = "\033[36m";
constexpr std::string_view white = "\033[37m";

constexpr std::string_view bright_red = "\033[91m";
constexpr std::string_view bright_green = "\033[92m";
constexpr std::string_view bright_yellow = "\033[93m";
constexpr std::string_view bright_blue = "\033[94m";
constexpr std::string_view bright_magenta = "\033[95m";
constexpr std::string_view bright_cyan = "\033[96m";
constexpr std::string_view bright_white = "\033[97m";

constexpr std::string_view colour_from_char(char c) {
    switch (c) {
        case 'r': return red;
        case 'g': return green;
        case 'y': return yellow;
        case 'b': return blue;
        case 'm': return magenta;
        case 'c': return cyan;
        case 'w': return white;
        case 'R': return bright_red;
        case 'G': return bright_green;
        case 'Y': return bright_yellow;
        case 'B': return bright_blue;
        case 'M': return bright_magenta;
        case 'C': return bright_cyan;
        case 'W': return bright_white;
        default:  return {};
    }
}

constexpr std::string_view take_colour(std::format_parse_context::iterator& it, std::format_parse_context::iterator end) {
    if (it == end) return {};
    auto colour = colour_from_char(*it);
    if (!colour.empty()) ++it;
    return colour;
}

}


namespace utl {

struct Coloured {
    Coloured(std::string_view str, std::string_view colour_code = {}) : text(str), colour(colour_code) {}

    std::string text;
    std::string_view colour;
};

struct KeyValue {
    template<std::formattable<char> T>
    KeyValue(std::string_view k, const T& v) : key(k), value(std::format("{}", v)) {}

    std::string key;
    std::string value;
};

}


template<>
struct std::formatter<utl::Coloured> : std::formatter<std::string_view> {

    constexpr auto parse(auto& ctx) {
        auto it = ctx.begin();
        colour_ = ansi::take_colour(it, ctx.end());
        ctx.advance_to(it);
        return std::formatter<std::string_view>::parse(ctx);
    }

    template<typename FmtCtx>
    auto format(const utl::Coloured& c, FmtCtx& ctx) const {
        std::string_view colour = colour_.empty() ? c.colour : colour_; // if colour_ is empty , take the colour from the "Coloured" string

        if (!ansi::enabled || colour.empty()) return std::formatter<std::string_view>::format(c.text, ctx);

        ctx.advance_to(std::ranges::copy(colour, ctx.out()).out);               // write the colour escape sequence
        ctx.advance_to(std::formatter<std::string_view>::format(c.text, ctx));  // write the actual value itself
        return std::ranges::copy(ansi::colour_off, ctx.out()).out;              // finally write the "colour off" escape sequence
    }

private:
    std::string_view colour_;
};

static_assert(std::formattable<utl::Coloured, char>);


template<>
struct std::formatter<utl::KeyValue> {

    constexpr auto parse(std::format_parse_context& ctx) {
        auto it = ctx.begin();
        auto end = ctx.end();

        key_colour_ = ansi::take_colour(it, end);
        if (it != end && *it == '=') { separator_ = "=";  ++it; }
        else if (it != end && *it == ':') { separator_ = ": "; ++it; }
        value_colour_ = ansi::take_colour(it, end);

        if (it != end && *it != '}') throw std::format_error("KeyValue spec is [key colour][= or :][value colour], e.g. {:c=y}");
        return it;
    }

    template<typename FmtCtx>
    auto format(const utl::KeyValue& kv, FmtCtx& ctx) const {
        return std::format_to(ctx.out(), "{}{}{}", utl::Coloured{kv.key, key_colour_}, separator_, utl::Coloured{kv.value, value_colour_});
    }

private:
    std::string_view key_colour_;
    std::string_view separator_ = "=";
    std::string_view value_colour_;
};

static_assert(std::formattable<utl::KeyValue, char>);


namespace utl {

class IndentOStream {
public:
    static constexpr size_t indent_width = 2;

    IndentOStream(size_t indent, std::ostream& os) : pad_(indent * indent_width, ' '), os_(os) {}

    void add_seperator(std::string_view sep) {
        sep_ = std::string(sep);
    }

    template<typename... Args>
    void print(std::format_string<Args...> fmt, Args&&... args) {
        std::print(os_, "{}", pad_);
        std::print(os_, fmt, std::forward<Args>(args)...);
    }

    template<typename... Args>
    void println(std::format_string<Args...> fmt, Args&&... args) {
        std::print(os_, "{}", pad_);
        std::println(os_, fmt, std::forward<Args>(args)...);
    }

    template<typename... Args>
    void print_seperated(std::format_string<Args...> fmt, Args&&... args) {
        std::print(os_, "{}", pad_);
        std::print(os_, fmt, std::forward<Args>(args)...);
        std::print(os_, "{}", sep_);
    }


private:
    std::string sep_;
    std::string pad_;
    std::ostream& os_;
};

}






