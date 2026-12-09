#include "debug_engine/state/gdb_interface.h"
#include "async_handler.h"
#include <algorithm>
#include <iostream>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/state/handler.h"
#include "utils/trace.h"

namespace dbg {

using Clock = std::chrono::steady_clock;

bool GdbInterface::start(const char* executable) {
    return gdb_.start(executable);
}


void GdbInterface::request_command(std::string& command, ResponseCallback callback) {
    const size_t token = next_token_++; // before increment
    pending_.emplace(token, std::move(callback));

    send_queue_.emplace_back(Pending{ .command = std::move(command), .token = token});
}

void GdbInterface::add_handler(Handler& handler) {
    handlers_.push_back(&handler);
}

void GdbInterface::remove_handler(Handler &handler) {
    std::erase(handlers_, &handler);
}

void GdbInterface::send_commands() {
    for (const Pending& p : send_queue_) {

        if (!gdb_.send_command(p.command, p.token)) {
            utl::trace("\n[ERROR] GdbInterface::send_commands >> failed to send: {}\n", p.command);
            pending_.erase(p.token); // will not get a response
        }
        
    }

    send_queue_.clear();
}

void GdbInterface::pump() {
    send_commands();

    gdb_.drain_records(inbox_);

    for (mi::Record& record : inbox_) {
        const mi::Response response{std::move(record)};
        dispatch(response);
    }

    inbox_.clear();

    send_commands(); // send any commands requested by the ResponseCallbacks
}

void GdbInterface::dispatch(const mi::Response& response) {
    if (response.status() == mi::Status::Null) return;

    if (response.type() == mi::RecordType::Result) {
        if (!response.token()) { async_.log_unexpected(response); return; }

        auto it = pending_.find(*response.token());
        if (it == pending_.end()) { async_.log_unexpected(response); return; }

        ResponseCallback callback = std::move(it->second);
        pending_.erase(it);

        if (callback) callback(response);
        return;
    }

    if (response.get_async_class()) { async_.dispatch(response); return; }

    async_.log_unexpected(response);

}

void GdbInterface::dispatch_async(const mi::Response &response) {
    utl::trace("GdbInterface::dispatch_async() >> ok: {}", response.ok());
    response.print(std::cout);
}

bool GdbInterface::idle() const {
    return send_queue_.empty() && pending_.empty(); // nothing to do
}

bool GdbInterface::pump_until_idle(std::chrono::milliseconds timeout) {
    const auto deadline = Clock::now() + timeout;
    while (true) {
        pump();
        if (idle()) return true; // nothing to do occured before deadline
        if (!gdb_.wait_for_records(deadline)) return false; // read attempts took longer than the deadline meaning not all pending_ were handled - gdb gone?
    }
}

void GdbInterface::on_stopped() {
    for (const auto& handler : handlers_) {
        handler->on_stopped();
    }
}

void GdbInterface::callback_count() {
    utl::trace("GdbInterface::callback_count() >> current: {}", pending_.size());
}
} // namespace dbg
