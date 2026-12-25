#include "mdbg/format/logging/logging.h"
#include "mdbg/utils/string_helpers.h"


// "Result<> mdbg::GdbBridge::send_command(const std::string&, int)" -> "send_command"
std::string_view StatusLogger::extract_function_name(std::string_view sv) {
    sv = sv.substr(0, sv.find('(')); // drop the parameter list, as it can contain ':' and ' ' too

    while (!sv.empty()) { // drop the return type
        if (!utl::find_and_consume_char(sv, ' ')) break;
    }

    while (!sv.empty()) { // drop the namespaces / class names
        if (!utl::find_and_consume_char(sv, ':')) break;
    }

    return sv;
}
