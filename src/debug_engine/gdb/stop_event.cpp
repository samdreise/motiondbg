#include "debug_engine/gdb/stop_event.h"
#include "shared/error.h"
#include "utils/string_helpers.h"

#include <charconv>
#include <system_error>

namespace mdbg {

namespace {

Result<int> to_int(std::string_view text, int base = 10) {
    int number = 0;
    const char* end = text.data() + text.size();
    const auto [stopped_at, ec] = std::from_chars(text.data(), end, number, base);

    if (text.empty() || ec != std::errc{} || stopped_at != end)
        return fail(ErrorKind::ReadBadField, "Could not read '{}' as a base {} number", text, base);

    return number;
}

Result<> read_optional_int(const mi::Value& v, std::string_view key, std::optional<int>& out, int base = 10) {
    auto text = v.find_string(key);
    if (!text) return {};

    auto number = to_int(*text, base);
    if (!number) return add_fail_context(number, "Could not read field '{}'", key);

    out = *number;
    return {};
}

Result<> read_optional_unescaped(const mi::Value& v, std::string_view key, std::optional<std::string>& out) {
    auto text = v.find_string(key);
    if (!text) return {};

    auto unescaped = utl::create_unescaped_string(*text);
    if (!unescaped) return add_fail_context(unescaped, "Could not unescape field '{}'", key);

    out = std::move(*unescaped);
    return {};
}

} // namespace

Result<StopFrame> StopFrame::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "StopFrame must be created from a mi::Value of mi::Value::Tuple type");
    }

    StopFrame frame;

    auto addr_text = v.find_string("addr");
    if (!addr_text) return fail(ErrorKind::UnexpectedValueField, "StopFrame has no 'addr' field");
    frame.addr = *addr_text;

    auto func_text = v.find_string("func");
    if (!func_text) return fail(ErrorKind::UnexpectedValueField, "StopFrame at '{}' has no 'func' field", frame.addr);
    frame.func = *func_text;

    if (const mi::Value* arg_list = v.find("args")) {
        if (!arg_list->is_list()) return fail(ErrorKind::UnexpectedValueField, "'args' of StopFrame '{}' is not a list", frame.func);

        for (const mi::Value& arg : *arg_list->as_list()) {
            auto arg_name = arg.find_string("name");
            if (!arg_name) return fail(ErrorKind::UnexpectedValueField, "An arg of StopFrame '{}' has no 'name' field", frame.func);

            FrameArg frame_arg{ .name = std::string{ *arg_name }, .value = std::nullopt };

            if (auto escaped_value = arg.find_string("value")) {
                auto unescaped = utl::create_unescaped_string(*escaped_value);
                if (!unescaped) return add_fail_context(unescaped, "Could not unescape value of arg '{}' in StopFrame '{}'", frame_arg.name, frame.func);
                frame_arg.value = std::move(*unescaped);
            }

            frame.args.push_back(std::move(frame_arg));
        }
    }

    frame.file         = v.find_string("file");
    frame.fullname     = v.find_string("fullname");
    frame.from_library = v.find_string("from");
    frame.arch         = v.find_string("arch");

    if (auto line_text = v.find_string("line")) {
        auto line_number = utl::string_view_to_size_t(*line_text);
        if (!line_number) return add_fail_context(line_number, "Could not read line of StopFrame '{}'", frame.func);
        frame.line = *line_number;
    }

    return frame;
}

Result<WatchpointHit> WatchpointHit::from(const mi::Value& wpt, const mi::Value* value) {
    if (!wpt.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "WatchpointHit must be created from a mi::Value of mi::Value::Tuple type");
    }

    auto number_text = wpt.find_string("number");
    if (!number_text) return fail(ErrorKind::UnexpectedValueField, "WatchpointHit has no 'number' field");

    auto number = to_int(*number_text);
    if (!number) return add_fail_context(number, "Could not read number of WatchpointHit");

    auto exp_text = wpt.find_string("exp");
    if (!exp_text) return fail(ErrorKind::UnexpectedValueField, "WatchpointHit {} has no 'exp' field", *number);

    auto exp = utl::create_unescaped_string(*exp_text);
    if (!exp) return add_fail_context(exp, "Could not unescape exp of WatchpointHit {}", *number);

    WatchpointHit hit{ .number = *number, .exp = std::move(*exp), .old_value = std::nullopt, .new_value = std::nullopt, .value = std::nullopt };

    if (!value) return hit;
    if (!value->is_tuple()) return fail(ErrorKind::UnexpectedValueField, "'value' of WatchpointHit {} is not a tuple", hit.number);

    if (auto r = read_optional_unescaped(*value, "old", hit.old_value);     !r) return add_fail_context(r, "In WatchpointHit {}", hit.number);
    if (auto r = read_optional_unescaped(*value, "new", hit.new_value);     !r) return add_fail_context(r, "In WatchpointHit {}", hit.number);
    if (auto r = read_optional_unescaped(*value, "value", hit.value);       !r) return add_fail_context(r, "In WatchpointHit {}", hit.number);

    return hit;
}

