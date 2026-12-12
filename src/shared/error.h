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

/**
 * @file error.h
 * @brief - error handling for the whole project. Any function which may have a non-critical but
 * notable failure should return a Result<T> where T is the expected type of the retval. The
 * corresponding unexpected value, "Error", is a struct containing infomation pertaining to an
 * 'ErrorKind', 'message' and 'location' which are all defined at the point of failure. Cascading 
 * failures caused by a needed Result<T> from a failed function being an Error additional context 
 * may be added at each parent callsite for better error tracing.
 *
 * @usage:
 *
 *   // 1. Site of initial failure - return fail(...);
 *   Result<size_t> parse_number(std::string_view text) {
 *       if (text.empty()) return fail(ErrorKind::ReadBadField, "number field was empty");
 *       ...
 *       return number; // success
 *   }
 *
 *   // 2. At every parent callsite on the way up (as needed) - return add_fail_context(...);
 *   Result<> SomeClass::some_member_function(std::string_view text) {
 *       auto result = parse_number(text);
 *       if (!result) return add_fail_context(result, "reading numchild '{}'", text);
 *
 *       class_field = *result; // member func etc
 *       return {};             // return success (void function)
 *   }
 *
 *   // 3. At top, where it can be handled (print or log error)
 *   auto r = read_numchild("");
 *   if (!r) std::println("{}", r.error());
 */




enum class ErrorKind : int_fast8_t {
    BadMiLine,              // gdb's mi line did not parse as expected meaning a record could not be created (empty, broken mi grammar etc)
    ReadBadField,           // text inside a given field could not be processed further (could not unescape, could not convert to number etc)
    UnexpectedValueField,   // line parsed syntactically fine but parsed contents did not map to what we expected (wrong type, missing field)
    VNodeLookupFailed,      // couldn't find a VNode in our own VNodeTree (bad NodeID or unknown name etc)
    VNodeAlreadyExists,     // tried to add a VNode whose name is already in the VNodeTree

    GdbRuntime, // tried to start gdb when it already has an existing child process
    GdbPipe,    // had an issue with pipe[s] to/from gdb
    GdbCommandFailed,   // gdb replied ^error to a command sent 
};

namespace {
constexpr std::string_view get_error_kind_as_string(ErrorKind kind) {
    switch (kind) {
        case ErrorKind::BadMiLine:              return "BadMiLine";
        case ErrorKind::ReadBadField:           return "ReadBadField";
        case ErrorKind::UnexpectedValueField:   return "UnexpectedValueField";
        case ErrorKind::VNodeLookupFailed:      return "VNodeLookupFailed";
        case ErrorKind::VNodeAlreadyExists:     return "VNodeAlreadyExists";
        case ErrorKind::GdbRuntime:             return "GdbRuntime";
        case ErrorKind::GdbPipe:                return "GdbPipe";
        case ErrorKind::GdbCommandFailed:       return "GdbCommandFailed";
    }
    return "Unknown";
}
}


/**
 * @brief - true for critical runtime errors - ie gdb exited
 */
constexpr bool error_was_critical([[maybe_unused]] ErrorKind kind) {
    return false; // TODO
}

/**
 * @brief - An Error contains it's callsite defined ErrorKind, message and location.
 *
 * The 'context' vector grows by one entry each time a caller passes the error up with add_fail_context(),
 */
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

/**
 * @brief - Return type for any function which may have an unexpected output generally due to external
 * factors such as gdb outputting a malformed record or gdb exiting unexpectly. Provides helpful context
 * with which to troubleshoot the error.
 */
template <typename T = void>
using Result = std::expected<T, Error>;


/**
 * @brief - A helper struct which on construction records the file / line / function it was created in,
 * and accepts a format string and it's args of the form ["message, value={}", value]. Only really needed
 * as std::source_location::current() captures callers location, and so this is provided as the default
 * constructor arguement for the source_location parameter of the struct. As a default arguement is
 * not allowed after a parameter pack it is moved into this constructor, and so the helper is passed through
 * as an arguement into both fail and add_fail_context so we get the correct source location and extensible 
 * parameter list for either caller's Args...
 */
template <typename... Args>
struct LocationFormatHelper {
    template <typename Str>
    consteval LocationFormatHelper(const Str& str, std::source_location location = std::source_location::current())
        : fmt(str), where(location) {}
   
    std::format_string<Args...> fmt;
    std::source_location where;
};



/**
 * @brief - Create an Error at the point of failure, with the callsite location automatically
 * being captured.
 *
 * @param kind  - category of the failure
 * @param fmt   - std::format style message, ie "bad field '{}'"  - callsite location automatically captured
 * @param args  - values for the {} in fmt
 *
 * @return - std::unexpected<Error>
 *
 * @usage:
 *
 *   if (it == map.end()) return fail(ErrorKind::VNodeLookupFailed, "Could not find VNode: {}", name);
 */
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


/**
 * @brief - Add context to an error, generally what was being attempted when a function we called returned 
 * an invalid result. Asserts that the std::unexpected<Error> did indeed fail.
 *
 * !!!! - std::move is called on the Error so returning straight away is generally preffered
 *
 * @param result - the Result recieved from any function of retval Result<T> which failed
 * @param fmt    - std::format style message - callsite location automatically captured
 * @param args   - values for the {} in fmt
 *
 * @return - a std::unexpected<Error>, which converts into any Result<T> you return it from
 *
 * @usage:
 *
 *   auto child = get(child_id);
 *   if (!child) return add_fail_context(child, "When finding children of '{}'", parent_name);
 */
template <typename T, typename... Args>
__attribute__((noinline)) std::unexpected<Error> add_fail_context(Result<T>& result, LocationFormatHelper<std::type_identity_t<Args>...> fmt, Args&&... args) { // add context as we move up call stack so we can see the depth of the failure
    //TODO find out if noinline has any performance benifits (we are waiting 200ms on responses from gdb so no, not at all, but I'm having fun)
    assert(!result); // must be called on unsuccessful results - cmon now
    Error error = std::move(result.error());
    error.context.emplace_back( std::format(fmt.fmt, std::forward<Args>(args)...), fmt.where); // add the formatted message and it's corresponding location collected at callsite

    return std::unexpected{ std::move(error) };
}






/**
 * @brief - Formatter to print out an error and it's context.
 *
 * The error should be constructed at the point of failure, whereby it
 * will then move up the callstack as failures cascade. Context is added
 * at each cascading fail so that we can more easily trace what initially
 * went wrong, in what function and additionally all 'parent' caller's.
 *
 * @usage:
 *
 *   std::println("{}", r.error());   // or std::format("{}", error)
 *
 * prints (first line is where fail() was called, then one 'callsite' per add_fail_context):
 *
 *   [UnexpectedValueField] Result<> foo() -> message: Failed at leaf: <ValueThatCausedFailure>
 *       file:/home/.../src/main.cpp:6
 *   callsite: Result<> bar() -> message: Called a function that failed. Could not finish creating <SomeObject.valid_name_from_earlier_logic>
 *       file: /home/.../src/main.cpp:11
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


