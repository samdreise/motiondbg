#include "stack_handler.h"
#include <iostream>
#include <cassert>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "utils/trace.h"
namespace dbg {

namespace {

bool is_access_group(const VNode& child) {
    const auto exp = child.find(Keynum::Exp);
    return !child.find(Keynum::Type) && exp && (*exp == "public" || *exp == "private" || *exp == "protected");
}

}

void StackHandler::on_stopped() {
    std::string command = "-var-update --all-values *";
    request_command(command, [this](const mi::Response& response){
        on_var_update(response);
    });
}

void StackHandler::on_var_update(const mi::Response& response) {
    const auto& changelist = response.find("changelist");
    for (const mi::Value& changed_var : *changelist->as_list()) {

        utl::trace("\nCHANGES - name: {} value: {}", *changed_var.find("name")->as_string(), 
                   *changed_var.find("value")->as_string());

        auto it = gdb_.locals.find(std::string{*changed_var.find("name")->as_string()});

        assert(it != gdb_.locals.end());

        auto& local = it->second;
        
        std::string updated_val = std::string{*changed_var.find("value")->as_string()};

        local.set(Keynum::Value, updated_val);

        local.print();
    }
}

void StackHandler::on_locals_listed(const mi::Response& response) {

    std::vector<std::string> local_names; // reserving enough space to fit all the locals
    local_names.reserve(response.find("locals")->as_list()->size());


    for (const auto& name_value : *response.find("locals")->as_list()) {
        std::string name = std::string{*name_value.as_string()};
        std::string command = std::string{"-var-create - * "} + name;


        request_command(command, [this, name = std::move(name)](const mi::Response& response){
            on_var_created(response, name); 
        });

        local_names.emplace_back(*name_value.as_string());
    }
    utl::trace("\nStackHandler::on_locals_listed() >> found {} locals: {}\n", local_names.size(), local_names);
}

void StackHandler::on_var_created(const mi::Response& response, std::string exp) {
    VNode vnode(response.get());

    std::string name = std::string{vnode.name()};
    gdb_.locals.emplace(name, std::move(vnode));


    auto it = gdb_.locals.find(name);
    assert(it != gdb_.locals.end());

    auto& local = it->second;

    local.set(Keynum::Exp, exp); // set the expresssion parameter manually as this is not returned in the ^done,name= ... response
    
    if (local.find(Keynum::NumChild) != "0") {
        request_children(local); 
    }
}


void StackHandler::request_children(VNode& parent) {
    auto name = parent.name();
    std::string command = std::string{"-var-list-children --simple-values "} + std::string{name};

    request_command(command, [this, &parent](const mi::Response& response){ on_children_listed(response, parent); });

}

void StackHandler::get_access_groups_children(VNode& parent, VNode& access_group) {
    auto name = access_group.name();
    std::cout << name << "\n";
    std::string command = std::string{"-var-list-children --simple-values "} + std::string{name};

    request_command(command, [this, &parent](const mi::Response& response){ on_children_listed(response, parent); });
}

void StackHandler::on_children_listed(const mi::Response& response, VNode& parent) {
    const auto& children = *response.find("children")->as_list();

    for (const mi::Value& child : children) {

        VNode child_vnode(child);

        if (is_access_group(child_vnode)) {
            get_access_groups_children(parent, child_vnode);
        } else {
            parent.children.emplace_back(std::move(child_vnode));
        }

    }


    for (VNode& child : parent.children) {
        if (child.has_children()) {
            request_children(child);
        }
    }

}



















} // namespace dbg
