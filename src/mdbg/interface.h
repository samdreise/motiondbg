#pragma once

#include <chrono>
#include <map>
#include <string>
#include <vector>
#include <functional>


#include "mdbg/mi/parser.h"
#include "mdbg/bridge/gdb_bridge.h"
#include "mdbg/state/variable.h" // vnode
#include "mdbg/format/error/error.h"
#include "mdbg/format/error/error_log.h"
#include "mdbg/state/stop_event.h"
#include "mdbg/format/logging/logging.h"
#include "mdbg/state/frame.h"


namespace mdbg {

class Handler;

using ResponseCallback = std::function<Result<void>(const mi::Response&)>;



class Interface {
public:

    Interface(ErrorHandler& error_handler_) :  bridge_(error_handler_), error_h_(error_handler_), log_("Interface", "interface_logs.txt") {
    }

    Result<> start(const char* executable);

    void add_handler(Handler& handler) { 
        handlers_.push_back(&handler); 
    }
    void remove_handler(Handler& handler) { std::erase(handlers_, &handler); }

    void request_command(std::string command, ResponseCallback callback);
    void request_exec_command(std::string command);

    size_t pump();        // nonblocking drain of all gdb responses and triggers matching callback execution
    bool idle() const;  // true when nothing is queued to send, there are no awaited respones and the target isn't running
    bool pump_until_idle(std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)); // tests / startup only (outside of program loop)


    void report_error(const Error& error) { error_h_.report(error); }
    std::ostream& log_os() { return log_.os(); }


    const std::optional<StopEvent>& stop_event() const { return stop_event_; }


    CallStack callstack;

private:
    std::optional<StopEvent> stop_event_;

    struct Pending {
        std::string command;
        size_t token;
    };

    void send_commands();

    void dispatch(const mi::Response& response);



    void dispatch_async(const mi::Response& response);
    void log_unexpected_response(const mi::Response& response);
    void on_stopped(const mi::Response& response);

    // callback commands
    Result<> on_exec_confirmation(const mi::Response& response);






    // frame updating
    void request_current_frame_keys();
    void request_frame_blocks(const Frame::Key& key, size_t level);
    void update_top_frame();

    Result<> on_frame_keys_listed(const mi::Response& response);        // 1
    Result<> on_frame_blocks_listed(const mi::Response& response, const Frame::Key& key);





    std::vector<Pending> send_queue_; // dumped on send_commands()

    std::vector<mi::Record> inbox_; // records drained this pump
    std::map<size_t, ResponseCallback> pending_; // all current tokens corresponding to an action to take when the respective response arrives

    GdbBridge bridge_;

    std::vector<Handler*> handlers_;

    ErrorHandler& error_h_;

    StatusLogger log_;

    size_t next_command_token_ = 1;
    bool target_running_ = false; // true if ^running, cleared by *stopped - pump_until_idle() waits for stop
};


} // namespace mdbg
