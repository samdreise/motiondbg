#pragma once

#include <string>
#include "mdbg/mi/parser.h"
#include "mdbg/interface.h"

namespace mdbg {

class Handler {
public:
    virtual ~Handler() { gdb_.remove_handler(*this); }

    virtual void on_stopped() {};
    virtual void on_callstack_updated() {};


    Handler(const Handler&) = delete;
    Handler& operator=(const Handler&) = delete;

    /**
     * @brief - send a command to gdb and the actions taken on the command response (the callback)
     *
     * Callback's will not be run for commands which fail to parse or are some response of type ^error.
     * Either such case will be logged as an Error.
     *
     * @usage:
     *
     *   request_command("-var-list-children --simple-values " + name, [this, parent](const mi::Response& response) {
     *       return on_children_listed(response, parent);
     *   });
     */
    void request_command(std::string command, ResponseCallback callback = nullptr);

    const std::string type;

protected:
    explicit Handler(const char* handler_type, Interface& gdb);

    Interface& gdb_;
    std::ostream& log_os_;
};

} // namespace mdbg::
