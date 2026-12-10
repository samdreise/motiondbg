#pragma once
#include <cstdint>
#include <string_view>
#include <string>
#include <source_location>
#include <type_traits>
#include <expected>
#include <format>


namespace utl {

enum class ErrorKind : int_fast8_t {
    MiResponseError,        // mi response from gdb was some form of ^error
    MiMalformed,            // line from gdb could not be parsed
    ParsedFields,           // parsed fine but fields were unexpected
    GdbWriteFail,           // could not write to gdb
    GdbExited,              // gdb child process gone
    VNodeNotFound,          // was not able to std::map::find("varname") 
    UnexpectedValue,        // value was not of expected type ie was not a tuple
};

constexpr std::string_view get_error_kind_as_string(ErrorKind kind) {
    switch (kind) {
        case ErrorKind::MiResponseError:    return "MiResponseError";
        case ErrorKind::MiMalformed:        return "MiMalformed";
        case ErrorKind::ParsedFields:       return "ParsedFields";
        case ErrorKind::GdbWriteFail:       return "GdbWriteFail";
        case ErrorKind::GdbExited:          return "GdbExited";
        case ErrorKind::VNodeNotFound:      return "VNodeNotFound";
    }
    return "Unknown";
}

constexpr bool critical_error(ErrorKind kind) {
    return kind == ErrorKind::GdbExited;
}

struct Error {
    ErrorKind kind;
    std::string message;
    std::source_location where;
};

template <typename T = void>
using Result = std::expected<T, Error>;

template <typename... Args>
struct LocationFormatter {
    template <typename Str>
    consteval LocationFormatter(const Str& str, std::source_location location = std::source_location::current())
        : fmt(str), where(location) {}
   
    std::format_string<Args...> fmt;
    std::source_location where;
};


template <typename... Args>
std::unexpected<Error> fail(ErrorKind kind, LocationFormatter<std::type_identity_t<Args>...> fmt, Args&&... args) {
    return std::unexpected{ Error{
        .kind = kind,
        .message = std::format(fmt.fmt, std::forward<Args>(args)...),
        .where = fmt.where,
    } };
}

template <typename... Args>

Error add_fail_context(Error e, std::format_string<Args...> fmt, Args&&... args) { // add context as we move up call stack
    e.message = std::format("{}: {}", std::format(fmt, std::forward<Args>(args)...), e.message);
    return e;
}


}

template<>
struct std::formatter<utl::Error> : std::formatter<std::string_view> {

    auto format(const utl::Error& e, std::format_context& ctx) const {
        std::string text = std::format("[{}] {}:{} {}",
                                       get_error_kind_as_string(e.kind),
                                       e.where.file_name(),
                                       e.where.line(),
                                       e.message);
        return std::formatter<std::string_view>::format(text, ctx);
    }


};










