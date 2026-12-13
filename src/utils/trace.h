#pragma once

#include <format>
#include <print>
#include <utility>
#include "utils/location_format_helper.h"

#if defined(NDEBUG) || defined(MDBG_NO_TRACE)
#define MDBG_TRACE_ENABLED 0
#else
#define MDBG_TRACE_ENABLED 1
#endif

namespace utl {

template <typename... Args>
inline void trace([[maybe_unused]] LocationFmt<Args...> fmt, [[maybe_unused]] Args&&... args) {
#if MDBG_TRACE_ENABLED
    std::println(stdout, "[{}:{} in {}] {}", fmt.where.file_name(), fmt.where.line(), fmt.where.function_name(), std::format(fmt.fmt, std::forward<Args>(args)...));
#endif
}

} // namespace utl
