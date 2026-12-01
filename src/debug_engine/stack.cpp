#include "debug_engine/stack.h"
#include "debug_engine/mi3_parsing/key_value.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"
#include <stdexcept>
#include "debug_engine/command_template.h"
#include "gdb_interface.h"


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
                        .key_values = { std::move(kv) },
                        .children = {},
                        .index = { index } ,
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
            gdb_interface_.request_command(kvnode_create_root_var(key, value));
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

void StackHandler::print_locals() {
    for (const auto& [key, node]: locals) { // so htat you know what's happening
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

