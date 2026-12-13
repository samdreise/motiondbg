#include <iostream>
#include <format>
#include <string>
#include "debug_engine/gdb/gdb_handler.h"
#include "debug_engine/gdb/variable_objects.h"
#include "debug_engine/state/gdb_interface.h"
#include "shared/error_log.h"
#include "shared/logging.h"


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

    ErrorHandler error_handler;
    dbg::GdbInterface gdb(error_handler);


    auto r = gdb.start("debug_target/target");

    gdb.request_command("-enable-pretty-printing", nullptr);
    gdb.request_command("-break-insert main", nullptr);
    gdb.pump_until_idle();
    gdb.request_command("-exec-run", nullptr);
    gdb.pump_until_idle();
    
    return 0;
}
