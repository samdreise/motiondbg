#pragma once

#include <map>
#include "handler.h"
#include "error.h"
#include "debug_engine/gdb/frame_symbols.h"



namespace mdbg {

class FrameHandler : public Handler 
{
public:
    explicit FrameHandler (Interface& gdb) :  Handler("FrameHandler", gdb) {}

    void on_stopped() override;
       

private:
    std::map<Frame::Key, Frame> frames_;
};




}
