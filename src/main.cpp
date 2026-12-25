#include <string>
#include "mdbg/interface.h"
#include "mdbg/session/frame_tracker.h"
#include "mdbg/session/var_tracker.h"
#include "mdbg/format/error/error_log.h"


int main() {

    ErrorHandler error_handler;

    mdbg::Interface gdb(error_handler);

    mdbg::FrameHandler frame_handler(gdb);
    mdbg::VarTracker var_tracker(gdb);



    auto start = gdb.start("target");


    gdb.request_command("-break-insert main", nullptr);
    gdb.request_command("-break-insert math_function", nullptr);
    gdb.request_command("-break-insert target.cpp:14", nullptr);
    gdb.request_command("-break-insert double_a_number", nullptr);

    gdb.request_exec_command("-exec-run");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-continue");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-continue");
    gdb.pump_until_idle();

    gdb.request_exec_command("-exec-continue"); // line 25
    gdb.pump_until_idle();



    return 0;
}
