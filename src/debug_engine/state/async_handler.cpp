#include "async_handler.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "gdb_interface.h"
#include "utils/trace.h"

namespace mdbg {

void AsyncHandler::dispatch(const mi::Response& response) {
    log_.log("{}", response.get_line());
}

void AsyncHandler::on_stopped(const mi::Response& response) {
    interface_.on_stopped();
}

void AsyncHandler::log_unexpected(const mi::Response& response) {

}



}

