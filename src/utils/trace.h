#pragma once

#include <cstdio>
#include <format>
#include <print>
#include <source_location>
#include <type_traits>
#include <utility>

#if defined(NDEBUG) || defined(MDBG_NO_TRACE)
#define MDBG_TRACE_ENABLED 0
#else
#define MDBG_TRACE_ENABLED 1
#endif

namespace utl {

template <typename... Args>
struct TraceFormat {
    template <typename Str>
    consteval TraceFormat(const Str& str, std::source_location location = std::source_location::current())
        : fmt(str), where(location) {}

    std::format_string<Args...> fmt;
    std::source_location where;
};

template <typename... Args>
inline void trace([[maybe_unused]] TraceFormat<std::type_identity_t<Args>...> fmt, [[maybe_unused]] Args&&... args) {
#if MDBG_TRACE_ENABLED
    std::println(stderr, "[{}:{} in {}] {}", fmt.where.file_name(), fmt.where.line(), fmt.where.function_name(), std::format(fmt.fmt, std::forward<Args>(args)...));
#endif
}

} // namespace utl
