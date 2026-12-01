#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "debug_engine/gdb/callback_commands.h"
#include "debug_engine/mi3_parsing/key_value.h"

namespace dbg {

class GdbInterface;

class StackHandler {
public:
    explicit StackHandler(GdbInterface& gdb_interface) : gdb_interface_(gdb_interface) {}

    CallbackCommand get_locals();
    void print_locals();

    mi::KVNode& traverse(std::string local, std::vector<size_t>& index);

    std::unordered_map<std::string, mi::KVNode> locals;

private:
    size_t get_local_root_var_index(std::string& name);
    void kv_node_create_root_var(const std::string& name, mi::KVNode& kvnode);
    void kv_node_get_children(mi::KVNode& kvnode);

    GdbInterface& gdb_interface_;

    // exp
    std::unordered_map<std::string, std::vector<size_t>> varmap_;
};

} // namespace dbg
