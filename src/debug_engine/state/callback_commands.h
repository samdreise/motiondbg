#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "debug_engine/gdb/mi_record_parser.h"

namespace dbg {

using Callback = std::function<void(const mi::Response& response)>;


} // namespace dbg
