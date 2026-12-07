#include "program_state_tracker.h"
#include "debug_engine/mi3_parsing/record_parser.h"
#include "debug_engine/gdb/gdb_interface.h"
#include "utils/string_helpers.h"


namespace dbg {

BreakPoint::BreakPoint(const mi::RecordParser& parsed_record) {
    const auto& bkpt = parsed_record.get().find("bkpt");

    file = *bkpt->find("file")->as_string();
    fullname = *bkpt->find("fullname")->as_string();
    func = *bkpt->find("func")->as_string();

    line = utl::string_view_to_size_t(*bkpt->find("line")->as_string());
    number = utl::string_view_to_size_t(*bkpt->find("number")->as_string());
    times = utl::string_view_to_size_t(*bkpt->find("times")->as_string());
}





}






