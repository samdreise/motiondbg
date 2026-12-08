#pragma once

#include "debug_engine/gdb/mi_record_parser.h"
#include "handler.h"

namespace dbg {

class StackHandler : public Handler {
public:
    
    
    explicit StackHandler (GdbInterface& gdb) : Handler("StackHandler", gdb) {}

    void get_locals() {
        request("-stack-list-locals --no-values", [this](const mi::Response& response){
            on_locals_listed(response);
        });
    }

private:
    void on_locals_listed(const mi::Response& response);
    void on_var_created(const mi::Response& response, std::string exp);
    void on_children_listed(VNode& parent, const mi::Response& response);

    void attach_children(VNode& callee, VNode& attach);
};


} // namespace dbg
