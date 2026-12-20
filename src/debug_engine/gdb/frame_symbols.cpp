#include "frame_symbols.h"
#include "shared/error.h"
#include "utils/string_helpers.h"


namespace mdbg {

Result<Frame::Key> Frame::Key::from(const mi::Value& v, uint32_t thread_id) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "Frame::Key must be created from a mi::Value of mi::Value::Tuple type");

    auto stack          = v.find_string("stack");           if (!stack || stack->empty())               return fail(ErrorKind::UnexpectedValueField, "Missing field 'stack'");
    auto code           = v.find_string("code");            if (!code || code->empty())                 return fail(ErrorKind::UnexpectedValueField, "Missing field 'code'");
    auto inline_frame   = v.find_string("inline_frame");    if (!inline_frame || inline_frame->empty()) return fail(ErrorKind::UnexpectedValueField, "Missing field 'inline_frame'");
    auto func           = v.find_string("func");            if (!func || func->empty())                 return fail(ErrorKind::UnexpectedValueField, "Missing field 'func'");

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
    frame.key_ = *key;

    // TODO
    //auto func           = v.find_string("func");            if (!func || func->empty())                 return fail(ErrorKind::UnexpectedValueField, "Missing field 'func'");
    //auto linkage        = v.find_string("linkage");         if (!linkage || linkage->empty())           return fail(ErrorKind::UnexpectedValueField, "Missing field 'linkage'");


    const mi::Value* blocks = v.find("blocks");     if (!blocks || !blocks->is_list())          return fail(ErrorKind::UnexpectedValueField, "Missing field 'blocks'");
    if (blocks->as_list()->empty()) return fail(ErrorKind::UnexpectedValueField, "No block within frame!");
    
    frame.blocks_.reserve(blocks->as_list()->size());
    for (const auto& block : *blocks->as_list()) {

        auto start = block.find_string("start");    if (!start || start->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'start'");
        auto end   = block.find_string("end");      if (!end   || end->empty())     return fail(ErrorKind::UnexpectedValueField, "Missing field 'end'");
        auto depth = block.find_string("depth");    if (!depth || depth->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'depth'");

        // take the stringified depth field as a numeric so we can assert correct ordering etc
        auto num = utl::string_view_to_size_t(*depth); if (!num) return add_fail_context(num, "Bad field 'depth'");

        frame.blocks_.emplace_back(
            Block::Key{
                .start = std::string{*start}, 
                .end = std::string{*end}, 
                .depth = *num},

            VTree{} // filled later
        );
    }

    return frame;

}



}
