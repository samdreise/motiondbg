#include "debug_engine/gdb_interface.h"
#include "debug_engine/command_template.h"
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

#include <iostream>
#include <stdexcept>
#include <thread>
#include <cassert>


namespace dbg {

using namespace std::chrono_literals;
bool GdbInterface::start(const std::string executable) {

    if (!gdb_.start(executable)) return false;

    Callback callback = [](const mi::Record& record) {
        auto s = mi::take_response_status(record);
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

    if (!send_commands()) return false;
    if (hang_) {
        if (blocking_get_responses(3000ms)) {
            process_responses();
            utl::trace("Debugging from breakpoint main");
            return true;
        };
    }

    return false;

}


void GdbInterface::request_command(CallbackCommand callback_command) {

    Command& command = callback_command.command;

    size_t token = token_;
    token_++;

    if (callback_command.callback) { 
        utl::trace("GDBINTERFACE: Command requested - HAS CALLBACK - tokenID: {}", token);
        pending_callback_events_.emplace(token, callback_command.callback);
    }

    command_send_queue_.emplace_back(command.args, token);


}

bool GdbInterface::send_commands() {

    using namespace std::chrono_literals;
    utl::trace("GDBINTERFACE: SENDING ALL TO GDB");
    for (const auto& command : command_send_queue_) {
        while (!gdb_.send_command(command.args, command.token)) {
            std::this_thread::sleep_for(5ms);
        }
    }

    command_send_queue_.clear();

    return true;
}

void GdbInterface::get_responses() {
    gdb_.drain_records(command_responses_);
}

void GdbInterface::process_responses() {

    size_t cmd_count = command_responses_.size();
    size_t ignored = 0;

    for (const auto& record : command_responses_ ) {
        if (record.token) {
            auto it = pending_callback_events_.find(*record.token);
            assert(it != pending_callback_events_.end());   // token we passed should have a corresponding callback function

            Callback& callback = it->second;
            callback(record);
            pending_callback_events_.erase(it);
        } else {
            ignored++;
        }
    }
        
    command_responses_.clear();
    std::cout << "GdbInterface: Ignored " << ignored << "/" << cmd_count << " commands\n";

    
}




using Clock = std::chrono::steady_clock;
bool GdbInterface::blocking_get_responses(std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    utl::trace("GDBINTERFACE: BLOCKING_GET_RESPONSES:");
    for (const auto& [key, value] : pending_callback_events_) {
        utl::trace("\tWAITING ON TOKEN: {}", key);
    }

    size_t responses_recieved = 0;

    while(Clock::now() < deadline) { // don't wait forever
        const auto& records = gdb_.wait_drain_records(deadline);

        for (const auto& record : records) {
            if (!record.token) continue;

            auto it = pending_callback_events_.find(*record.token);
            if (it == pending_callback_events_.end()) continue; // stale record
            
            responses_recieved++;
            utl::trace("\tFOUND TOKEN: {}", *record.token);
            
        }

        auto begin = std::make_move_iterator(records.begin());
        auto end = std::make_move_iterator(records.end());
        command_responses_.insert(command_responses_.end(), begin, end);

        
        if (responses_recieved == pending_callback_events_.size()) {
            utl::trace("GDBINTERFACE: BLOCKING_GET_RESPONSES - ALL TOKENS FOUND\n");
            return true;
        } // all responses recieved
        

    }

    return false; // fell through while still waiting on a response

}


bool GdbInterface::get_locals() {
    request_command(stack_handler_.get_locals());

    send_commands();
    if (!blocking_get_responses()) return false;

    process_responses();

    send_commands();
    blocking_get_responses();

    stack_handler_.print_locals();

    return true;

}

} // namespace dbg




