#pragma once

#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "debug_engine/gdb/callback_commands.h"
#include "debug_engine/gdb/gdb_handler.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/program_state/stack.h"

using namespace std::chrono_literals;
namespace dbg {

class GdbInterface {

    friend class GdbHandler;

public:

    GdbInterface() : stack_handler_(*this) {}

    bool start(const std::string executable);

    void request_command(CallbackCommand callback_command);
    void add_test_reponse_to_command(mi::Record record);

    // Non-blocking. Call once per loop iteration: sends queued commands,
    // drains whatever gdb has said, and runs the matching callbacks.
    void pump();

    // True when nothing is queued to send and no response is outstanding.
    bool idle() const;

    // For tests / before the app loop exists: pump until idle() or timeout.
    bool pump_until_idle(std::chrono::milliseconds timeout = 3000ms);

    void request_locals();
    void print_locals() { stack_handler_.print_locals(); }

private:

    void send_commands();
    void handle_response(mi::Record& record);


    GdbHandler gdb_;
    StackHandler stack_handler_;

    std::vector<Command> command_send_queue_;   // holds unsent commands which are then sent all at once which can then be sent with a send_commands() call so we don't hang off a response
    std::vector<mi::Record> responses_; // records drained this pump, reused so its capacity sticks around

    // every active token corresponding to an action to take when it's response arrives (can be nullptr action)
    std::map<size_t, Callback> pending_callback_events_;

    size_t token_ = 1;

};

} // namespace dbg
