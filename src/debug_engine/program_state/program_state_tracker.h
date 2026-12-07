/*
*
*
*
*
*
*
*/
#pragma once
#include "debug_engine/mi3_parsing/record_parser.h"



namespace dbg {

struct BreakPoint {

    std::string file;
    std::string fullname;
    std::string func;

    size_t line;
    size_t number;
    size_t times;

    BreakPoint(const mi::RecordParser& parsed_record);
};

class GdbInterface;

class ProgramStackTracker {
public:
    explicit ProgramStackTracker(GdbInterface& gdb_interface) : gdb_interface_(gdb_interface) {}

    


private:
    GdbInterface& gdb_interface_;

};



}
