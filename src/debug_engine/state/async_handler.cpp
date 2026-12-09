#include "async_handler.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "gdb_interface.h"
#include "utils/trace.h"

namespace dbg {

void AsyncHandler::dispatch(const mi::Response& response) {
    if (*response.get_async_class() != mi::AsyncClass::Other) {
            switch(*response.get_async_class()) {
                case mi::AsyncClass::Stopped: on_stopped(response);
            }
            handled_events_ << response.get_record().line << "\n";
            response.print(handled_events_);
            handled_events_ << "\n\n";
        return;
    }

    ignored_events_ << response.get_record().line + "\n";
}

void AsyncHandler::on_stopped(const mi::Response& response) {
    utl::trace("PROGRAM STOPPED!");
    gdb_.on_stopped();
}

void AsyncHandler::log_unexpected(const mi::Response& response) {
    caught_unexpected_ = true;
    unexpected_events_ << response.get_record().line << "\n";
}



}

