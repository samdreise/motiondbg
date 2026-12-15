#include "debug_engine/gdb/mi_records.h"
#include "shared/error.h"

namespace mdbg::mi {

Result<Record> Record::from(std::string miline) {
    if (miline.empty()) return fail(ErrorKind::BadMiLine, "Attempted to convert empty miline to record");


    Record record { .type       = RecordType::Other,
                    .token      = std::nullopt,
                    .line       = std::move(miline),  // record owns the line to avoid nasty bugs
                    .cursor_    = 0};


    if (record.line == "(gdb)" || record.line == "(gdb) ") { record.type = RecordType::Prompt; return record; }

    // if there is a token it comes through in pos[0] of the record and is a digit
    // ie 12^done or 32=thread-created
    size_t i = 0;
    size_t n = 0;

    // using char arithmatic to detect integer digits
    while (i < record.line.size() &&
           record.line[i] >= '0'  &&
           record.line[i] <= '9'  )
    {
        n = n * 10 + static_cast<size_t>(record.line[i] - '0');
        i++;
    }

    if (i == record.line.size()) return record; // nothing but digits -> { RecordType::Other, no token, body = whole line }

    switch (record.line[i]) {
        case '^': record.type = RecordType::Result;      break;
        case '*': record.type = RecordType::ExecAsync;   break;
        case '=': record.type = RecordType::NotifyAsync; break;
        case '+': record.type = RecordType::StatusAsync; break;
        case '~': record.type = RecordType::Console;     break;
        case '@': record.type = RecordType::Target;      break;
        case '&': record.type = RecordType::Log;         break;
        default:
            return record;  //  ie debugged program printing "Hello world" so output is { RecordType::Other, no token, "Hello world" }
    }

    if (i > 0) record.token = n;   // token only applicable for records of valid type
    record.cursor_ = i + 1;        // skip the token digits and the type char

    return record; 
}

} // namespace mdbg::mi