Result<StopEvent> StopEvent::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "StopEvent must be created from a mi::Value of mi::Value::Tuple type");
    }

    StopEvent event;

    if (auto reason = v.find_string("reason")) event.reason = *reason;

    if (const mi::Value* frame = v.find("frame")) {
        auto stop_frame = StopFrame::from(*frame);
        if (!stop_frame) return add_fail_context(stop_frame, "Could not read frame of StopEvent '{}'", event.reason);
        event.frame = std::move(*stop_frame);
    }

    if (const mi::Value* stopped_threads = v.find("stopped-threads")) {
        if (const auto* text = stopped_threads->as_string(); text && *text == "all") {
            event.all_threads_stopped = true;
        }
        else if (const auto* list = stopped_threads->as_list()) {
            for (const mi::Value& id : *list) {
                const auto* id_text = id.as_string();
                if (!id_text) return fail(ErrorKind::UnexpectedValueField, "A 'stopped-threads' entry of StopEvent '{}' is not a string", event.reason);

                auto thread_id = to_int(*id_text);
                if (!thread_id) return add_fail_context(thread_id, "Could not read 'stopped-threads' of StopEvent '{}'", event.reason);
                event.stopped_threads.push_back(*thread_id);
            }
        }
        else {
            return fail(ErrorKind::UnexpectedValueField, "'stopped-threads' of StopEvent '{}' is neither \"all\" nor a list", event.reason);
        }
    }

    const mi::Value* wpt = v.find("wpt");
    if (!wpt) wpt = v.find("hw-rwpt");
    if (!wpt) wpt = v.find("hw-awpt");
    if (wpt) {
        auto hit = WatchpointHit::from(*wpt, v.find("value"));
        if (!hit) return add_fail_context(hit, "Could not read watchpoint of StopEvent '{}'", event.reason);
        event.watchpoint = std::move(*hit);
    }

    if (auto r = read_optional_int(v, "thread-id", event.thread_id);           !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "core", event.core);                     !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "bkptno", event.bkptno);                 !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "wpnum", event.wpnum);                   !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "exit-code", event.exit_code, 8);        !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "newpid", event.newpid);                 !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);
    if (auto r = read_optional_int(v, "syscall-number", event.syscall_number); !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);

    if (auto r = read_optional_unescaped(v, "return-value", event.return_value); !r) return add_fail_context(r, "In StopEvent '{}'", event.reason);

    event.disp           = v.find_string("disp");
    event.gdb_result_var = v.find_string("gdb-result-var");
    event.signal_name    = v.find_string("signal-name");
    event.signal_meaning = v.find_string("signal-meaning");
    event.new_exec       = v.find_string("new-exec");
    event.syscall_name   = v.find_string("syscall-name");

    return event;
}

Result<FrameKey> FrameKey::from(const StopEvent& event, size_t depth) {
    if (!event.frame)
        return fail(ErrorKind::UnexpectedValueField, "Cannot create FrameKey: StopEvent '{}' has no frame", event.reason);

    if (!event.thread_id)
        return fail(ErrorKind::UnexpectedValueField, "Cannot create FrameKey for '{}': StopEvent '{}' has no thread-id", event.frame->func, event.reason);

    if (!event.frame->fullname)
        return fail(ErrorKind::UnexpectedValueField, "Cannot create FrameKey for '{}' at {}: frame has no fullname (no debug info?)", event.frame->func, event.frame->addr);

    return FrameKey{
        .thread_id = *event.thread_id,
        .depth     = depth,
        .func      = event.frame->func,
        .fullname  = *event.frame->fullname,
    };
}

}
