#include <iostream>
#include <format>
#include <string>
#include "debug_engine/gdb/gdb_handler.h"
#include "debug_engine/gdb/variable_nodes.h"
#include "debug_engine/state/gdb_interface.h"
#include "shared/error_log.h"
#include "shared/logging.h"
#include "debug_engine/state/var_handler.h"




int main() {

    ErrorHandler error_handler;
    mdbg::Interface gdb(error_handler);
    mdbg::VarHandler varhandler(gdb);

    auto r = gdb.start("debug_target/target");

    gdb.request_command("-enable-pretty-printing", nullptr);
    gdb.request_command("-break-insert main", nullptr);
    gdb.request_command("-exec-run", nullptr);
    gdb.pump_until_idle();
    gdb.request_command("-exec-next", nullptr);
    gdb.pump_until_idle();
    varhandler.print();
    gdb.request_command("-exec-next", nullptr);
    gdb.pump_until_idle();
    gdb.request_command("-exec-next", nullptr);
    gdb.pump_until_idle(); 
    varhandler.print();
    gdb.request_command("-exec-next", nullptr);
    gdb.pump_until_idle();
    varhandler.print();

    gdb.request_command("-exec-next", nullptr);
    gdb.pump_until_idle();
    varhandler.print();
    return 0;
}
