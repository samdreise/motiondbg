
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <map>
#include <vector>

#include "shared/error.h"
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


enum class NodeID : uint32_t {};


/**
 * @brief - gdb's 'in_scope' field from -var-update, one of "true" / "false" / "invalid"
 */
enum class Scope : uint_fast8_t {
    InScope,
    OutOfScope,     
    Invalid,        // "invalid" - program was recompiled, var should be deleted
};

[[nodiscard]] Result<Scope> scope_from_string(std::string_view sv);

/**
 * @brief - one gdb variable object (can be either the root or child) - stored in a VNodeTree
 * container which handles the parent/child logic and additionally VNode ownership to ensure 
 * growing tree's do not invalidate references to children/parents.
 *
 * Constructed from a Value::Tuple we parsed from gdb's response to either the -var-create or 
 * -var-list-children command (Both commands respectively correspond to whether it is a child or
 * top level "root" variable we create - though this is handled by the callback functions found
 * in stack_handler.h)
 *
 * VNodeTree::add() sets parent / child_ids
 */
struct VNode {

    std::string name;                   // gdb's varobj name, ie "var1" or "var1.child" - unique and so used in map lookup
    std::optional<std::string> exp;     // the expression the user sees, ie "child"
    std::optional<std::string> value;
    std::optional<std::string> type;

    size_t numchild = 0;    // funky behaviour with dynamic objects, check "has_more" aswell

    bool dynamic  = false;  // not present in response = false, dynamic="1" = true
    bool frozen   = false;  // gdb only sends frozen="1" when true with -var-set-frozen
    Scope scope   = Scope::InScope; // gdb's 'in_scope' - only reported on -var-update, so initialize to InScope
                                    // (it should be, given we create our tree from in scope locals)


    std::optional<NodeID> parent;
    std::vector<NodeID> child_ids;      // filled by calling VNodeTree::add() on all corresponding children

    /**
     * @brief - create a VNode from the response of either -var-create (root VNode) 
     * or -var-list-children (child VNode)
     *
     * Fails if v is not a tuple, has no 'name' or 'numchild' (both fields are expected for
     * above commands), or 'value' / 'numchild' can't be read.
     *
     * Note that a missing 'value' is not an error as value may be left empty as there are some cases
     * where it is expected not to have a field, ie:
     *   - the access specifier pseudo-children (public / private / protected)
     *   - structs, arrays and unions when listed with --simple-values
     *
     * Parent / child_ids are left empty initially, filling out the tree is handled by the 'VNodeTree' class which
     * (defined below) which acts as the container for any VNode.
     */
    [[nodiscard]] static Result<VNode> from(const mi::Value& v);
    void print(size_t indent = 0) const;
};



/**
 * @brief - owns every VNode and keeps the parent <-> child links valid via uses NodeID indexing
 * to avoid dangling pointers.
 *
 * Nodes are stored in a std::vector, hence calling add() may invalidate any reference held of a 
 * VNode. Pointers from get() / find() are for immediate use only.
 *
 * @usage:
 *
 *   auto node = tree.get(id);
 *   if (!node) return add_fail_context(node, "updating '{}'", name);
 *   (*node)->value = new_value;    // fine - used straight away
 *   auto child = tree.add(...);    // *node may now be dangling - don't touch it again
 */
class VNodeTree {
public:
    // adds vnode as a root (no parent) or as a child of parent. Fails if the name is taken or parent doesn't exist
    [[nodiscard]] Result<NodeID> add(VNode vnode, std::optional<NodeID> parent = std::nullopt);

    [[nodiscard]] Result<VNode*> get(NodeID id); // VNode* may dangle if add() is called.
    [[nodiscard]] Result<NodeID> find_id(std::string_view name) const;
    [[nodiscard]] Result<VNode*> find(std::string_view name); // VNode* may dangle if add() is called
    [[nodiscard]] Result<std::vector<VNode*>> get_children(NodeID id);

    size_t size() const { return nodes_.size(); }
    void clear() { nodes_.clear(); ids_by_name_.clear(); }

private:
    std::vector<VNode> nodes_;                                  // index via static_cast<size_t>(NodeID)
    std::map<std::string, NodeID, std::less<>> ids_by_name_;
};

}
