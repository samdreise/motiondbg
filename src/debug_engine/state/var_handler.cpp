#include "var_handler.h"
#include <format>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_nodes.h"
#include "shared/error.h"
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


void VarHandler::get_locals() {
    request_command("-stack-list-locals --no-values", [this](const mi::Response& response) {
        return on_locals_listed(response);
    });
}

void VarHandler::on_stopped() {
    if (flag)
    {
        get_locals();
        flag = false;
    } else {

        request_command("-var-update --all-values *", [this](const mi::Response& response) {
            return on_var_update(response);
        });
    }

}

void VarHandler::set_var_update_range(const std::string& name) {

    log_.log("Limited update range for dynamic var '{}'", name);
    // similarly to capping the listed children from idx 0 - 100 -var-update 
    // must also be sent with a max range flag or EVERYTHING WILL BE DESTROYED
    // when we attempt to update 5,000,000,000 children
    request_command(std::format("-var-set-update-range {} 0 {}", name, kMaxChildrenPerList));
}


Result<> VarHandler::on_locals_listed(const mi::Response& listed_locals) {
    const mi::Value* local_list = listed_locals.find("locals");
    if (!local_list || !local_list->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-stack-list-locals reply has no 'locals' list");

    for (const mi::Value& local : *local_list->as_list()) {
        const std::string_view* local_name = local.as_string();
        if (!local_name) return fail(ErrorKind::UnexpectedValueField, "-stack-list-locals entry was not a string");

        request_command(std::format("-var-create - * {}", *local_name), [this](const mi::Response& response) { 
            return on_var_created(response);
        });
    }

    log_.log("Found {} locals", local_list->as_list()->size());

    utl::trace("VarHandler::on_locals_listed() >> found {} locals", local_list->as_list()->size());
    return {};
}

Result<> VarHandler::on_var_created(const mi::Response& response) {
    auto vnode = VNode::from(response.get());

    auto result = locals().add_root(response.get());

    if (!result) return add_fail_context(result, "Unable to add root VNode to locals");

    auto local = locals().find(*response.get().find_string("name"));

    if (!local) return fail(ErrorKind::VNodeLookupFailed, "Error adding root VNode to local's NodeTree");


    
    const std::string& name = (*local)->name;
    if ((*local)->dynamic) set_var_update_range(name);

    log_.log("Var created: {}", name);
    if (has_children(*local)) request_children(*local);


    return {};
}

void VarHandler::request_children(VNode* vnode, std::optional<std::string_view> name) {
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

Result<> VarHandler::on_children_listed(const mi::Response& response, VNode* parent) { 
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

        
        auto result = locals().add_child(parent, child);
        if (!result) return std::unexpected{result.error()};
        
        auto vnode = locals().find(*name);
        if (!vnode) return fail(ErrorKind::VNodeLookupFailed, "Error adding child VNode to parent: {}", parent->name);


        if (has_children(*vnode)) request_children(*vnode);
        
    }

    
    return {};
}


Result<> VarHandler::on_var_update(const mi::Response& response) {
    const mi::Value* changelist = response.find("changelist");
    if (!changelist || !changelist->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-var-update reply has no 'changelist' list, responded: {}", response.get_line());

    for (const mi::Value& change : *changelist->as_list()) {
        auto name = change.find_string("name");
        if (!name) return fail(ErrorKind::UnexpectedValueField, "-var-update did not provide needed field 'name', responded: {}", response.get_line());

        //auto node = tree().find(*name);
        //if (!node) {
        //    continue; // access specifier, skip
        //}

        //if (auto scope_text = change.find_string("in_scope")) {
        //    auto scope = scope_from_string(*scope_text);
        //    if (!scope) return add_fail_context(scope, "Reading in_scope of '{}'", *name);
        //    (*node)->scope = *scope; // TODO - Scope::Invalid means the varobj should be deleted
        //}

        //if (auto escaped_value = change.find_string("value")) {
        //    auto value = utl::create_unescaped_string(*escaped_value);
        //    if (!value) return add_fail_context(value, "Reading new value of '{}'", *name);
        //    (*node)->value = std::move(*value);
        //}

        // TODO - type_changed / new_num_children / new_children (ie a std::vector growing)
    }

    return {};
}


} // namespace mdbg
