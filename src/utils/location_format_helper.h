#pragma once

#include <source_location>
#include <concepts>
#include <format>

/**
 * @brief - Helper struct which on evaluation instantiates the file / line / function it was created in,
 * and accepts a format string + associated args of form ["message, value={}", value]. Only really needed
 * as std::source_location::current() captures callers location, and so this is provided as the default
 * constructor arguement for the source_location parameter of the struct. As a default arguement is
 * not allowed after a parameter pack it is moved into this constructor, and so the helper is passed through
 * as an arguement into both fail and add_fail_context so we get the correct source location and extensible 
 * parameter list for either caller's Args...
 */
template <typename... Args>
    requires (std::formattable<std::remove_cvref_t<Args>, char> && ...)
struct BasicLocationFormatContext {
    template <typename Str>
        requires std::convertible_to<const Str&, std::string_view>
    consteval BasicLocationFormatContext(const Str& str, std::source_location location = std::source_location::current())
        : fmt(str), where(location) {}
   
    std::format_string<Args...> fmt;
    std::source_location where;
};

template <typename... Args>
using LocationFmt = BasicLocationFormatContext<std::type_identity_t<Args>...>;

