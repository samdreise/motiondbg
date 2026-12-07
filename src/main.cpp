#include <iostream>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/mi_records.h"
#include "test_mi_line_sender.h"


int main() {

    TestMiLineSender sender("src/reclines.txt");

    dbg::mi::Response response{ dbg::mi::Record{ sender.gets() } };

    if (!response.ok()) {
        std::cout << "failed to parse: " << response.get_record().line << '\n';
        return 1;
    }

    response.print();

    if (const dbg::mi::Value* bkpt = response.find("bkpt")) {
        if (const dbg::mi::Value* line = bkpt->find("line")) {
            std::cout << "\nbreakpoint is on line " << *line->as_string() << '\n';
        }
    }

    //gdb.add_test_reponse_to_command(record);
    //gdb.print_locals();


    return 0;
}
