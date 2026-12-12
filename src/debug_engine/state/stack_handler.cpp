#include "stack_handler.h"
#include <format>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "shared/error.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {

namespace {

constexpr int kMaxChildrenPerList = 100;

bool is_access_specifier(const VNode& child) {
    return !child.type && child.exp && (*child.exp == "public" || *child.exp == "private" || *child.exp == "protected");
}


// Pretty printed objects may report that they are dynamic 
// instead of listing an actual value for numchild (may be 0) 
// so we look for numchild > 0 or dynamic=1 as our signal 
// for a given VNode having children
bool should_list_children(const VNode& vnode) {
    return vnode.numchild > 0 || vnode.dynamic; 
}

} // namespace


void StackHandler::get_locals() {
    request_command("-stack-list-locals --no-values", [this](const mi::Response& response) {
        return on_locals_listed(response);
    });
}


void StackHandler::on_stopped() {
    request_command("-var-update --all-values *", [this](const mi::Response& response) {
        return on_var_update(response);
    });
}


void StackHandler::request_children(NodeID parent, const std::string& varobj_name) {
    // only list children from 0 - 100 otherwise we will break EVERYTHING when attempting
    // to parse a std::vector reporting it's size as unitialized memory
    request_command(std::format("-var-list-children --simple-values {} 0 {}", varobj_name, kMaxChildrenPerList), [this, parent](const mi::Response& response) {
        return on_children_listed(response, parent);
    });
}


void StackHandler::set_var_update_range_limit(const std::string& varobj_name) {
    // similarly to capping the listed children from idx 0 - 100 -var-update 
    // must also be sent with a max range flag or EVERYTHING WILL BE DESTROYED
    // when we attempt to update 5,000,000,000 children
    request_command(std::format("-var-set-update-range {} 0 {}", varobj_name, kMaxChildrenPerList));
}


Result<> StackHandler::on_locals_listed(const mi::Response& response) {
    const mi::Value* locals = response.find("locals");
    if (!locals || !locals->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-stack-list-locals reply has no 'locals' list");

    for (const mi::Value& local : *locals->as_list()) {
        const std::string_view* name = local.as_string();
        if (!name) return fail(ErrorKind::UnexpectedValueField, "-stack-list-locals entry was not a string");

        std::string exp{ *name };
        request_command("-var-create - * " + exp, [this, exp](const mi::Response& response_to_var_create) { 
            return on_var_created(response_to_var_create, exp);
        });
    }

    utl::trace("StackHandler::on_locals_listed() >> found {} locals", locals->as_list()->size());
    return {};
}


Result<> StackHandler::on_var_created(const mi::Response& response, const std::string& exp) {
    auto vnode = VNode::from(response.get());
    if (!vnode) return add_fail_context(vnode, "Creating local '{}'", exp);

    vnode->exp = exp; // -var-create does not return field "exp" so directly assign from the string of listed locals

    const bool list_children = should_list_children(*vnode);
    const bool dynamic = vnode->dynamic;
    const std::string varobj_name = vnode->name;

    auto id = tree().add(std::move(*vnode));
    if (!id) return add_fail_context(id, "Adding local '{}' to the tree", exp);

    if (dynamic) set_var_update_range_limit(varobj_name);
    if (list_children) request_children(*id, varobj_name);
    return {};
}


Result<> StackHandler::on_children_listed(const mi::Response& response, NodeID parent) {
    const mi::Value* children = response.find("children");
    if (!children) return {};
    if (!children->is_list()) return fail(ErrorKind::UnexpectedValueField, "-var-list-children 'children' was not a list");

    for (const mi::Value& child_tuple : *children->as_list()) {
        auto child = VNode::from(child_tuple);
        if (!child) return add_fail_context(child, "Reading a child of NodeID {}", static_cast<uint32_t>(parent));

        if (is_access_specifier(*child)) {
            // skips over the public / private / protected level so we can attach straight to parent
            request_children(parent, child->name);
            continue;
        }

        const bool list_children = should_list_children(*child);
        const bool dynamic = child->dynamic;
        const std::string varobj_name = child->name;

        auto id_result = tree().add(std::move(*child), parent);
        if (!id_result) return add_fail_context(id_result, "Adding child '{}' to the tree", varobj_name);

        if (dynamic) set_var_update_range_limit(varobj_name);
        if (list_children) request_children(*id_result, varobj_name);
    }

    return {};
}


Result<> StackHandler::on_var_update(const mi::Response& response) {
    const mi::Value* changelist = response.find("changelist");
    if (!changelist || !changelist->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-var-update reply has no 'changelist' list, responded: {}", response.get_line());

    for (const mi::Value& change : *changelist->as_list()) {
        auto name = change.find_string("name");
        if (!name) return fail(ErrorKind::UnexpectedValueField, "-var-update did not provide needed field 'name', responded: {}", response.get_line());

        auto node = tree().find(*name);
        if (!node) {
            continue; // access specifier, skip
        }

        if (auto scope_text = change.find_string("in_scope")) {
            auto scope = scope_from_string(*scope_text);
            if (!scope) return add_fail_context(scope, "Reading in_scope of '{}'", *name);
            (*node)->scope = *scope; // TODO - Scope::Invalid means the varobj should be deleted
        }

        if (auto escaped_value = change.find_string("value")) {
            auto value = utl::create_unescaped_string(*escaped_value);
            if (!value) return add_fail_context(value, "Reading new value of '{}'", *name);
            (*node)->value = std::move(*value);
        }

        // TODO - type_changed / new_num_children / new_children (ie a std::vector growing)
    }

    return {};
}


} // namespace dbg