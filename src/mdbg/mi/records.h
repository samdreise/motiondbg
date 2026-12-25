#pragma once

#include <string>
#include <string_view>
#include <cstdint>
#include <optional>
#include "mdbg/format/error/error.h"


namespace mdbg::mi {

enum class RecordType : uint_fast8_t {

    Result,             // ^   reply to user cmd ^done, ^error, ^exit
    ExecAsync,          // *   execution state changed: *stopped, *running
    NotifyAsync,        // =   something changed: =thread-created, =breakpoint-modified

    // Stream Records
    StatusAsync,        // +   progress of a slow operation
    Console,            // ~   text gdb would print in a normal terminal
    Target,             // @   output from the debugged program (only on some targets)


    Log,                // &   gdb's log, e.g. the echo of a CLI command
    Prompt,             // (gdb)  marks the end of one batch of output
    Other               // none of the above (often the debugged program's own output)
};




/*
 * @brief - one mi line output by gdb stored with associated token and type if applicable
 *
 *   "12^done,bkpt={...}"   -> type = Result, token = 12, start() = "done,bkpt={...}"
 *
*/
struct Record {
    RecordType type = RecordType::Other;
    std::optional<size_t> token = std::nullopt;
    std::string line;

    // generally take line by passing through with std::move(line)
    static Result<Record> from(std::string miline);

    // this records line with the <token> + type char (^ * = + ~ @ &) popped from front of the returned string_view
    std::string_view start() const { return std::string_view{line}.substr(cursor_); }

    size_t cursor_ = 0;
};


} // namespace mdbg::mi
