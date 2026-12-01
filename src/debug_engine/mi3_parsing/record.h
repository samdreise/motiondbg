#pragma once


#include <string>
#include <string_view>
#include <cstdint>
#include <optional>


namespace dbg::mi {



enum class RecordType : uint8_t {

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




struct Record {

    RecordType type;
    std::optional<size_t> token;
    std::string response;
    size_t cursor;

};

Record classify_line(std::string line);

/*
 * @brief - Pass in a mi::Record which is expected to return some variation of
 * <token>^done,infomation= to get it's status. Consumes the <token>, carat '^' and
 * the "done," including the trailing comma
 *
 * @retval *std::string_view IFF the string started with <token>^done, - string_view
 * then spans the remainder of the string with the status being consumed by the function
 *
*/
std::optional<std::string_view> take_response_status(const Record& record);

} // namespace dbg::mi
