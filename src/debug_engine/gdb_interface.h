#pragma once


#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include <variant>
#include <optional>
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/gdb_handler.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include <map>
#include <unordered_set>
#include "debug_engine/command_template.h"
#include "debug_engine/stack.h"

using namespace std::chrono_literals;    
namespace dbg {


class GdbInterface {

    friend class GdbHandler;

public:

    GdbInterface() : stack_handler_(*this) {}
    
    bool start(const std::string executable);

    void request_command(CallbackCommand callback_command);

    bool send_commands();
    
    void get_responses();
    void process_responses();
    
    bool get_locals();



    /*
     * @brief - stop program execution until either all functions being waited on are read or <timeout>ms
     * have elapsed - gdb pwobabwy bwoken :(
     *
     * @param tokens - list of { 33, 55, 12 } token ID's corresponding to the sent commands and their respective awaited MI respones
     *
     * @param timeout - maximum blocking wait length ( returns false )
     *
     * @retval - true IFF all responses arrived within timeout ms of call
    */
    bool blocking_get_responses(std::chrono::milliseconds timeout = 3000ms);

private:

    GdbHandler gdb_;
    StackHandler stack_handler_;


    std::vector<Command> command_send_queue_;   // holds unsent commands which are then sent all at once which can then be sent with a send_commands() call so we don't hang off a response

    std::vector<mi::Record> command_responses_; // the mi::Records returned from gdb_

    std::map<size_t, Callback> pending_callback_events_; // actions to do once corresponding mi::Record response is returned

    size_t token_ = 1;

    bool hang_ = true;

};



} // namespace dbg
