#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include "mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/gdb_handler.h"
#include <functional>
#include "command_template.h"


namespace dbg {

class GdbInterface;
class StackHandler {
public:
    explicit StackHandler(GdbInterface& gdb_interface) : gdb_interface_(gdb_interface) {}
    CallbackCommand get_locals();

    std::unordered_map<std::string, mi::KVNode> locals;
    void print_locals();

    mi::KVNode& traverse(std::string local, std::vector<size_t>& index);
    

private:
    // exp
    std::unordered_map<std::string, std::vector<size_t>> varmap_;
    size_t get_local_root_var_index(std::string& name);


    GdbInterface& gdb_interface_;

};

} // namespace dbg

