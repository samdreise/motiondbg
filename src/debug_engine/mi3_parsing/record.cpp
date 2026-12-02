#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"

namespace dbg::mi {

Record classify_line(std::string line) {

    Record record;

    record.type = RecordType::Other; //default case = other
    record.response = line;
    record.token = std::nullopt;
   

    if (line == "(gdb)" || line == "(gdb) ") {
        record.type = RecordType::Prompt;
        return record;
    }
    
    // if there is a token it comes through in pos[0] of the record and is a digit
    // ie 12^done or 32=thread-created
    size_t i = 0;
    size_t token = 0;
    
    // using char arithmatic to detect integer digits
    while (i < line.size() &&
           line[i] >= '0'  &&
           line[i] <= '9'  )
    {
        token = token * 10 + static_cast<size_t>(line[i] - '0');
        i++;
    }

    if (i == line.size()) { // nothing but digits
        return record; // not a record so returning as { RecordType::Other, "<raw_record contents>", NO_TOKEN }
    }

    switch (line[i]) {
        case '^': record.type = RecordType::Result;      break;
        case '*': record.type = RecordType::ExecAsync;   break;
        case '=': record.type = RecordType::NotifyAsync; break;
        case '+': record.type = RecordType::StatusAsync; break;
        case '~': record.type = RecordType::Console;     break;
        case '@': record.type = RecordType::Target;      break;
        case '&': record.type = RecordType::Log;         break;
        default:
            return record;   //  ie debugged program printing "Hello world" so output is { RecordType::Other, "Hello world" -1 }
    }
    
    record.cursor = 1; // always pops the front '^' etc off
    if (i > 0) {
        record.token = token;
        record.cursor += i;
    }

    return record;

}

std::string_view Record::start() const {
    std::string_view sv = response;
    sv.remove_prefix(cursor);
    return sv;
}



std::optional<std::string_view> record_response_status_ok(const Record& record, std::string key) { 
    std::string_view sv = record.start();

    if (!utl::consume_key(sv, key)) return std::nullopt;

    return sv;
}



} // namespace dbg::mi
