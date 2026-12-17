#include "debug_engine/gdb/stop_event.h"
#include "shared/error.h"
#include "utils/string_helpers.h"

namespace mdbg {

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

}