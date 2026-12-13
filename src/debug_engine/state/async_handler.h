#pragma once
#include <fstream>
#include <string>
#include <iostream>
#include <vector>
#include "debug_engine/gdb/mi_record_parser.h"
#include "shared/logging.h"


namespace dbg {
class GdbInterface;

class AsyncHandler { 
public:
    explicit AsyncHandler(GdbInterface& gdb) : gdb_(gdb), log_("AsyncHandler", "async_response_logs.txt") {
    }

    
    void dispatch(const mi::Response& response);

    void log_unexpected(const mi::Response& response);
    void on_stopped(const mi::Response& response);


    ~AsyncHandler() {
        if (caught_unexpected_) std::cout << "###########CAUGHT UNEXPECTED RESPONSE FROM GDB - CHECK 'logs/unexpected_response_logs.txt'#####################\n";
    }

private:
    GdbInterface& gdb_;
    StatusLogger log_;

    bool caught_unexpected_;

};



}
