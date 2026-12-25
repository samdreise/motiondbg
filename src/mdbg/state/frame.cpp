#include "mdbg/state/frame.h"
#include <ranges>
#include "mdbg/format/error/error.h"
#include "mdbg/utils/string_helpers.h"

namespace mdbg {


Result<Frame::Key> Frame::Key::from(const mi::Value& v, uint32_t thread_id) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "Frame::Key must be created from a mi::Value of mi::Value::Tuple type");

    auto stack          = v.find_string("stack");           if (!stack || stack->empty())                   return fail(ErrorKind::UnexpectedValueField, "Missing field 'stack'");
    auto code           = v.find_string("code");            if (!code || code->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'code'");
    auto inline_frame   = v.find_string("inline_frame");    if (!inline_frame || inline_frame->empty())     return fail(ErrorKind::UnexpectedValueField, "Missing field 'inline_frame'");
    auto func           = v.find_string("func");            if (!func || func->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'func'");

    return Frame::Key{
        .call_frame_address = std::string{*stack},
        .start_address = std::string{*code},
        .thread_id = thread_id,
        .inline_frame = (*inline_frame == "1"),
        .func = std::string{*func},
    };
}


// nevermind, making a frame here, we do need the NodeRegistry
Result<Frame> Frame::from(const mi::Value& v, uint32_t thread_id, NodeRegistry& nodes) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "Frame must be created from a mi::Value of mi::Value::Tuple type");

    Frame frame;

    auto key = Frame::Key::from(v, thread_id);  if (!key) return add_fail_context(key, "Bad frame key");
    frame.key_ = *key;

    // TODO - fill info_

    const mi::Value* blocks = v.find("blocks");     if (!blocks || !blocks->is_list())          return fail(ErrorKind::UnexpectedValueField, "Missing field 'blocks'");
    if (blocks->as_list()->empty()) return fail(ErrorKind::UnexpectedValueField, "No block within frame!");
    
    frame.blocks_.reserve(blocks->as_list()->size());
    for (const auto& block : *blocks->as_list()) {

        auto start = block.find_string("start");    if (!start || start->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'start'");
        auto end   = block.find_string("end");      if (!end   || end->empty())     return fail(ErrorKind::UnexpectedValueField, "Missing field 'end'");
        auto depth = block.find_string("depth");    if (!depth || depth->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'depth'");

        // take the stringified depth field as a numeric so we can assert correct ordering etc
        auto num = utl::string_view_to_size_t(*depth); if (!num) return add_fail_context(num, "Bad field 'depth'");

        const mi::Value* symbols = block.find("symbols");   if (!symbols || !symbols->is_list())    return fail(ErrorKind::UnexpectedValueField, "Missing field 'symbols'");

        Block& new_block = frame.blocks_.emplace_back(
            Block::Key{
                .start = std::string{*start},
                .end = std::string{*end},
                .depth = *num},
            ScopedVSymbols{nodes}
        );

        for (const auto& symbol : *symbols->as_list()) {
            auto s = VSymbol::from(symbol);                         if (!s) return add_fail_context(s, "Bad symbol in block at depth {}", *num);
            auto added = new_block.vsymbols.add(std::move(*s));     if (!added) return add_fail_context(added, "Could not add symbol to block at depth {}", *num);
        }
    }

    return frame;

}

Block* Frame::find_block(const Block::Key& key) {
    for (Block& block : blocks_) {
        if (block.key == key) return &block;
    }
    return nullptr;
}


std::vector<Block> Frame::update_blocks(Frame listed) {

    // get the number of identical blocks between listed frame and current frame
    size_t n = 0;
    while (n < blocks_.size() && n < listed.blocks_.size() && blocks_[n].key == listed.blocks_[n].key) { 
        ++n;
    }

    std::vector<Block> removed;
    removed.reserve(blocks_.size() - n); // reserve space for all different blocks

    while (blocks_.size() > n) {
        removed.push_back(std::move(blocks_.back())); // pop the different block off the back of this frame's blocks until we get to the matched base segment
        blocks_.pop_back();
    }

    for (size_t i{ n } ; i < listed.blocks_.size(); ++i) { 
        blocks_.push_back(std::move(listed.blocks_[i])); // append the new blocks to the end of the recently shortened 
    }
    
    

    return removed;

    

}

Result<StackFrames> CallStack::update_frames(const mi::Value& v, uint32_t thread_id) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "CallStack must be updated from a mi::Value of mi::Value::Tuple type");

    auto depth                      = v.find_string("depth");   if (!depth || depth->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'depth'");

    const mi::Value* frames_list    = v.find("frames");         
        if (!frames_list || !frames_list->is_list() || frames_list->as_list()->empty()) return fail(ErrorKind::UnexpectedValueField, "Missing field 'frames'");


    const auto& listed = *frames_list->as_list();

    std::vector<Frame::Key> frame_keys;
    frame_keys.reserve(listed.size());

    // reverse iterate through the listed stack frames so that the 0th entry
    // may be the main() / 'root' function of the program
    for (const auto& entry : std::views::reverse(listed)) {
        auto fk = Frame::Key::from(entry, thread_id);   if (!fk) return add_fail_context(fk, "Could not read frame key {} of {}", frame_keys.size(), listed.size());
        frame_keys.emplace_back(std::move(*fk));
    }

    // start at depth 0 of stack[n] and match it to the frame key's read from the
    // list frame keys gdbmi call. Break at the first non-matching key and rebuild the stack
    // from there
    size_t n = 0;
    while (n < frames_.size() && n < frame_keys.size() && frames_[n].first == frame_keys[n]) {
        n++;
    }

    StackFrames removed;
    removed.reserve(frames_.size() - n);
    for (size_t i = n; i < frames_.size(); i++) {
        removed.emplace_back(std::move(frames_[i]));
    }

    frames_.resize(n);

    for (size_t i = n; i < frame_keys.size(); i++) {
        frames_.emplace_back(std::move(frame_keys[i]), std::nullopt);
    }

    persistent_ = n;

    return removed;
}

KeyedStackFrame* CallStack::find_frame(const Frame::Key& key) {
    for (auto& entry : frames_) {
        if (entry.first == key) return &entry;
    }
    return nullptr;
}



}
