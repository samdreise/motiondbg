#pragma once

#include <functional>
#include <cstddef>
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {

using Callback = std::function<void(const mi::Record& record)>;

struct Command {

    std::string args;
    std::optional<size_t> token;

};



struct CallbackCommand {

    CallbackCommand(const char* args, Callback fn)
    : command(args, std::nullopt), callback(std::move(fn)) {}


    CallbackCommand(std::string args, Callback fn, std::optional<size_t> token = std::nullopt) 
        : command(std::move(args), token), callback(std::move(fn)) {}


    Command command;
    Callback callback;

};

// takes in a name, gets it's ^done,name="var1",numchild="10",value="[10]",type="int [10]",thread-id="1",has_more="0" and parses this
inline CallbackCommand kvnode_create_root_var(std::string name, mi::KVNode& kvnode) {

    Callback callback = [kvnode](const mi::Record& record) {
        
        auto s = mi::take_response_status(record);
        if (!s) {
            utl::trace("Response for 'kvnode_create_root_var' was invalid, response: {}", record.response);
            return;
        }
        utl::trace("OK - Var Created successfully: {}", *s);



    };

    std::string args = "-var-create - * " + name;

    return { args, callback };

}



} // namespace dbg
