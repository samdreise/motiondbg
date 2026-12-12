#include <iostream>
#include <format>
#include <string>
#include "shared/error.h"
#include "debug_engine/gdb/variable_objects.h"
#include "debug_engine/state/gdb_interface.h"
#include "debug_engine/state/stack_handler.h"



void print_node(dbg::VNodeTree& tree, dbg::NodeID id, size_t depth) {
    auto node = tree.get(id);
    if (!node) { std::cout << std::format("{}\n", node.error()); return; }

    const dbg::VNode& vnode = **node;

    std::cout << std::string(depth * 2, ' ') << (vnode.exp ? *vnode.exp : vnode.name);
    if (vnode.type)  std::cout << " (" << *vnode.type << ")";
    if (vnode.value) std::cout << " = " << *vnode.value;
    std::cout << "\n";

    for (const dbg::NodeID child : vnode.child_ids) print_node(tree, child, depth + 1);
}

void print_locals(dbg::VNodeTree& tree) {
    for (uint32_t i = 0; i < tree.size(); i++) {
        const dbg::NodeID id{ i };
        auto node = tree.get(id);
        if (node && !(*node)->parent) print_node(tree, id, 0);
    }
    std::cout << "\n";
}

void step(dbg::GdbInterface& gdb, int count) {
    for (int i = 0; i < count; i++) {
        gdb.request_command("-exec-next", nullptr);
        gdb.pump_until_idle();
    }
}



int main() {
    dbg::GdbInterface gdb;
    dbg::StackHandler stack(gdb);

    auto started = gdb.start("debug_target/target");
    if (!started) {
        std::cerr << std::format("{}\n", started.error());
        return 1;
    }
    gdb.pump_until_idle(); 

    gdb.request_command("-enable-pretty-printing", nullptr); 
    gdb.request_command("-break-insert main", nullptr);
    gdb.request_command("-exec-run", nullptr);
    gdb.pump_until_idle(); 

    step(gdb, 2);

    stack.get_locals();
    gdb.pump_until_idle();

    std::cout << "locals after 2 steps \n";
    print_locals(gdb.state.locals);

    step(gdb, 8); 

    std::cout << "locals after 10 steps\n";
    print_locals(gdb.state.locals);

    return 0;
}
