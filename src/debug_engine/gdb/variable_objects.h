
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <map>
#include <optional>
#include <expected>

#include "utils/error.h"
#include "mi_record_parser.h"


namespace dbg {

/*
 * @brief - every field name gdb can put in the output of the -var-* commands
 *
 *   -var-create                 name, numchild, value, type, thread-id, has_more, dynamic, displayhint
 *   -var-list-children          numchild, has_more, children=[child={name, exp, numchild, value, type, thread-id, frozen, ...}]
 *   -var-update                 changelist=[{name, value, in_scope, type_changed, new_type, new_num_children, new_children, ...}]
 *   -var-info-expression        lang, exp
 *   -var-info-path-expression   path_expr
 *   -var-show-attributes        attr
 *   -var-show-format / -var-set-format   format
*/
enum class Keynum : int_fast8_t {
    // -var-create / child fields
    Name,               // name
    Exp,                // exp
    NumChild,           // numchild
    Value,              // value
    Type,               // type
    ThreadId,           // thread-id
    HasMore,            // has_more
    DisplayHint,        // displayhint
    Dynamic,            // dynamic
    Frozen,             // frozen

    // -var-list-children
    Children,           // children
    Child,              // child

    // -var-update
    ChangeList,         // changelist
    InScope,            // in_scope
    TypeChanged,        // type_changed
    NewType,            // new_type
    NewNumChildren,     // new_num_children
    NewChildren,        // new_children

    // -var-info-* / -var-show-* / -var-set-format
    Lang,               // lang
    PathExpr,           // path_expr
    Attr,               // attr
    Format,             // format
};

std::optional<Keynum> string_view_to_keynum(std::string_view sv);
std::string_view keynum_to_string(Keynum keynum);


enum class NodeID : uint32_t {};
constexpr NodeID kNoNode{ UINT32_MAX };

struct VNode {

    std::string name;
    std::optional<std::string> exp;
    std::optional<std::string> value;
    std::optional<std::string> type;

    size_t numchild;

    bool dynamic;
    bool frozen;
    bool in_scope;
    
    NodeID parent = kNoNode;
    std::vector<NodeID> child_ids;


    [[nodiscard]] static std::expected<VNode, utl::Error> from(const mi::Value& v);
    void print(size_t indent = 0) const;

};



class VNodeTree {
public:
    std::expected<VNode*, utl::Error> find(NodeID id) {
        const auto i = static_cast<size_t>(id);
        if (i >= nodes_.size()) return fail(utl::ErrorKind::VNodeNotFound, "NodeID {} out of range (size {})", i, nodes_.size());

        return &nodes_[i];
    }

    NodeID add(VNode& vnode) {
        NodeID id{ static_cast<uint32_t>(nodes_.size()) };
        nodes_.push_back(std::move(vnode));
        map_.emplace(nodes_[static_cast<size_t>(id)].name, id);
        return id;
    }

    std::expected<VNode*, utl::Error> find(std::string name) {
        auto it = map_.find(name);
        
        if (it == map_.end()) return fail(utl::ErrorKind::VNodeNotFound, "Could not find VNode: {}", name);

        auto& vnode = nodes_[static_cast<size_t>(it->second)];

        return &nodes_[static_cast<size_t>(it->second)];
    }


    std::expected<std::vector<VNode*>, utl::Error> get_children(NodeID id) {
        auto& parent = nodes_[static_cast<size_t>(id)];
        std::vector<VNode*> children;

        children.reserve(parent.numchild);
        for (const auto child_id : parent.child_ids) {
            auto child = find(child_id);
            if (!child) {
                utl::Error e = std::move(child.error());
                e.message = std::format("When finding children of '{}': {}", parent.name, e.message);
                return std::unexpected{ std::move(e) };
            }

            children.push_back(*child);
        }

        return children;
    }
    
    
private:
    std::vector<VNode> nodes_;
    std::map<std::string, NodeID> map_;
};

}
