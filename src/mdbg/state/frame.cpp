#include "mdbg/state/frame.h"

#include <utility>

#include "mdbg/format/error/error.h"
#include "mdbg/utils/string_helpers.h"

namespace mdbg {

Result<Block::Symbol> Block::Symbol::from(const mi::Value& v) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "Block::Symbol must be created from a mi::Value of mi::Value::Tuple type");

    auto name           = v.find_string("name");            if (!name || name->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'name'");
    auto line           = v.find_string("line");            if (!line || line->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'line'");
    auto arg            = v.find_string("arg");             if (!arg || arg->empty())                       return fail(ErrorKind::UnexpectedValueField, "Missing field 'arg'");
    auto optimized_out  = v.find_string("optimized_out");   if (!optimized_out || optimized_out->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'optimized_out'");
    auto pin            = v.find_string("pin");             if (pin && pin->empty())                        return fail(ErrorKind::UnexpectedValueField, "Empty field 'pin'");

    auto line_num = utl::string_view_to_size_t(*line);     if (!line_num) return add_fail_context(line_num, "Bad field 'line'");

    Block::Symbol symbol = {
        .name = std::string{*name},
        .pin = std::nullopt,
        .line = *line_num,
        .arg = (*arg == "1"),
        .optimized_out = (*optimized_out == "1"),
    };

    if (pin) symbol.pin = *pin;
    
    return symbol;
}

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

Result<Frame> Frame::from(const mi::Value& v, uint32_t thread_id) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "Frame must be created from a mi::Value of mi::Value::Tuple type");

    Frame frame;

    auto key = Frame::Key::from(v, thread_id);  if (!key) return add_fail_context(key, "Bad frame key");
    frame.key = std::move(*key);

    if (auto pc = v.find_string("pc")) frame.pc = *pc;

    const mi::Value* blocks = v.find("blocks");     if (!blocks || !blocks->is_list())          return fail(ErrorKind::UnexpectedValueField, "Missing field 'blocks'");
    if (blocks->as_list()->empty()) return fail(ErrorKind::UnexpectedValueField, "No block within frame!");
    
    frame.blocks.reserve(blocks->as_list()->size());
    for (const auto& block : *blocks->as_list()) {
        // creating the block itself
        auto start = block.find_string("start");    if (!start || start->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'start'");
        auto end   = block.find_string("end");      if (!end   || end->empty())     return fail(ErrorKind::UnexpectedValueField, "Missing field 'end'");
        auto depth = block.find_string("depth");    if (!depth || depth->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'depth'");

        // take the stringified depth field as a numeric so we can assert correct ordering etc
        auto num = utl::string_view_to_size_t(*depth); if (!num) return add_fail_context(num, "Bad field 'depth'");

        const mi::Value* symbols = block.find("symbols");   if (!symbols || !symbols->is_list())    return fail(ErrorKind::UnexpectedValueField, "Missing field 'symbols'");

        Block& new_block = frame.blocks.emplace_back(); // convenience handle
        new_block.key = Block::Key{ .start = std::string{*start}, .end = std::string{*end}, .depth = *num };

        // getting the block's symbols to then emplace onto the block:
        new_block.symbols.reserve(symbols->as_list()->size());
        for (const auto& symbol : *symbols->as_list()) {
            auto s = Block::Symbol::from(symbol);   if (!s) return add_fail_context(s, "Bad symbol in block at depth {}", *num);
            new_block.symbols.emplace_back(std::move(*s));
        }
    }

    return frame;
}

} // namespace mdbg
