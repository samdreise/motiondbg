#include "frame_handler.h"
#include <format>
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/error.h"



namespace mdbg {

namespace {

size_t frame_level(const std::vector<StackFrame>& frames, size_t index) {
    assert(index < frames.size());
    return frames.size() - 1 - index;
}

}


void FrameHandler::on_stopped() {
    request_command("-mdbg-list-frame-keys", [this](const mi::Response& response){
        return on_frame_keys_listed(response);
    });

}

Result<> FrameHandler::on_frame_keys_listed(const mi::Response& response) {
    auto removed = stack().update(response.get(), 1);  if (!removed) return add_fail_context(removed, "Could not update call stack from: {}", response.get_line());

    const auto& frames = stack().frames();

    for (size_t i = 0; i < frames.size(); i++) {
        std::println("{} [{}] level={} func={}, cfa={}, code={}", (i < stack().persistent()) ? "persistent" : "new       ", 
            i, 
            frame_level(frames, i), 
            frames[i].first.func, 
            frames[i].first.call_frame_address, 
            frames[i].first.start_address);
    }
    std::println("");

    for (size_t i = stack().persistent(); i < frames.size(); i++) {
        request_frame_blocks(frames[i].first, frame_level(frames, i));
    }

    return {};
}

void FrameHandler::request_frame_blocks(const Frame::Key& key, size_t level) {
    request_command(std::format("-mdbg-list-frame-blocks --thread {} --frame {}", key.thread_id, level), [this, key](const mi::Response& response) {
        return on_frame_blocks_listed(response, key);
    });
}

Result<> FrameHandler::on_frame_blocks_listed(const mi::Response& response, const Frame::Key& key) {
    StackFrame* entry = stack().find(key);  if (!entry) return {};

    auto frame = Frame::from(response.get(), key.thread_id);    if (!frame) return add_fail_context(frame, "Could not read blocks for frame '{}'", key.func);

    if (frame->key() != key) return fail(ErrorKind::UnexpectedValueField, "Func '{}' (cfa={}) doe not match (cfa={})", key.func, key.call_frame_address, frame->key().call_frame_address);


    size_t symbol_count = 0;
    for (const auto& block : frame->blocks()) {
        symbol_count += block.symbols.size();
    }

    std::println("loaded func={}, cfa={}, blocks={}, symbols={}", key.func, key.call_frame_address, frame->blocks().size(), symbol_count);

    entry->second = std::move(*frame);

    return {};
}







}


