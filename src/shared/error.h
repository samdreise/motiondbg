#pragma once
#include <cstdint>
#include <string_view>
#include <string>
#include <source_location>
#include <type_traits>
#include <expected>
#include <format>
#include <vector>
#include <cassert>



enum class ErrorKind : int_fast8_t {
    BadMiLine,              // gdb's mi line did not parse as expected meaning a record could not be created (empty, broken mi grammar etc)
    ReadBadField,           // text inside a given field could not be processed further (could not unescape, could not convert to number etc)
    UnexpectedValueField,   // line parsed syntactically fine but parsed contents did not map to what we expected (wrong type, missing field)
    VNodeLookupFailed,      // couldn't find a VNode in our own VNodeTree (bad NodeID or unknown name etc)
};

namespace {
constexpr std::string_view get_error_kind_as_string(ErrorKind kind) {
    switch (kind) {
        case ErrorKind::BadMiLine:              return "BadMiLine";
        case ErrorKind::ReadBadField:           return "ReadBadField";
        case ErrorKind::UnexpectedValueField:   return "UnexpectedValueField";
        case ErrorKind::VNodeLookupFailed:      return "VNodeLookupFailed";
    }
    return "Unknown";
}
}


constexpr bool error_was_critical([[maybe_unused]] ErrorKind kind) {
    return false; // TODO
}

struct Error {
    ErrorKind kind;
    std::string message;
    std::source_location where;

    struct Context {
        std::string message;
        std::source_location where;
    };

    std::vector<Context> context;
};

template <typename T = void>
using Result = std::expected<T, Error>;


template <typename... Args>
struct LocationFormatHelper {
    template <typename Str>
    consteval LocationFormatHelper(const Str& str, std::source_location location = std::source_location::current())
        : fmt(str), where(location) {}
   
    std::format_string<Args...> fmt;
    std::source_location where;
};



//TODO doxygen header
template <typename... Args>
__attribute__((noinline)) std::unexpected<Error> fail(ErrorKind kind, LocationFormatHelper<std::type_identity_t<Args>...> fmt, Args&&... args) {
    //TODO find out if noinline has any performance benifits (we are waiting 200ms on responses from gdb so no, not at all, but I'm having fun)
    return std::unexpected{ Error{
        .kind = kind,
        .message = std::format(fmt.fmt, std::forward<Args>(args)...),
        .where = fmt.where,
        .context = {},
    } };
}


//TODO doxygen header
template <typename T, typename... Args>
__attribute__((noinline)) std::unexpected<Error> add_fail_context(Result<T>& result, LocationFormatHelper<std::type_identity_t<Args>...> fmt, Args&&... args) { // add context as we move up call stack so we can see the depth of the failure
    //TODO find out if noinline has any performance benifits (we are waiting 200ms on responses from gdb so no, not at all, but I'm having fun)
    assert(!result); // must be called on unsuccessful results - cmon now
    Error error = std::move(result.error());
    error.context.emplace_back( std::format(fmt.fmt, std::forward<Args>(args)...), fmt.where); // add the formatted message and it's corresponding location collected at callsite

    return std::unexpected{ std::move(error) };
}






//TODO add usage header comments

/**
 * @brief - Formatter to print out an error and it's context. 
 *
 * The error should be constructed at the point of failure, whereby it 
 * will then move up the callstack as failures cascade. Context is added
 * at each cascading fail so that we can more easily trace what initially
 * went wrong, in what function and additionally all 'parent' caller's.
 * 
 */
template<>
struct std::formatter<Error> : std::formatter<std::string_view> {

    template<typename FmtCtx>
    auto format(const Error& e, FmtCtx& ctx) const {
        std::string text = std::format("[{}] {} -> message: {}\n\tfile:{}:{}\n",
                                       get_error_kind_as_string(e.kind),
                                       e.where.function_name(),
                                       e.message,
                                       e.where.file_name(),
                                       e.where.line());
        // append all context
        for (const auto& context : e.context) {
            text.append(std::string{std::format("callsite: {} -> message: {}\n\tfile: {}:{}\n",
                                       context.where.function_name(),
                                       context.message,
                                       context.where.file_name(),
                                       context.where.line())
            });
        }

        return std::formatter<std::string_view>::format(text, ctx);

    }
};

static_assert(std::formattable<Error, char>);









