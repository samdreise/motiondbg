#include "debug_engine/program_state/stack.h"

#include <iostream>
#include <stdexcept>

#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/key_value_print.h"
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg {


CallbackCommand StackHandler::get_locals() {

    Callback callback = [this](const mi::Record& record) {
        locals.clear();

        auto s = mi::take_response_status(record);
        if (!s) {
            utl::trace("response was invalid, returning");
            return;
        }
        utl::trace("Valid: {}", *s);


        std::string_view sv = *s;
        utl::consume_key(sv, "locals=");
        utl::consume_char(sv, '[');
        auto local_names_array = utl::take_until_char(sv, ']');

        if (!local_names_array) {
            throw std::runtime_error("No closing ] in array while parsing -stack-list-locals");
        }

        utl::trace("contents: {}", *local_names_array);

        std::vector<mi::KeyValue> kvp = mi::parse_key_value_pairs(*local_names_array);

        locals.reserve(kvp.size());
        size_t index = 0;

        

        for (auto& kv : kvp) {
            if (kv.key == mi::Key::Name) {
                std::string key = kv.value;

                locals.emplace(
                    std::move(key),
                    mi::KVNode{                 // value
                        .key_values = {},
                        .children = {},
                        .index = {},
                        .expanded = false,
                        .pending = true
                    }
                );

                //utl::trace("Emplaced {} to locals map", locals[key].pending);
                

            } else {

                throw std::runtime_error("Unexpected KeyValue pair in locals field");

            }
            index++;
        }


        std::vector<std::string> local_names;
        local_names.reserve(kvp.size());

        for (auto& [key, value]: locals) {
            kv_node_create_root_var(key, value); // calls request command from gdb_interface_
        }
       
        

    };

    return CallbackCommand{"-stack-list-locals --no-values", callback};

}

mi::KVNode& StackHandler::traverse(std::string local, std::vector<size_t>& index) {

    auto& node = locals[local];
    for (size_t i = 1; i < index.size(); ++i) {
        node = node.children[index[i]];
    }

    return node;
}

void StackHandler::kv_node_create_root_var(const std::string& name, mi::KVNode& kvnode) {

    Callback callback = [&kvnode, this](const mi::Record& record) {
        
        auto sv = mi::take_response_status(record);
        if (!sv) {
            utl::trace("Response for 'kvnode_create_root_var' was invalid, response: {}", record.response);
            return;
        }
        utl::trace("OK - Var Created successfully: {}", *sv);
        
        kvnode.key_values = mi::parse_key_value_pairs(*sv);
        if (kvnode.num_children() != 0) {
            kv_node_get_children(kvnode);
        }

    };
    std::string args = "-var-create - * " + name;

    gdb_interface_.request_command({args, callback});
    
}

void StackHandler::kv_node_get_children(mi::KVNode& kvnode) {
    Callback callback = [&kvnode, this](const mi::Record& record) {
        
    };
    std::cout << "HAS " << kvnode.num_children() << " CHILDREN\n";
    auto name = kvnode.get_value(mi::Key::Name);
    std::string args = "-var-list-children " + *name;

    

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

