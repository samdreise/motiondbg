#include <string>
#include "debug_engine/state/gdb_interface.h"
#include "debug_engine/state/frame_handler.h"
#include "debug_engine/state/var_tracker.h"
#include "shared/error_log.h"


int main() {

    ErrorHandler error_handler;

    mdbg::Interface gdb(error_handler);

    mdbg::FrameHandler frame_handler(gdb);
    mdbg::VarTracker var_tracker(gdb);



    auto start = gdb.start("target");


    gdb.request_command("-break-insert depth1", nullptr);
    gdb.request_command("-break-insert depth2", nullptr);
    gdb.request_command("-break-insert depth3", nullptr);

    gdb.request_exec_command("-exec-run");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-continue");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-continue");
    gdb.pump_until_idle();

    gdb.request_exec_command("-exec-continue"); // line 25
    gdb.pump_until_idle();

    gdb.request_exec_command("-exec-continue");
    gdb.pump_until_idle();


    return 0;
}
