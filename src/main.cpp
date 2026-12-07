#include <chrono>
#include <iostream>
#include <thread>
#include "debug_engine/gdb/callback_commands.h"
#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/record_parser.h"
#include "utils/string_helpers.h"
#include "test_mi_line_sender.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/kv_node.h"
#include "debug_engine/program_state/program_state_tracker.h"
//using namespace std::chrono_literals;




using namespace dbg::mi;
int main() {
        
    TestMiLineSender sender("src/reclines.txt"); //defined in CMakeLists
    Record record = classify_line(sender.gets());

    RecordParser parsed_record(record, "done,");
    
    parsed_record.print_tree();

    dbg::BreakPoint bkpt(parsed_record);



    
    

    //gdb.add_test_reponse_to_command(record);
    //gdb.print_locals();
    
    
    return 0;
}


