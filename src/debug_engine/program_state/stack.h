#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/kv_node.h"
#include "debug_engine/mi3_parsing/record_parser.h"

namespace dbg {

class GdbInterface;

class StackHandler {
public:
    explicit StackHandler(GdbInterface& gdb_interface) : gdb_interface_(gdb_interface) {}

    void request_locals();
    void print_locals();

    mi::KVNode& traverse(std::string local, std::vector<size_t>& index);

    std::unordered_map<std::string, mi::KVNode> locals;

private:
    void on_locals_listed(mi::Record& record);

    void request_var_create(const std::string& local_name);
    void on_var_created(const std::string& local_name, const mi::Record& record);

    void request_var_children(mi::KVNode& kvnode);
    void on_var_children_listed(std::string name, const std::vector<size_t>& index);

    size_t get_local_root_var_index(std::string& name);

    GdbInterface& gdb_interface_;

    // exp
    std::unordered_map<std::string, std::vector<size_t>> varmap_;

};

} // namespace dbg
