#pragma once

#include <chrono>
#include <map>
#include <string>
#include <vector>
#include <functional>


#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/gdb_handler.h"
#include "debug_engine/gdb/variable_objects.h" // vnode
#include "debug_engine/state/async_handler.h"
#include "shared/error.h"
#include "shared/error_log.h"

namespace dbg {

class Handler;

using ResponseCallback = std::function<Result<void>(const mi::Response&)>;



class GdbInterface {
public:

    struct State {
        VNodeTree locals;
    };

    GdbInterface(ErrorHandler& error_handler_) :  gdb_h_(error_handler_), async_h_(*this), error_h_(error_handler_), log_("GdbInterface", "gdb_interface_logs.txt") {}

    Result<> start(const char* executable);


    void request_command(std::string command, ResponseCallback callback);

    void add_handler(Handler& handler);
    void remove_handler(Handler& handler);

    size_t pump();        // nonblocking drain of all gdb responses and triggers matching callback execution
    bool idle() const;  // true when nothing is queued to send, there are no awaited respones and the target isn't running
    bool pump_until_idle(std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)); // tests / startup only (outside of program loop)

    void on_stopped();
    
    State state;

    void callback_count();
    
private:

    struct Pending {
        std::string command;
        size_t token; 
    };

    void send_commands();
    void dispatch(const mi::Response& response); 

    std::vector<Pending> send_queue_; // dumped on send_commands()
    
    std::vector<mi::Record> inbox_; // records drained this pump
    std::map<size_t, ResponseCallback> pending_; // all current tokens corresponding to an action to take when the respective response arrives

    GdbHandler gdb_h_;
    AsyncHandler async_h_;
    std::vector<Handler*> handlers_;
    ErrorHandler& error_h_;
    StatusLogger log_;

    size_t next_token_ = 1;
    bool target_running_ = false; // true if ^running, cleared by *stopped - pump_until_idle() waits for stop

};

} // namespace dbg
