#pragma once

#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "handler.h"
#include "shared/error.h"
#include <unordered_map>


namespace dbg {

class StackHandler : public Handler {
public:
    
    
    explicit StackHandler (GdbInterface& gdb) : Handler("StackHandler", gdb) {}

    void on_stopped() override;

    void get_locals() {
        std::string command = "-stack-list-locals --no-values";

        request_command(command, [this](const mi::Response& response){
            on_locals_listed(response);
        });

    }



private:
    std::unordered_map<std::string, VNode&> local_map;

    Result<> on_var_update(const mi::Response& response);

    Result<> on_locals_listed(const mi::Response& response); // get all locals names + request that locals be created
    Result<> on_var_created(const mi::Response& response, std::string name); // create the local + request it's children
    Result<> request_children(VNode& parent);
    Result<> get_access_groups_children(VNode& parent, VNode& access_group); // attach children of parent.public / parent.private (access_group) directly to parent

    Result<> on_children_listed(const mi::Response& response, VNode& parent);

    

};


} // namespace dbg
