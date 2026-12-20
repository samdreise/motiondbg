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
    FrameStack& frames() { return gdb_.frames; }

    Result<> on_frame_keys_listed(const mi::Response& response);
    
};




}
