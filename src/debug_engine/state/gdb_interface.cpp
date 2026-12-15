#include "debug_engine/state/gdb_interface.h"
#include "async_handler.h"
#include <iostream>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/state/handler.h"
#include "utils/trace.h"


namespace mdbg {

using Clock = std::chrono::steady_clock;

Result<> Interface::start(const char* executable) {
    return gdb_h_.start(executable); //TODO - should catch failure here and log it
}


void Interface::request_command(std::string command, ResponseCallback callback) {
    const size_t token = next_token_++; // before increment
    pending_.emplace(token, std::move(callback));

    send_queue_.emplace_back(Pending{ .command = std::move(command), .token = token});
}

void Interface::add_handler(Handler& handler) {
    handlers_.push_back(&handler);
}

void Interface::remove_handler(Handler &handler) {
    std::erase(handlers_, &handler);
}

void Interface::send_commands() {
    for (const Pending& p : send_queue_) {

        auto sent = gdb_h_.send_command(p.command, p.token);
        if (!sent) {
            error_h_.report(add_fail_context(sent, "Could not send '{}'", p.command).error());
            pending_.erase(p.token); // will not get a response
        }
        
    }

    send_queue_.clear();
}

size_t Interface::pump() {
    send_commands();

    gdb_h_.drain_records(inbox_);

    for (mi::Record& record : inbox_) {
        const mi::Response response{std::move(record)};
        dispatch(response);
    }

    size_t drained = inbox_.size();

    inbox_.clear();

    send_commands(); // send any commands requested by the ResponseCallbacks

    return drained;
}

void Interface::dispatch(const mi::Response& response) {
    if (response.status() == mi::Status::Null) return;

    if (response.type() == mi::RecordType::Result) {
        if (!response.token()) { async_h_.log_unexpected(response); return; }

        auto it = pending_.find(*response.token());
        if (it == pending_.end()) { async_h_.log_unexpected(response); return; }

        ResponseCallback callback = std::move(it->second);
        pending_.erase(it);

        if (response.get_result_class() == mi::ResultClass::Running) target_running_ = true;

        if (callback) {
            auto result = callback(response);
            if (!result) error_h_.report(result.error()); // top level callsite of a bad callback - logged here
        }
        return;
    }

    if (response.get_async_class()) { async_h_.dispatch(response); return; }

    async_h_.log_unexpected(response);

}


bool Interface::idle() const {
    return send_queue_.empty() && pending_.empty() && !target_running_; // nothing to do
}

bool Interface::pump_until_idle(std::chrono::milliseconds timeout) {
    const auto deadline = Clock::now() + timeout;
    size_t recieved = 0;
    while (true) {
        size_t drained = pump();
        recieved += drained;
        if (idle()) {
            log_.log("Recieved {} records from gdb subprocess", recieved);
            return true; // nothing to do occured before deadline
        }
        if (!gdb_h_.wait_for_records(deadline)) {
            return false; // read attempts took longer than the deadline meaning not all pending_ were handled - gdb gone?
        }
    }


}

void Interface::on_stopped() {
    target_running_ = false;
    for (const auto& handler : handlers_) {
        handler->on_stopped();
    }
}

void Interface::callback_count() {
    utl::trace("Interface::callback_count() >> current: {}", pending_.size());
}


} // namespace mdbg
