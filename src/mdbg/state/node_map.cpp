#include "mdbg/state/node_map.h"

#include <utility>
#include <vector>


namespace mdbg {

Result<VNode*> NodeMap::add_root(VNode node) {
    node.parent.clear();

    std::string name = node.name;
    auto [it, inserted] = nodes_.try_emplace(std::move(name), std::move(node));
    if (!inserted) return fail(ErrorKind::VNodeAlreadyExists, "Root VNode '{}' already exists", it->first);

    return &it->second;
}

Result<VNode*> NodeMap::add_child(std::string_view parent, VNode child) {
    VNode* owner = find(parent);
    if (!owner) return fail(ErrorKind::VNodeLookupFailed, "No parent '{}' to add child '{}' to", parent, child.name);

    child.parent = owner->name;

    std::string name = child.name;
    auto [it, inserted] = nodes_.try_emplace(std::move(name), std::move(child));
    if (!inserted) return fail(ErrorKind::VNodeAlreadyExists, "Child VNode '{}' of '{}' already exists", it->first, parent);

    owner->children.push_back(it->first); // still valid, unordered_map never moves its elements
    return &it->second;
}

VNode* NodeMap::find(std::string_view name) {
    auto it = nodes_.find(name);
    return it == nodes_.end() ? nullptr : &it->second;
}

const VNode* NodeMap::find(std::string_view name) const {
    auto it = nodes_.find(name);
    return it == nodes_.end() ? nullptr : &it->second;
}

size_t NodeMap::remove(std::string_view name) {
    const VNode* node = find(name);
    if (!node) return 0;

    const std::string key = node->name; // 'name' may be a view into the node we are about to erase
    if (VNode* parent = find(node->parent)) std::erase(parent->children, key);

    return erase_subtree(key);
}

size_t NodeMap::remove_children(std::string_view name, size_t keep) {
    VNode* node = find(name);
    if (!node) return 0;

    size_t removed = 0;
    while (node->children.size() > keep) {
        const std::string child = std::move(node->children.back());
        node->children.pop_back();
        removed += erase_subtree(child);
    }
    return removed;
}

size_t NodeMap::erase_subtree(const std::string& name) {
    auto entry = nodes_.extract(name);
    if (entry.empty()) return 0;

    size_t removed = 1;
    for (const std::string& child : entry.mapped().children) removed += erase_subtree(child);
    return removed;
}

} // namespace mdbg
