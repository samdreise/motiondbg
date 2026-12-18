#include "var_tracker.h"
#include <format>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_nodes.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace mdbg {

namespace {

constexpr int kMaxChildrenPerList = 100;

bool is_access_specifier(const mi::Value& child) {
    assert(child.is_tuple());

    return !child.find("type") && child.find("exp") && (*child.find_string("exp") == "public" || *child.find_string("exp") == "private" || *child.find_string("exp") == "protected");
}

// Pretty printed objects may report that they are dynamic 
// instead of listing an actual value for numchild (may be 0) 
// so we look for numchild > 0 or dynamic=1 as our signal 
// for a given VNode having children
bool has_children(const VNode* vnode) {
    return vnode->numchild > 0 || vnode->dynamic; 
}

} // namespace


void VarTracker::get_stack_variables() {
    request_command("-stack-list-variables --simple-values", [this](const mi::Response& response) {
        return on_variables_listed(response);
    });
}

void VarTracker::on_stopped() {
    std::println("{}{}STOPPED ON LINE: {}{}", ansi::bright_magenta, ansi::bold, gdb_.stop_event().value().frame.value().line.value(), ansi::reset);

    std::println("{}PROGRAM STOPPED: CURRENT STACK VARIABLES:", ansi::bright_yellow);
    stack_variables().print(std::cout);
    std::println("{}", ansi::reset);

    get_var_updates();          // delete any out of scope variables
    get_stack_variables();
    // CHECK FOR CHANGES IN CURRENT VAR LIST
    
    // REFLECT CURRENT STACK STATE & REMOVE ANY OUT-OF-SCOPE VARIABLES

}

void VarTracker::get_var_updates() {
        request_command("-var-update --all-values *", [this](const mi::Response& response) {
            return on_var_update(response);
        });
}

void VarTracker::set_var_update_range(const std::string& name) {

    log_.log("Limited update range for dynamic var '{}'", name);
    // similarly to capping the listed children from idx 0 - 100 -var-update 
    // must also be sent with a max range flag or EVERYTHING WILL BE DESTROYED
    // when we attempt to update 5,000,000,000 children
    request_command(std::format("-var-set-update-range {} 0 {}", name, kMaxChildrenPerList));
}


