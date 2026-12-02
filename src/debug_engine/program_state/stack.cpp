#include "debug_engine/program_state/stack.h"

#include <iostream>

#include "debug_engine/gdb/callback_commands.h"
#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/key_value_print.h"
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg {


void StackHandler::request_locals() {

    Callback callback = [this](const mi::Record& record) {
        on_locals_listed(record);
    };

    gdb_interface_.request_command({"-stack-list-locals --no-values", callback});
}

void StackHandler::on_locals_listed(const mi::Record& record) {
    locals.clear();

    // check the response was valid and print a trace
    auto s = mi::record_response_status_ok(record, "done,");
    if (!s) {
        utl::trace("response was invalid, returning");
        return;
    }
    utl::trace("Valid: {}", *s);

    //consume the locals=[ ... ] bracket wrapper so we parse a simple name="varname",name="varname2", list
    std::string_view sv = *s;
    utl::consume_key(sv, "locals=");
    utl::consume_char(sv, '[');
    auto local_names_array = utl::take_until_char(sv, ']');

    if (!local_names_array) {
        utl::trace("No closing ] in array while parsing -stack-list-locals");
        return;
    }

    utl::trace("contents: {}", *local_names_array);

    // get a list of the name="varname" key value pairs - full list's values then all correspond the all the top-layer local names
    std::vector<mi::KeyValue> kvp = mi::parse_key_value_pairs(*local_names_array);
    locals.reserve(kvp.size());

    // add in each local as a key without a value (for now) - the value (the local KVNode itself) will be filled by the request_var_create(local_name) call
    for (auto& kv : kvp) {
        if (kv.key != mi::Key::Name) {
            utl::trace("Unexpected KeyValue pair in locals field");
            continue;
        }

        locals.emplace(
            std::move(kv.value),        // key (unfortunate naming clash)
            mi::KVNode{                 // value
                .key_values = {},
                .children = {},
                .index = {},
                .expanded = false,
                .pending = true
            }
        );
    }

    for (const auto& [local_name, kvnode] : locals) { // request all contents of each top level local so we can populate the stack's variables
        request_var_create(local_name);
    }
}


void StackHandler::request_var_create(const std::string& local_name) {

    Callback callback = [this, local_name](const mi::Record& record) {
        on_var_created(local_name, record);
    };

    gdb_interface_.request_command({"-var-create - * " + local_name, callback});
}

void StackHandler::on_var_created(const std::string& local_name, const mi::Record& record) {
    auto sv = mi::record_response_status_ok(record, "done,");
    if (!sv) {
        utl::trace("Response for 'request_var_create' was invalid, response: {}", record.response);
        return;
    }
    utl::trace("OK - Var Created successfully: {}", *sv);

    auto it = locals.find(local_name);
    if (it == locals.end()) return;

    mi::KVNode& kvnode = it->second;
    kvnode.key_values = mi::parse_key_value_pairs(*sv);

    if (kvnode.num_children() != 0) {
        request_var_children(kvnode);
    }
    
    
}


void StackHandler::request_var_children(mi::KVNode& kvnode) {
    std::cout << "HAS " << kvnode.num_children() << " CHILDREN\n";
    auto name = kvnode.get_value(mi::Key::Name);
    std::string args = "-var-list-children " + *name;
}

void StackHandler::on_var_children_listed(std::string name, const std::vector<size_t>& index) {
    
}


void StackHandler::print_locals() {
    for (const auto& [key, node]: locals) { // so htat you know what's happening
        std::cout<< "[ROOT] KVNode: " << key << "\n";

        mi::print_kvnode(node, 0);
    }
}
// commments

/*
size_t Stack::get_local_root_var_index(std::string& name) {
    for (const auto& var : locals) {
        std::string& var_name =
    }
}
*/

} // namespace dbg
