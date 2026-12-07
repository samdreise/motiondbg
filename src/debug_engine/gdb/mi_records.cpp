#include "debug_engine/gdb/mi_records.h"

namespace dbg::mi {

Record::Record(std::string mi_line) : line(std::move(mi_line)) {
    if (line.empty()) return;
    if (line == "(gdb)" || line == "(gdb) ") { type = RecordType::Prompt; return; }

    // if there is a token it comes through in pos[0] of the record and is a digit
    // ie 12^done or 32=thread-created
    size_t i = 0;
    size_t n = 0;

    // using char arithmatic to detect integer digits
    while (i < line.size() &&
           line[i] >= '0'  &&
           line[i] <= '9'  )
    {
        n = n * 10 + static_cast<size_t>(line[i] - '0');
        i++;
    }

    if (i == line.size()) return; // nothing but digits -> { RecordType::Other, no token, body = whole line }

    switch (line[i]) {
        case '^': type = RecordType::Result;      break;
        case '*': type = RecordType::ExecAsync;   break;
        case '=': type = RecordType::NotifyAsync; break;
        case '+': type = RecordType::StatusAsync; break;
        case '~': type = RecordType::Console;     break;
        case '@': type = RecordType::Target;      break;
        case '&': type = RecordType::Log;         break;
        default:
            return;  //  ie debugged program printing "Hello world" so output is { RecordType::Other, no token, "Hello world" }
    }

    if (i > 0) token = n;   // token only applicable for records of valid type
    cursor_ = i + 1;    // skip the token digits and the type char
}

} // namespace dbg::mi
