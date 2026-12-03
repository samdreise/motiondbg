#include <chrono>
#include <iostream>
#include <thread>
#include "debug_engine/mi3_parsing/parse_tree.h"
#include "utils/string_helpers.h"
#include "test_mi_line_sender.h"
#include "debug_engine/mi3_parsing/record.h"

//using namespace std::chrono_literals;




using namespace dbg::mi;
int main() {
    /*
    const std::string_view tests[] = {
        R"("\"hello\"",rest)",     // escaped quotes inside
        R"("C:\\dir\\",rest)",     // ends in an escaped backslash: \\ then the real closing "
        R"("",rest)",              // empty string
        R"("no closing quote)",    // malformed -> nullopt
    };
    */

    std::string line = R"(2^done,numchild="1",children=[child={name="var1.public",exp="public",numchild="4",value="",thread-id="1"}],has_more="0")";
    Record record = classify_line(line);

    RecordParser record_parser(record, "done,");
    record_parser.take_svkey_value();
    record_parser.take_svkey_value();

    

    




}


