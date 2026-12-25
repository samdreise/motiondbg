#include "mdbg/session/handler.h"
#include "mdbg/mi/parser.h"
#include "mdbg/format/error/error.h"

namespace mdbg {

Handler::Handler(const char* handler_type, Interface& gdb): type(handler_type), gdb_(gdb), log_os_(gdb.log_os()) { gdb_.add_handler(*this); }


void Handler::request_command(std::string command, ResponseCallback callback) {
    std::string command_copy = command; // Taken by copy so the lambda may keep its own copy for error messages

    gdb_.request_command(std::move(command), [this, command = std::move(command_copy), callback = std::move(callback)](const mi::Response& response) -> Result<> {
        if (!response.ok())
            return fail(ErrorKind::BadMiLine, "[{}] could not parse gdb's reply to '{}': {}", type, command, response.get_record().line);

        if (response.get_result_class() == mi::ResultClass::Error)
            return fail(ErrorKind::GdbCommandFailed, "[{}] '{}' failed: {}", type, command, response.error_message());

        if (!callback) return {};

        auto result = callback(response);
        if (!result) return add_fail_context(result, "[{}] handling reply to '{}'", type, command);

        return {};
    });
}


} // namespace mdbg
