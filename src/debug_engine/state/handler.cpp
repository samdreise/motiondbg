#include "handler.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "utils/trace.h"

namespace dbg {

Handler::Handler(const char* n, GdbInterface& g): name(n), gdb_(g) { gdb_.add_handler(*this); }


void Handler::request(const char* args, ResponseCallback callback) {
    gdb_.request_command(args, [this, args, callback = std::move(callback)](const mi::Response& response) {
        if (response.ok()) { 
            if (callback) callback(response); 
        }
    });
}

void Handler::on_response_error(const char* args, const mi::Response& response) {
    if (response.status_code() == mi::Response::StatusCode::Error) {
        utl::trace("\n[{}] '{}' failed: {}\n", name, args, response.error_message());
    } else {
        utl::trace("\n[{}] '{}' got an unexpected response: {}\n", name, args, response.get_record().line);
    }
}




} // namespace dbg
