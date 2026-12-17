#pragma once

#include <string>
#include <map>
#include <optional>
#include <vector>

#include "mi_record_parser.h"
#include "shared/error.h"


namespace mdbg {

struct FrameArg {
    std::string name;
    std::optional<std::string> value;
};

struct StopFrame {
    std::string addr;
    std::string func;
    std::vector<FrameArg> args;
    std::optional<std::string> file;
    std::optional<std::string> fullname;
    std::optional<size_t> line;
    std::optional<std::string> from_library;
    std::optional<std::string> arch;

    [[nodiscard]] static Result<StopFrame> from(const mi::Value& v);
};

struct WatchpointHit {
    int number;
    std::string exp;
    std::optional<std::string> old_value;
    std::optional<std::string> new_value;
    std::optional<std::string> value;

    [[nodiscard]] static Result<WatchpointHit> from(const mi::Value& wpt, const mi::Value* value);
};

struct StopEvent {
    std::string reason;

    std::optional<StopFrame> frame;
    std::optional<int> thread_id;
    bool all_threads_stopped = false;
    std::vector<int> stopped_threads;
    std::optional<int> core;

    std::optional<int> bkptno;
    std::optional<std::string> disp;

    std::optional<WatchpointHit> watchpoint;
    std::optional<int> wpnum;

    std::optional<std::string> gdb_result_var;
    std::optional<std::string> return_value;

    std::optional<std::string> signal_name;
    std::optional<std::string> signal_meaning;

    std::optional<int> exit_code;

    std::optional<int> newpid;
    std::optional<std::string> new_exec;
    std::optional<std::string> syscall_name;
    std::optional<int> syscall_number;

    [[nodiscard]] static Result<StopEvent> from(const mi::Value& v);
};

struct FrameKey {
    int thread_id;
    size_t depth;               // -stack-info-depth
    std::string func;
    std::string fullname;       // file path from the *stopped msg

    [[nodiscard]] static Result<FrameKey> from(const StopEvent& event, size_t depth);

    auto operator<=>(const FrameKey&) const = default;
};

using FrameMap = std::map<FrameKey, size_t>;

}


