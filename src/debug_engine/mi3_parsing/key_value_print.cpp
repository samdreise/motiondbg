

#include "debug_engine/mi3_parsing/key_value_print.h"
#include "debug_engine/mi3_parsing/key_value.h"

#include <iostream>

namespace dbg::mi {

void print_key_value(const KeyValueString& kv) {
    std::string key = key_enum_to_string(kv.key);
    std::cout << key << ": " << kv.value << "\n";
}

void print_key_value_pairs(const KVNode& kvn, size_t indent) {
    for (const auto& kv : kvn.key_values) {
        for (size_t i = 0; i < indent; ++i) { std::cout << " "; }
        print_key_value(kv);
    }
}

void print_kvnode(const KVNode& kvn, size_t indent) {
    for (size_t i = 0; i < indent; ++i) { std::cout << " "; }

    for (const auto& i : kvn.index) {
        std::cout << i << ", ";
    }
    std::cout << "\n";

    print_key_value_pairs(kvn, indent);

    if (!kvn.children.empty()) {
        for (size_t i = 0; i < indent; ++i) { std::cout << " "; }
        std::cout << "CHILDREN: " << kvn.children.size() << "\n";

        size_t child_indent = indent + 2;
        for (const auto& child : kvn.children) {
            print_kvnode(child, child_indent);
        }

        std::cout << "#######################\n";
    }
    std::cout << "\n";
}

} // namespace dbg::mi
