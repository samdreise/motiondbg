#include "debug_engine/gdb/variable_objects.h"
#include <cstddef>
#include <cassert>
#include <iostream>
#include "shared/error.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {


Result<VNode> VNode::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value of mi::Value::Tuple type");
    }

    VNode vnode;

    auto name = v.find_string("name");
    if (!name || name->empty())
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value containing a non empty field 'name'");

    vnode.name = *name;

    if (auto escaped_value = v.find_string("value")) {
        auto unescaped = utl::create_unescaped_string(*escaped_value);
        if (!unescaped) return add_fail_context(unescaped, "Could not unescape value of VNode '{}'", vnode.name);
        vnode.value = std::move(*unescaped);
    }

    auto numchild_text = v.find_string("numchild"); // always sent by -var-create and -var-list-children
    if (!numchild_text)
        return fail(ErrorKind::UnexpectedValueField, "VNode '{}' has no 'numchild' field", vnode.name);

    auto numchild = utl::string_view_to_size_t(*numchild_text);
    if (!numchild) return add_fail_context(numchild, "Could not read numchild of VNode '{}'", vnode.name);
    vnode.numchild = *numchild;

    vnode.exp  = v.find_string("exp");
    vnode.type = v.find_string("type");

    if (auto dynamic = v.find_string("dynamic")) {
        vnode.dynamic = (*dynamic == "1");
    }

    if (auto frozen = v.find_string("frozen")) {
        vnode.frozen = (*frozen == "1");
    }


    return vnode;
}


Result<Scope> scope_from_string(std::string_view sv) {
    if (sv == "true")    return Scope::InScope;
    if (sv == "false")   return Scope::OutOfScope;
    if (sv == "invalid") return Scope::Invalid;

    return fail(ErrorKind::UnexpectedValueField, "Unknown in_scope value: '{}'", sv);
}


void VNode::print(size_t indent) const {
    std::string pad(indent, ' ');
    std::cout << pad << "name=" << name << "\n";
    if (exp) std::cout << pad << "exp=" << *exp << "\n";
    if (value) std::cout << pad << "value=" << *value << "\n";
    if (type) std::cout << pad << "type=" << *type << "\n";
    std::cout << pad << "numchild=" << numchild << "\n";

    if (numchild != 0) {
        std::cout << pad << "CHILDREN=[\n";
//        for ( const auto& child : children) {
//            std::cout << pad << "  CHILD={\n"; // added 2 spaces
//            child->print(indent + 4);
//            std::cout << pad << "  {,\n";
//        }
        std::cout << pad << "]\n";
    }
}



Result<NodeID> VNodeTree::add(VNode vnode, std::optional<NodeID> parent) {

    if (ids_by_name_.contains(vnode.name))
        return fail(ErrorKind::VNodeAlreadyExists, "A VNode named '{}' already exists", vnode.name);

    const NodeID id{ static_cast<uint32_t>(nodes_.size()) }; // The index the VNode is about to be stored at (back of vector)

    if (parent) {
        auto parent_node = get(*parent);
        if (!parent_node) return add_fail_context(parent_node, "Could not add '{}' as a child", vnode.name);

        (*parent_node)->child_ids.push_back(id);
    }
    vnode.parent = parent; // no parent passed in means this is a root/top level variable
    
    ids_by_name_.emplace(vnode.name, id);
    nodes_.push_back(std::move(vnode));

    return id;
}


Result<VNode*> VNodeTree::get(NodeID id) {
    const auto i = static_cast<size_t>(id);
    if (i >= nodes_.size()) return fail(ErrorKind::VNodeLookupFailed, "NodeID {} out of range (size {})", i, nodes_.size());

    return &nodes_[i];
}


Result<NodeID> VNodeTree::find_id(std::string_view name) const {
    auto it = ids_by_name_.find(name);
    if (it == ids_by_name_.end()) return fail(ErrorKind::VNodeLookupFailed, "Could not find VNode: {}", name);

    return it->second;
}


Result<VNode*> VNodeTree::find(std::string_view name) {
    auto id = find_id(name);
    if (!id) return std::unexpected{ std::move(id.error()) }; // Pass "Could not find VNode:: {}" directly as the error

    return get(*id);
}


Result<std::vector<VNode*>> VNodeTree::get_children(NodeID id) {
    auto parent = get(id);
    if (!parent) return add_fail_context(parent, "Parent does not exist");

    std::vector<VNode*> children;
    children.reserve((*parent)->child_ids.size());

    for (const NodeID child_id : (*parent)->child_ids) {
        auto child = get(child_id);
        if (!child) return add_fail_context(child, "When finding children of '{}'", (*parent)->name);

        children.push_back(*child);
    }

    return children;
}


} // namespace dbg