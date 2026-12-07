#include "debug_engine/program_state/stack.h"

#include <iostream>

#include "debug_engine/gdb/callback_commands.h"
#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/key_value_print.h"
#include "debug_engine/mi3_parsing/record_parser.h"
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg {


void StackHandler::request_locals() {

    Callback callback = [this](mi::Record& record) {
        on_locals_listed(record);
    };

    gdb_interface_.request_command({"-stack-list-locals --no-values", callback});
}

void StackHandler::on_locals_listed(mi::Record& record) {
    mi::RecordParser parsed_record(record, "done,");
    
    parsed_record.print_tree();
    
}

void StackHandler::request_var_create(const std::string& local_name) {

    Callback callback = [this, local_name](const mi::Record& record) {
    };

    gdb_interface_.request_command({"-var-create - * " + local_name, callback});
}






// commments

/*
size_t Stack::get_local_root_var_index(std::string& name) {
    for (const auto& var : locals) {
        std::string& var_name =
    }
}
*/



void StackHandler::print_locals() {

}

} // namespace dbg
