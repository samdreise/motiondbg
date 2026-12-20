#include "frame_handler.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/error.h"



namespace mdbg {


void FrameHandler::on_stopped() {
    request_command("-mdbg-list-frame-keys", [this](const mi::Response& response){
        return on_frame_keys_listed(response);
    });

}

Result<> FrameHandler::on_frame_keys_listed(const mi::Response& response) {
    auto removed = stack().update(response.get(), 1);  if (!removed) return add_fail_context(removed, "Could not update call stack from: {}", response.get_line());

    const auto& frames = stack().frames();

    for (size_t i = 0; i < frames.size(); i++) {
        std::println("{} [{}] func={}, cfa={}, code={}", (i < stack().kept()) ? "kept" : "new ", i, frames[i].first.func, frames[i].first.call_frame_address, frames[i].first.start_address);
    }
    std::println("");

    return {};
}







}


