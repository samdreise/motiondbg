#include "debug_engine/gdb/variable_nodes.h"
#include <cstddef>
#include <cassert>
#include <iostream>
#include "shared/error.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace mdbg {

namespace {

std::string_view scope_to_string(Scope scope) {
    switch (scope) {
        case Scope::InScope:    return "true";
        case Scope::OutOfScope: return "false";
        case Scope::Invalid:    return "invalid";
    }
    return "?";
}

} // namespace

Result<Scope> scope_from_string(std::string_view sv) {
    if (sv == "true")    return Scope::InScope;
    if (sv == "false")   return Scope::OutOfScope;
    if (sv == "invalid") return Scope::Invalid;

    return fail(ErrorKind::UnexpectedValueField, "Unknown in_scope value: '{}'", sv);
}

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

    if (auto has_more = v.find_string("has_more")) {
        vnode.has_more = (*has_more == "1");
    }

    return vnode;
}

void VTree::add_vroot(VRoot& vroot) {
    assert(roots_.find(vroot.symbol_name) == roots_.end());

    std::string symbol_name = vroot.symbol_name;

    roots_.emplace(std::move(symbol_name), std::move(vroot));
}


// TODO - vnode_symbol_name currently keys roots_ - this must be replaced with a unique hash similar to that of the FrameKey
Result<> VTree::emplace_vnode_onto_vroot(const mi::Value& v, const std::string_view vnode_symbol_name) {
    // first validate the VNode we are to emplace on a VRoot
    auto result = VNode::from(v);
    if (!result) return add_fail_context(result, "Root variable could not be created");

    // result has a name so we can safely print result->name
    auto roots_iterator = roots_.find(vnode_symbol_name);
    if (roots_iterator == roots_.end()) return fail(ErrorKind::VRootLookupFailed, "Could not emplace '{}' onto a VRoot (No such root named '{}')", result->name, vnode_symbol_name);


    assert(result->parent == nullptr);

    // the exp field is functionally the variables gdb symbol (at the root level at least) name ie 
    // ''' int integer_variable = 23 ''' 
    // has a symbol name 'integer_variable' whereas the corresponding result->name field will be
    // some varX, delegated by the gdbmi3. Result->exp can then be used for lookup of a root vnode's
    // associated VRoot (confusing wording eek)
    result->exp = std::string{ vnode_symbol_name }; 
    result->root = true;    // flag so we know that for this VNode it's associated vnode.exp has an associated vroot

    std::string name = result->name;

    auto [it, inserted] = nodes_.emplace(std::string{name}, std::move(*result));
    if (!inserted)
        return fail(ErrorKind::VNodeAlreadyExists, "Attempted to add duplicate root VNode '{}' to tree", result->name);

    roots_iterator->second.vnode = &it->second; // Assign the VRoot it's top level vnode where vnode.root = true
    return {};
}


Result<> VTree::add_child_vnode(VNode* parent, const mi::Value& c) {
    // conditions should have all been verified before function call
    assert(parent);
    assert(c.find_string("name"));

    std::string_view child_name = *c.find_string("name");

    auto result = VNode::from(c);
    if (!result) return add_fail_context(result, "Could not add child '{}' to parent '{}'", child_name, parent->name);
   
    auto it = nodes_.find(result->name);
    if (it != nodes_.end()) return fail(ErrorKind::VNodeAlreadyExists, "Attempted to add duplicate VNode '{}' as a child of '{}'", result->name, parent->name);
    
    result->parent = parent; // assign parent to the child after ensuring we haven't accidently duplicated

    nodes_.emplace( std::string{ child_name }, std::move( *result ) ); // move child into the nodes_ map

    it = nodes_.find(child_name); // take a reference after emplacing so parent doesn't have a dangling child pointer

    parent->children.push_back(&it->second); // add child's pointer to parent

    return {};
}

Result<> VTree::remove(VNode* vnode) {

    assert(nodes_.find(vnode->name) != nodes_.end()); // should be impossible state, have done plenty of checking elsewhere

    std::string_view name = vnode->name;
    
    while (!vnode->children.empty()) {
        auto rm = remove(vnode->children.back());
        if (!rm) return add_fail_context(rm, "Could not remove VNode '{}', child not found", name);
    }

    if (vnode->parent) {
        VNode* parent = vnode->parent;
        std::erase(parent->children, vnode);
    }



    nodes_.erase(name);

    return {};
}

void VNode::print(std::ostream& os, size_t indent) const {
    std::string pad(indent, ' ');

    os << pad << name << "={\n";
    if (exp)   os << pad << " exp="   << *exp   << '\n';
    if (value) os << pad << " value=" << *value << '\n';
    if (type)  os << pad << " type="  << *type  << '\n';
    os << pad << " numchild=" << numchild << '\n';
    if (dynamic)  os << pad << " dynamic=1\n";
    if (frozen)   os << pad << " frozen=1\n";
    if (has_more) os << pad << " has_more=1\n";

    if (!children.empty()) {
        os << pad << " children=[\n";
        for (const VNode* child : children) {
            child->print(os, indent + 2);
        }
        os << pad << " ]\n";
    }

    os << pad << "}\n";
}

void VTree::print(std::ostream& os) const {
    //for (const std::string& name : root_k_) {
    //    auto it = nodes_.find(name);
    //    if (it != nodes_.end()) it->second.print(os);
    //}
}

} // namespace mdbg
