#include <string>
#include "debug_engine/state/gdb_interface.h"
#include "shared/error_log.h"
#include "debug_engine/state/var_tracker.h"



int main() {

    ErrorHandler error_handler;
    mdbg::Interface gdb(error_handler);

    mdbg::VarTracker var_tracker{ gdb };

    auto start = gdb.start("debug_target/target");
    gdb.request_command("-break-insert main", nullptr);
    gdb.request_exec_command("-exec-run");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-next");
    gdb.pump_until_idle();
    gdb.request_exec_command("-exec-next");
    gdb.pump_until_idle();

    gdb.request_exec_command("-exec-next"); // line 25
    gdb.pump_until_idle();

    gdb.request_exec_command("-exec-next");
    gdb.pump_until_idle();


    return 0;
}
