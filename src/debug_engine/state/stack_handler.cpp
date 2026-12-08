#include "stack_handler.h"
#include <iostream>
#include <cassert>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "utils/trace.h"


namespace dbg {

void StackHandler::on_locals_listed(const mi::Response& response) {

    std::vector<std::string> locals; // reserving enough space to fit all the locals
    locals.reserve(response.find("locals")->as_list()->size());


    for (const auto& v : *response.find("locals")->as_list()) {
        std::string args = "-var-create - * ";
        std::string exp {*v.as_string()};
        args += exp;


        request(args.data(), [this, exp](const mi::Response& response){
            on_var_created(response, exp); 
        });

        locals.emplace_back(*v.as_string());
    }

    utl::trace("\nStackHandler::on_locals_listed() >> found {} locals: {}\n", locals.size(), locals);
}

void StackHandler::on_var_created(const mi::Response& response, std::string exp) {
    VNode vnode(response.get());

    if (vnode.data.empty()) {
        utl::trace("\n[ERROR] StackHandler::on_var_created() >> parser error: {}\n", response.get_record().line);
        return;
    }

    vnode.set(Keynum::Exp, exp);

    #if MDBG_TRACE_ENABLED
        utl::trace("\nStackHandler::on_var_created() >> variable successfully created:");
        //response.print();

        //std::cout << "\nVNode.print():\n";
        vnode.print();
    #endif
    gdb_.locals.push_back(std::move(vnode));
    auto& local = gdb_.locals.back();
    
    if (local.find(Keynum::NumChild) != "0") {
        attach_children(local, local); // attach to self
    }
}

bool is_access_group(const VNode& child) {
    const auto exp = child.find(Keynum::Exp);
    return !child.find(Keynum::Type) && exp && (*exp == "public" || *exp == "private" || *exp == "protected");
}

std::vector<VNode> parse_children(const mi::Response& response) {
    const auto& children = response.find("children")->as_list();
    assert(children);

    std::vector<VNode> v;
    for (auto& child : *children) {
        v.emplace_back(child);
    }

    return v;
}

void StackHandler::attach_children(VNode& callee, VNode& attach) {
    
    const auto& numchild = callee.find(Keynum::NumChild);
    const auto& name = callee.find(Keynum::Name);

    if (numchild && *numchild != "0") {
        std::string args = "-var-list-children --simple-values ";
        args += *name;

        request(args.data(), [this, &attach](const mi::Response& response){ on_children_listed(attach, response); } );

    }
}

void StackHandler::on_children_listed(VNode& parent, const mi::Response& response) {

    for (VNode& child : parse_children(response)) {
        if (is_access_group(child)) {
            attach_children(child, parent);
        } else {
            parent.children.emplace_back(std::move(child));
        }
    }

    for (VNode& child : parent.children) {
        if (child.find(Keynum::NumChild) != "0") {
            attach_children(child, child);
        }
    }

}



















} // namespace dbg
