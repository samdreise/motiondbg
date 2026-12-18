
#pragma once

#include <cassert>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "shared/error.h"
#include "mi_record_parser.h"


struct string_view_hash {
    using is_transparent = void;
    std::size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }
};


namespace mdbg {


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
 * in var_tracker.h)
 *
 */
struct VNode {

    std::string name;                   // gdb's varobj name, ie "var1" or "var1.child" - unique and so used in map lookup
    std::optional<std::string> exp;     // the expression the user sees, ie "child"
    std::optional<std::string> value;
    std::optional<std::string> type;

    size_t numchild = 0;    // funky behaviour with dynamic objects, check "has_more" aswell

    bool dynamic  = false;  // not present in response = false, dynamic="1" = true
    bool frozen   = false;  // gdb only sends frozen="1" when true with -var-set-frozen
    bool has_more = false;

    bool root = false;


    VNode* parent = nullptr;
    std::vector<VNode*> children;      // filled by calling VNodeTree::add() on all corresponding children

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

    void print(std::ostream& os, size_t indent = 0) const;

    
};

struct VRoot {

    enum class Shadowed : uint8_t { Not, Inner, Outer };
    VNode *vnode = nullptr;

    std::string symbol_name;

    Scope scope = Scope::InScope;
    Shadowed shadowed = Shadowed::Not;

    bool arg = false;

    bool in_scope() { return scope == Scope::InScope; }
    bool is_shadowed() { return shadowed == Shadowed::Not; }

};


using NodeMap = std::unordered_map<std::string, VNode, string_view_hash, std::equal_to<>>;
using RootMap = std::unordered_map<std::string, VRoot, string_view_hash, std::equal_to<>>;

// roots_ map local / visible variable, by it's actual variable name [exp] onto it's display info + associated VNode (Maps onto a VRoot)
// Bottom layer VNode has the associated flag "root"
class VTree {
public:
    Result<> add_vroot(VRoot& vroot);
    Result<> emplace_vnode_onto_vroot(const mi::Value& v, const std::string_view vnode_symbol_name);
    Result<> add_child_vnode(VNode* parent, const mi::Value& c);
    Result<> remove(VNode* vnode);

    Result<VNode*> get(std::string_view key) { // expect variable to exist
        auto it = nodes_.find(key);

        if (it == nodes_.end()) return fail(ErrorKind::VNodeLookupFailed, "Could not find '{}'", key);

        return &it->second;
    }

    VNode* find(std::string_view key) { // variable might not exist - nullptr if it doesn't
        auto it = nodes_.find(key);

        if (it == nodes_.end()) return nullptr;

        return &it->second;
    }

    void print(std::ostream& os) const;


private:
    RootMap roots_;                     // house all root variables / symbols       >>    maps 'DebugProgramVarNameInstance' onto a VRoot (which then has a ptr to it's values in the CREATED VNode)
    NodeMap nodes_;                     // houses all variables in flat storage     >>    maps 'varX' onto a VNode
};

}
