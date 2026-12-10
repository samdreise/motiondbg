#include "stack_handler.h"
#include <iostream>
#include <cassert>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"
namespace dbg {

namespace {

// safely calleable
bool is_access_group(const VNode& child) {
    return !child.type && child.exp && (*child.exp == "public" || *child.exp == "private" || *child.exp == "protected");
}

}

void StackHandler::on_stopped() {
    std::string command = "-var-update --all-values *";
    request_command(command, [this](const mi::Response& response){
        on_var_update(response);
    });
}

void StackHandler::find_local(std::string local) {

}

void StackHandler::on_var_update(const mi::Response& response) {
    const auto& changelist = response.find("changelist");
    for (const mi::Value& changed : *changelist->as_list()) {

        utl::trace("\nCHANGES - name: {} value: {}", *changed.find("name")->as_string(), 
                   *changed.find("value")->as_string());

        auto it = local_map.find(std::string{*changed.find("name")->as_string()});

        if (it == local_map.end()) {
            utl::trace("\nStackHandler::on_var_update() >> Could not find variable: {}", *changed.find("name")->as_string());
            return;
        }

        auto& vnode = it->second;

        std::string updated_value = std::string{*changed.find("value")->as_string()}; // FIXME - could get an invalid value -> change create_unescaped_string to take optional string_view
        vnode.value = utl::create_unescaped_string(updated_value);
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
    vnode.exp = std::move(exp);

    std::string name = vnode.name;
    gdb_.locals.emplace(name, std::move(vnode));
    auto it = gdb_.locals.find(name);
    
    if (it->second.numchild != 0) {
        request_children(it->second); 
    }

}

void StackHandler::request_children(VNode& parent) {
    std::string command = std::string{"-var-list-children --simple-values "} + parent.name;

    request_command(command, [this, &parent](const mi::Response& response){ on_children_listed(response, parent); });

}

void StackHandler::get_access_groups_children(VNode& parent, VNode& access_group) {
    std::string command = std::string{"-var-list-children --simple-values "} + access_group.name;

    request_command(command, [this, &parent](const mi::Response& response){ on_children_listed(response, parent); });
}

std::optional<std::vector<VNode>> parse_children_listed_response(const mi::Response& response) {
    const mi::Value::List* listed_children = response.find("children")->as_list();
    if (!listed_children) return std::nullopt;

    std::vector<VNode> children;
    children.reserve(listed_children->size());

    
    for (const mi::Value& child : *listed_children ) {
        if (child.is_tuple()) children.emplace_back(child);
    }

    return children;
}

void StackHandler::on_children_listed(const mi::Response& response, VNode& parent) {
    auto children = parse_children_listed_response(response);
    assert(children); //FIXME

    for (VNode& child : *children) {
        if (is_access_group(child)) {
            get_access_groups_children(parent, child);
        } 
        else 
        {
            std::string name = child.name;
            gdb_.locals.emplace(name, std::move(child));
            auto it = gdb_.locals.find(name);
            
            parent.children.push_back(&it->second); // parent now tracks the child

            
        }
    }


    for (VNode* child : parent.children) {
        if (child->numchild != 0) {
            request_children(*child);
        }
    }

}



















} // namespace dbg
