#include "frame_handler.h"
#include <ranges>
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/error.h"



namespace mdbg {


void FrameHandler::on_stopped() {
    request_command("-mdbg-list-frame-keys", [this](const mi::Response& response){
        return on_frame_keys_listed(response);
    });

}

Result<> FrameHandler::on_frame_keys_listed(const mi::Response& response) {
    const mi::Value& v = response.get();
    
    auto depth                      = v.find_string("depth");   if (!depth || depth->empty())                                           return fail(ErrorKind::UnexpectedValueField, "Missing field 'depth'");
    const mi::Value* frames_list    = v.find("frames");         if (!frames_list || !frames_list->is_list() || frames_list->as_list()->empty()) return fail(ErrorKind::UnexpectedValueField, "Missing field 'frames'");

    const auto& listed = *frames_list->as_list();

    std::vector<Frame::Key> frame_keys;
    frame_keys.reserve(listed.size());

    // reverse iterate through the listed stack frames so that the 0th entry
    // may be the main() / 'root' function of the program
    for (const auto& entry : std::views::reverse(listed)) {
        auto fk = Frame::Key::from(entry, 1); //TODO thread-id if (!fk) return add_fail_context(fk, "Could not populate frame keys from list: {}", response.get_line());
        frame_keys.emplace_back(std::move(*fk));
    }

    FrameStack& stack = frames();

    // start at depth 0 of stack[n] and match it to the frame key's read from the
    // list frame keys gdbmi call. Break at the first non-matching key and rebuild the FrameStack
    // from there
    size_t n = 0;
    while (n < stack.size() && n < frame_keys.size() && stack[n].first == frame_keys[n]) {
        n++;
    }

    stack.resize(n);

    for (size_t i = n; i < frame_keys.size(); i++) {
        stack.emplace_back(std::move(frame_keys[i]), std::nullopt);
    }

    for (size_t i = 0; i < stack.size(); i++) {
        std::println("{} [{}] func={}, cfa={}, code={}", (i < n) ? "kept" : "new ", i, stack[i].first.func, stack[i].first.call_frame_address, stack[i].first.start_address);
    }
    std::println("");

    return {};
}







}


