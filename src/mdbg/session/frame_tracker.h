#pragma once

#include <map>
#include "mdbg/bridge/handler.h"
#include "mdbg/format/error/error.h"
#include "mdbg/state/frame.h"
#include "mdbg/mi/parser.h"
#include "mdbg/format/error/error.h"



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