Result<> VarTracker::on_variables_listed(const mi::Response& listed_variables) {
    const mi::Value* variable_list = listed_variables.find("variables");
    if (!variable_list || !variable_list->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-stack-list-variables reply has no 'variables' list");

    std::println("GOT LISTED VARIABLES:");
    listed_variables.print(std::cout);
    std::println("\n\n");
    // stack-list-variables --simple-values may return the following fields:
    // name=
    // type=
    // value=
    //
    // ##OPTIONAL##
    //
    // --SHADOWED VARIABLES--
    // # following fields may be given for a shadowed variable pair ie some:
    // func foo() {
    //      int a = 0; // 'outer' shadowed variable         [shadowed=1]
    //      {
    //          int a = 0; // 'inner' shadowed variable
    //      }
    //
    // }
    //
    // # (shadowed=true will come with the outer shadowed variable)
    //
    // filename=
    // fullname=
    // line=
    // shadowed=1 // 'outer' a will have this flag
    //
    //
    // --FUNCTION ARGUEMENTS--
    // func bar(int b, int c) {
    //      ...
    // }
    //
    // arg=1                // for both b & c
    for (const mi::Value& var : *variable_list->as_list()) {
        const auto var_name = var.find_string("name");
        if (!var_name) return fail(ErrorKind::UnexpectedValueField, "-stack-list-variables entry was not a string");


        bool duplicated = false;

        for (const auto& root_key : stack_variables().root_keys()) {
            auto root = stack_variables().find(root_key);
            assert(root);

            if (*root->exp == *var_name) {
                std::println("\n{}Found duplicated variable {} with key {}, will not create another{}", ansi::blue, *var_name, root_key, ansi::reset);
                
                duplicated = true;
            }
        }

        //const auto var_arg = var.find_string("arg");
        //if (var_arg) {
        //    func_name = "::" + gdb_.stop_event()->frame->func;
        //}
        

        
        if (!duplicated) {
            std::println("Creating variable: {}", *var_name);
            request_command(std::format("-var-create - * {}", *var_name), [var_exp = std::string{*var_name}, this](const mi::Response& response) mutable { 
                return on_var_created(response, std::move(var_exp));
            });
        }
    }

    log_.log("Found {} variables/args in current stack frame", variable_list->as_list()->size());

    return {};
}

Result<> VarTracker::on_var_created(const mi::Response& response, std::string var_exp, bool is_arg, bool is_shadowed) {
    auto vnode = VNode::from(response.get());

    auto result = stack_variables().add_root(response.get());

    if (!result) return add_fail_context(result, "Unable to add root VNode to locals");

    auto local = stack_variables().get(*response.get().find_string("name"));

    if (!local) return fail(ErrorKind::VNodeLookupFailed, "Error adding root VNode to local's NodeTree");

    
    const std::string& name = (*local)->name;
    if ((*local)->dynamic) set_var_update_range(name);

    if (!(*local)->exp) (*local)->exp = std::move(var_exp); // assign expression if not exist

    log_.log("Var created: {}", name);
    if (has_children(*local)) request_children(*local);

    std::println("CREATED VAR:");
    (*local)->print(std::cout);

    return {};
}

void VarTracker::request_children(VNode* vnode, std::optional<std::string_view> name) {
    std::string_view parent_name;

    if (name) {
        parent_name = (*name);
    } else {
        parent_name = vnode->name;
    }

    if (vnode->dynamic) {
        request_command(
            std::format("-var-list-children --simple-values {} 0 {}", parent_name, kMaxChildrenPerList),
            [this, vnode](const mi::Response& response){
                return on_children_listed(response, vnode);
            });

    } else {

        request_command(
            std::format("-var-list-children --simple-values {}", parent_name),
            [this, vnode](const mi::Response& response){
                return on_children_listed(response, vnode);
            });

    }
};

Result<> VarTracker::on_children_listed(const mi::Response& response, VNode* parent) { 
    log_.log("Children listed:");
    response.print(log_.os()); // prints to log
    std::print(log_.os(), "\n");

    const mi::Value* children = response.find("children");
    if (!children) return {};
    if (!children->is_list()) return fail(ErrorKind::UnexpectedValueField, "-var-list-children 'children' was not a list: {}", response.get_line());

    for (const auto& child : *children->as_list()) {

        auto name = child.find_string("name");

        if (is_access_specifier(child)) {

            if (!name) return fail(ErrorKind::UnexpectedValueField, "Field 'name' was missing from 'child' in response: {}", response.get_line());

            request_children(parent, name);
            continue;
        }

        
        auto result = stack_variables().add_child(parent, child);
        if (!result) return std::unexpected{result.error()};
        
        auto vnode = stack_variables().get(*name);
        if (!vnode) return fail(ErrorKind::VNodeLookupFailed, "Error adding child VNode to parent: {}", parent->name);

        if ((*vnode)->dynamic) set_var_update_range((*vnode)->name);

        if (has_children(*vnode)) request_children(*vnode);
        
    }

    
    return {};
}

Result<> VarTracker::on_var_update(const mi::Response& response) {
    const mi::Value* changelist = response.find("changelist");
    if (!changelist || !changelist->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-var-update reply has no 'changelist' list, responded: {}", response.get_line());

    std::println("{}CHANGELIST:", ansi::bright_blue);
    response.print(std::cout);
    std::println("{}", ansi::reset);

    for (const mi::Value& change : *changelist->as_list()) {
        auto name = change.find_string("name");
        if (!name) return fail(ErrorKind::UnexpectedValueField, "-var-update did not provide needed field 'name', responded: {}", response.get_line());
        
        
        VNode* vnode = stack_variables().find(*name);

        if (!vnode) {
            continue; // access specifier (we hope)
        }

        if (auto in_scope = change.find_string("in_scope")) {
            auto scope = scope_from_string(*in_scope);


            if (!scope) return add_fail_context(scope, "Reading in_scope of '{}'", *name);

            if (*scope == Scope::Invalid) {
                auto rm = stack_variables().remove(vnode);
                if (!rm) return add_fail_context(rm, "While attempting to update '{}'", *name);
                continue;
            }

            if (*scope == Scope::OutOfScope) {
                std::println("name={} exp={} went out of scope, removing...\n\n\n\n", vnode->name, *vnode->exp);
                request_command(std::format("-var-delete {}", vnode->name), nullptr);
                auto rm = stack_variables().remove(vnode);
                if (!rm) return add_fail_context(rm, "Could not remove '{}' on stack frame exit", *name);
                continue;

            }

        }

        if (auto updated_value = change.find_string("value")) {
            auto value = utl::create_unescaped_string(*updated_value);
            if (!value) return add_fail_context(value, "Reading new value of '{}'", *name);
            vnode->value = std::move(*value);
        }

        if (auto new_num_children = change.find_string("new_num_children")) {

            auto new_count = utl::string_view_to_size_t(*new_num_children);
            if (!new_count) return add_fail_context(new_count, "Could not update variable '{}'", *name);

            // handles the case that the dynamic array got smaller
            while (vnode->children.size() > *new_count) {
                auto rm = stack_variables().remove(vnode->children.back());
                if (!rm) return add_fail_context(rm, "Could not shrink '{}'", *name);
            }

            // handles the case that the dynamic array got larger
            if (auto new_children = change.find("new_children")) {
                if (!new_children || !new_children->is_list()) return fail(ErrorKind::UnexpectedValueField, "Could not find needed field 'new_children'");

                for (const mi::Value& child : *new_children->as_list()) {
                    auto add = stack_variables().add_child(vnode, child);
                    if (!add) return add_fail_context(add, "Could not update '{}'", *name);

                    auto child_name = child.find_string("name");
                    if (!child_name) return fail(ErrorKind::UnexpectedValueField, "New child of '{}' has no 'name'", *name);

                    auto added = stack_variables().get(*child_name);
                    if (!added) return add_fail_context(added, "Could not find new child of '{}'", *name);

                    if ((*added)->dynamic) set_var_update_range((*added)->name);
                    if (has_children(*added)) request_children(*added);
                }
            }

            vnode->numchild = *new_count;
        }

    }

    return {};
}


} // namespace mdbg
