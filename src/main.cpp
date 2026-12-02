#include <chrono>
#include <iostream>
#include <thread>
#include "utils/string_helpers.h"
#include "test_mi_line_sender.h"
#include "debug_engine/mi3_parsing/record.h"

//using namespace std::chrono_literals;




using namespace dbg::mi;
int main() {
    TestMiLineSender sender("tests/debug_engine/mi3_parsing/milines.txt");
    std::string s = sender.gets();
    
    sender.list();
    
    Record record = classify_line(s);

    auto sv = record_response_status_ok(record, "done,");
    if (!sv) {
        utl::trace("Record was malformed: {}", record.response);
        return 1;
    }

    utl::trace("Record good: {}", *sv);

    




}


