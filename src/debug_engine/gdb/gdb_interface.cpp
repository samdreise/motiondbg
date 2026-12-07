#include "debug_engine/gdb/gdb_interface.h"
#include <iostream>
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg {

using Clock = std::chrono::steady_clock;

void GdbInterface::request_command(CallbackCommand callback_command) {
    size_t token = token_++;

    // track EVERY token, even with no callback, so idle() knows a reply is still outstanding
    pending_callback_events_.emplace(token, std::move(callback_command.callback));
    command_send_queue_.emplace_back(std::move(callback_command.command.args), token);

}

void GdbInterface::send_commands() {
    for (const auto& command : command_send_queue_) {
        if (!gdb_.send_command(command.args, command.token)) {
            utl::trace("[ERROR] - GdbInterface::send_commands >> send failed (gdb gone?) - dropping: {}", command.args);

            pending_callback_events_.erase(*command.token); // nobody will ever answer it
        }
    }
    command_send_queue_.clear();
}

void GdbInterface::add_test_reponse_to_command(mi::Record record) {
    responses_.emplace_back(std::move(record));
}

void GdbInterface::handle_response(mi::Record& record) {
    if (record.token) {
        auto it = pending_callback_events_.find(*record.token);
        if (it != pending_callback_events_.end()) {
            Callback callback = std::move(it->second);
            pending_callback_events_.erase(it);

            if (callback) callback(record);

            return;
        }
    }
}

void GdbInterface::pump() {
    send_commands();                 // anything queued since last pump (incl. by callbacks)

    gdb_.drain_records(responses_);      // grab everything the reader thread collected
    for (mi::Record& record : responses_) {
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

        // sleep until read thread returns
        if (!gdb_.wait_for_records(deadline)) return false;
    }
}


} // namespace dbg
