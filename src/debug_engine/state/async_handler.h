#pragma once
#include <fstream>
#include <string>
#include <iostream>
#include <vector>
#include "debug_engine/gdb/mi_record_parser.h"


namespace dbg {
class GdbInterface;

class AsyncHandler { public:
    explicit AsyncHandler(GdbInterface& gdb) : gdb_(gdb) {
        ignored_events_.open("logs/ignored_async_events.txt");
        handled_events_.open("logs/handled_async_events.txt");
        unexpected_events_.open("logs/unexpected_response_logs.txt");
    }

    
    void log_unexpected(const mi::Response& response);
    void dispatch(const mi::Response& response);

    void on_stopped(const mi::Response& response);


    ~AsyncHandler() {
        if (caught_unexpected_) std::cout << "###########CAUGHT UNEXPECTED RESPONSE FROM GDB - CHECK 'logs/unexpected_response_logs.txt'#####################\n";
    }

private:
    GdbInterface& gdb_;
    std::ofstream ignored_events_;
    std::ofstream handled_events_;
    std::ofstream unexpected_events_;

    bool caught_unexpected_;

};



}
