#include "mdbg/state/variable.h"
#include <cstddef>
#include <cassert>
#include <iostream>
#include "mdbg/format/error/error.h"
#include "mdbg/utils/string_helpers.h"

namespace mdbg {



Result<VNode> VNode::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value of mi::Value::Tuple type");
    }

    VNode vnode;

    auto name = v.find_string("name");
    if (!name || name->empty())
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value containing a non empty field 'name'");

    vnode.gdb_name = *name;

    if (auto escaped_value = v.find_string("value")) {
        auto unescaped = utl::create_unescaped_string(*escaped_value);
        if (!unescaped) return add_fail_context(unescaped, "Could not unescape value of VNode '{}'", vnode.gdb_name);
        vnode.value = std::move(*unescaped);
    }

    auto numchild_text = v.find_string("numchild"); // always sent by -var-create and -var-list-children
    if (!numchild_text)
        return fail(ErrorKind::UnexpectedValueField, "VNode '{}' has no 'numchild' field", vnode.gdb_name);

    auto numchild = utl::string_view_to_size_t(*numchild_text);
    if (!numchild) return add_fail_context(numchild, "Could not read numchild of VNode '{}'", vnode.gdb_name);
    vnode.numchild = *numchild;

    vnode.display_exp  = v.find_string("exp");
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


Result<VSymbol> VSymbol::from(const mi::Value& v) {
    if (!v.is_tuple()) return fail(ErrorKind::UnexpectedValueField, "VSymbol must be created from a mi::Value of mi::Value::Tuple type");

    auto name           = v.find_string("name");            if (!name || name->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'name'");
    auto line           = v.find_string("line");            if (!line || line->empty())                     return fail(ErrorKind::UnexpectedValueField, "Missing field 'line'");
    auto arg            = v.find_string("arg");             if (!arg || arg->empty())                       return fail(ErrorKind::UnexpectedValueField, "Missing field 'arg'");
    auto optimized_out  = v.find_string("optimized_out");   if (!optimized_out || optimized_out->empty())   return fail(ErrorKind::UnexpectedValueField, "Missing field 'optimized_out'");
    auto pin            = v.find_string("pin");             if (pin && pin->empty())                        return fail(ErrorKind::UnexpectedValueField, "Empty field 'pin'");

    auto line_num = utl::string_view_to_size_t(*line);     if (!line_num) return add_fail_context(line_num, "Bad field 'line'");

    VSymbol symbol = {
        .display_name = std::string{*name},
        .gdb_name = std::nullopt,
        .pin = std::nullopt,
        .line = *line_num,
        .arg = (*arg == "1"),
        .optimized_out = (*optimized_out == "1"),
    };

    if (pin) symbol.pin = *pin;
    
    return symbol;
}
















// NodeRegistry

VNode* NodeRegistry::find(const std::string_view gdb_name) {
    if (auto it = nodes_.find(gdb_name); it != nodes_.end()) return &it->second;
    return nullptr;
}

Result<VNode*> NodeRegistry::get(const std::string_view gdb_name) {
    VNode* vnode = find(gdb_name);              if (!vnode)  return fail(ErrorKind::VNodeLookupFailed, "Could not find VNode '{}'", gdb_name);
    return vnode;
}

Result<VNode*> NodeRegistry::insert(VNode vnode) {
    std::string gdb_name = vnode.gdb_name;

    auto [it, inserted] = nodes_.try_emplace(gdb_name, std::move(vnode));   if (!inserted) return fail(ErrorKind::VNodeAlreadyExists, "VNode '{}' already exists", gdb_name);
    return &it->second;
}

Result<VNode*> NodeRegistry::create_root(VNode vroot, std::string_view display_name) {
    vroot.display_exp = std::string{display_name};
    vroot.root = true;

    auto root = insert(std::move(vroot));       if (!root)   return add_fail_context(root, "Could not create root VNode with display_name='{}'", display_name);
    return *root;
}

Result<VNode*> NodeRegistry::create_child(std::string_view parent_key, VNode vnode) {
    auto parent = get(parent_key);              if (!parent) return add_fail_context(parent, "Could not find parent of VNode '{}'", vnode.gdb_name);
    vnode.parent = *parent;

    auto child = insert(std::move(vnode));      if (!child)  return add_fail_context(child, "Could not create child of VNode '{}'", parent_key);
    (*parent)->children.push_back(*child);

    return *child;
}

Result<> NodeRegistry::erase(const std::string_view gdb_name) {
    auto vnode = get(gdb_name);                 if (!vnode)  return add_fail_context(vnode, "Could not erase VNode");

    if (VNode* parent = (*vnode)->parent) {
        std::erase(parent->children, *vnode); // removes the parent's non-owning pointer to the child
    }
    erase_subtree(**vnode); // actually deletes the child and it's children

    return {};
}

void NodeRegistry::erase_subtree(VNode& vnode) {
    for (VNode* child : vnode.children) erase_subtree(*child);
    nodes_.erase(nodes_.find(vnode.gdb_name));  // vnode is dangling from here
}



// ScopedVSymbols

Result<VSymbol*> ScopedVSymbols::add(VSymbol vsymbol) {
    std::string display_name = vsymbol.display_name;

    auto [it, inserted] = symbols_.try_emplace(display_name, std::move(vsymbol));   if (!inserted) return fail(ErrorKind::VSymbolAlreadyExists, "VSymbol '{}' already exists in this block", display_name);
    return &it->second;
}

Result<std::pair<VSymbol*, VNode*>> ScopedVSymbols::get(const std::string_view display_name) {
    auto it = symbols_.find(display_name);          if (it == symbols_.end()) { return fail(ErrorKind::VSymbolLookupFailed, "Could not find VSymbol '{}' in this block", display_name); }
    VSymbol& vsymbol = it->second;

    if (!vsymbol.gdb_name) return std::pair<VSymbol*, VNode*>{ &vsymbol, nullptr };     // optimized out, or gdb has not replied yet

    auto vnode = registry_.get(*vsymbol.gdb_name);  if (!vnode) { return add_fail_context(vnode, "VSymbol '{}' has lost its root VNode", display_name); }
    return std::pair{ &vsymbol, *vnode };
}

Result<VNode*> ScopedVSymbols::create_root(const std::string_view display_name, VNode vnode) {
    auto found = get(display_name);             if (!found)   return add_fail_context(found, "Could not create root VNode '{}'", vnode.gdb_name);
    auto [vsymbol, existing] = *found;          if (existing) return fail(ErrorKind::VNodeAlreadyExists, "VSymbol '{}' already has root VNode '{}'", display_name, existing->gdb_name);

    auto root = registry_.create_root(std::move(vnode), display_name);  if (!root) return add_fail_context(root, "Could not create root of VSymbol '{}'", display_name);
    vsymbol->gdb_name = (*root)->gdb_name;

    return *root;
}

Result<> ScopedVSymbols::delete_vnodes() {
    for (auto& [display_name, vsymbol] : symbols_) {
        if (!vsymbol.gdb_name) continue;

        auto erased = registry_.erase(*vsymbol.gdb_name);   if (!erased) return add_fail_context(erased, "Could not delete root of VSymbol '{}'", display_name);
        vsymbol.gdb_name.reset();
    }

    return {};
}






void VNode::print(std::ostream& os, size_t indent) const {
    std::string pad(indent, ' ');

    os << pad << gdb_name << "={\n";
    if (display_exp)   os << pad << " exp="   << *display_exp   << '\n';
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


} // namespace mdbg
