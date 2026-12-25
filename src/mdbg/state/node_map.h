#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "mdbg/format/error/error.h"
#include "mdbg/state/variable.h"


namespace mdbg {

/**
 * @brief - the single owner of every VNode in the program, keyed by gdb's varobj name.
 *
 * Everything else (Blocks, parent / child links, callbacks waiting on gdb) holds names and looks
 * nodes up here. Don't store the VNode* handed out by find() / add_*(), store its name.
 *
 * Which nodes are visible where is not the map's concern: each Block lists the names of its own roots.
 */
class NodeMap {
public:
    Result<VNode*> add_root(VNode node);
    Result<VNode*> add_child(std::string_view parent, VNode child);

    VNode* find(std::string_view name); // nullptr if missing
    const VNode* find(std::string_view name) const;

    // removes the node, everything below it, and its entry in its parent. Returns the number of nodes removed
    size_t remove(std::string_view name);
    size_t remove_children(std::string_view name, size_t keep = 0); // drops all but the first 'keep' children

    size_t size() const { return nodes_.size(); }
    bool empty()  const { return nodes_.empty(); }

private:
    struct NameHash {
        using is_transparent = void; // allows lookup by string_view without building a string
        size_t operator()(std::string_view sv) const noexcept { return std::hash<std::string_view>{}(sv); }
    };

    size_t erase_subtree(const std::string& name);

    std::unordered_map<std::string, VNode, NameHash, std::equal_to<>> nodes_;
};

} // namespace mdbg
