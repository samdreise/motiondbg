#pragma once

#include <map>
#include "handler.h"
#include "error.h"
#include "debug_engine/gdb/frame_symbols.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/error.h"



namespace mdbg {

class FrameHandler : public Handler 
{
public:
    explicit FrameHandler (Interface& gdb) :  Handler("FrameHandler", gdb) {}

    void on_stopped() override;
       

private:
    CallStack& stack() { return gdb_.callstack; }

    Result<> on_frame_keys_listed(const mi::Response& response);

    void request_frame_blocks(const Frame::Key& key, size_t level);
    Result<> on_frame_blocks_listed(const mi::Response& response, const Frame::Key& key);

};




}
