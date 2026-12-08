#include <iostream>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/state/gdb_interface.h"
#include "debug_engine/state/stack_handler.h"
#include "test_mi_line_sender.h"
#include "debug_engine/gdb/variable_objects.h"

int main() {

    TestMiLineSender sender("src/reclines.txt");

    dbg::mi::Response response{ dbg::mi::Record{ sender.gets() } };

    if (!response.ok()) {
        std::cout << "failed to parse: " << response.get_record().line << '\n';
        return 1;
    }

    response.print();
    std::vector<std::string> locals;

    for (const auto& v : *response.find("locals")->as_list()) {

        locals.emplace_back(*v.as_string());
        
    }

    dbg::GdbInterface gdb;
    dbg::StackHandler stack(gdb);

    gdb.start("debug_target/target");

    gdb.request_command("-break-insert main", nullptr);
    gdb.request_command("-enable-pretty-printing", nullptr);
    gdb.request_command("-exec-run", nullptr);
    gdb.request_command("-exec-next", nullptr);
    gdb.request_command("-exec-next", nullptr);
    gdb.request_command("-exec-next", nullptr);
    gdb.request_command("-exec-next", nullptr);
    for (size_t i = 0; i < 12; i++) {
        gdb.request_command("-exec-next", nullptr);        
        gdb.pump_until_idle();
    }

    stack.get_locals();
    gdb.pump_until_idle();

    for (const auto& local : gdb.locals) {
        local.print();
        std::cout << "\n\n";
    }
    
    



    //gdb.add_test_reponse_to_command(record);
    //gdb.print_locals();


    return 0;
}
