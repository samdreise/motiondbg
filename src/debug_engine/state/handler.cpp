#include "handler.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "utils/trace.h"

namespace dbg {

Handler::Handler(const char* handler_type, GdbInterface& gdb): type(handler_type), gdb_(gdb) { gdb_.add_handler(*this); }


void Handler::request_command(std::string& command, ResponseCallback callback) {
    gdb_.request_command(command, [this, &command, callback = std::move(callback)](const mi::Response& response) {
        if (response.ok()) { 
            if (callback) callback(response); 
        }
    });
}

void Handler::on_response_error(const char* args, const mi::Response& response) {
    if (response.status_code() == mi::Response::StatusCode::Error) {
        utl::trace("\n[{}] '{}' failed: {}\n", type, args, response.error_message());
    } else {
        utl::trace("\n[{}] '{}' got an unexpected response: {}\n", type, args, response.get_record().line);
    }
}




} // namespace dbg
