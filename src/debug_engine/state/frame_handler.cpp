#include "frame_handler.h"
#include <format>
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/error.h"
#include "debug_engine/gdb/frame_symbols_printing.h"



namespace mdbg {

namespace {

// reverse access by ID -> gdb takes -cmd --thread I --frame J where J is
// the 
size_t frame_level(const std::vector<KeyedStackFrame>& frames, size_t index) {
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
    KeyedStackFrame* entry = stack().find_frame(key);  if (!entry) return {}; // TODO - flag as error? -> may have gone out of so been deleted etc before response arrived which is then intended behaviour

    auto frame = Frame::from(response.get(), key.thread_id);    if (!frame) return add_fail_context(frame, "Could not read blocks for frame '{}'", key.func);

    if (frame->key() != key) {
        return fail(ErrorKind::UnexpectedValueField, 
                    "'{}' has associated CFA={} which does not match the CFA={} of frame to be attached", 
                    key.func, 
                    key.call_frame_address, 
                    frame->key().call_frame_address);
    }


    size_t symbol_count = 0;
    for (const auto& block : frame->blocks()) {
        symbol_count += block.symbols.size();
    }

    std::println(log_os_, "loaded func={}, cfa={}, blocks={}, symbols={}", key.func, key.call_frame_address, frame->blocks().size(), symbol_count);
    utl::print_object(log_os_, 0, *frame);
    entry->second = std::move(*frame);

    return {};
}







}


