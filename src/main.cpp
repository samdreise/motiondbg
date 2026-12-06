#include <chrono>
#include <iostream>
#include <thread>
#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/record_parser.h"
#include "utils/string_helpers.h"
#include "test_mi_line_sender.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/kv_node.h"
//using namespace std::chrono_literals;




using namespace dbg::mi;
int main() {

        
    TestMiLineSender sender("src/reclines.txt"); //defined in CMakeLists
    
    Record record = classify_line(sender.gets());
    
    RecordParser parsed_record(record, "done,");

    parsed_record.print_tree();


     
    return 0;


    




}


