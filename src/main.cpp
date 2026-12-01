#include <iostream>
#include "debug_engine/gdb_interface.h"
#include "debug_engine/gdb_handler.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/stack.h"
#include <thread>

using namespace std::chrono_literals;





int main () {


    dbg::GdbInterface gdbmi;
    gdbmi.start("debug_target/target");
    gdbmi.get_locals();
    gdbmi.send_commands();
    gdbmi.blocking_get_responses();
    gdbmi.process_responses();
    


    return 0;
}
