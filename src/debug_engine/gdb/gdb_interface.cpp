#include "debug_engine/gdb/gdb_interface.h"

#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg {

using Clock = std::chrono::steady_clock;

bool GdbInterface::start(const std::string executable) {

    if (!gdb_.start(executable)) return false;

    Callback callback = [](const mi::Record& record) {
        auto s = mi::record_response_status_ok(record, "done,");
        if (!s) {
            utl::trace("ERROR - Invalid response from gdb, form: {} ", record.response);
        } else {
            utl::trace("OK - Valid response from gdb, form: {}", record.response);
        }
    };

    request_command({"-break-insert main", callback});
    request_command({"-exec-run", [](const mi::Record& record) {
        std::string_view sv = record.response;
        sv.remove_prefix(record.cursor);

        if (utl::consume_key(sv, "running")) {
            utl::trace("OK - Debugged program is running - recieved: {}", record.response);
        }
    }});

    return true; // commands are queued; the next pump() sends them
}


void GdbInterface::request_command(CallbackCommand callback_command) {
    size_t token = token_++;

    // track EVERY token, even with no callback, so idle() knows a reply is still outstanding
    pending_callback_events_.emplace(token, std::move(callback_command.callback));
    command_send_queue_.emplace_back(std::move(callback_command.command.args), token);
}


void GdbInterface::send_commands() {
    for (const auto& command : command_send_queue_) {
        if (!gdb_.send_command(command.args, command.token)) {
            utl::trace("GDBINTERFACE: send failed (gdb gone?) - dropping: {}", command.args);
            pending_callback_events_.erase(*command.token); // nobody will ever answer it
        }
    }
    command_send_queue_.clear();
}


void GdbInterface::handle_response(const mi::Record& record) {
    if (record.token) {
        auto it = pending_callback_events_.find(*record.token);
        if (it != pending_callback_events_.end()) {
            // take the callback out BEFORE calling it: the callback is free to request_command()
            // (which modifies this map) without us holding an iterator into it
            Callback callback = std::move(it->second);
            pending_callback_events_.erase(it);
            if (callback) callback(record);
            return;
        }
    }

    // untokened (async/stream) or unknown token: future home of *stopped / =thread-created handling
}


void GdbInterface::pump() {
    send_commands();                 // anything queued since last pump (incl. by callbacks)

    gdb_.drain_records(responses_);      // grab everything the reader thread collected
    for (const mi::Record& record : responses_) {
        handle_response(record);
    }
    responses_.clear();

    send_commands();                 // follow-ups requested by callbacks go out immediately
}

bool GdbInterface::idle() const {
    return command_send_queue_.empty() && pending_callback_events_.empty();
}


bool GdbInterface::pump_until_idle(std::chrono::milliseconds timeout) {
    const auto deadline = Clock::now() + timeout;

    while (true) {
        pump();
        if (idle()) return true;

        // sleep until the reader thread has something for us (or deadline / gdb died)
        if (!gdb_.wait_for_records(deadline)) return false;
    }
}


void GdbInterface::request_locals() {
    stack_handler_.request_locals();
}

} // namespace dbg
