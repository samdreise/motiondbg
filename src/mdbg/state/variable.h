
#pragma once

#include <cassert>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "mdbg/format/error/error.h"
#include "mdbg/mi/parser.h"


struct string_view_hash {
    using is_transparent = void;
    std::size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }
};


namespace mdbg {



/**
 * @brief - one gdb variable object (can be either the root or child) - owned by the NodeRegistry,
 * which handles the parent/child logic and keeps a VNode's address stable until it is erased.
 *
 * Constructed from a Value::Tuple we parsed from gdb's response to either the -var-create or 
 * -var-list-children command (Both commands respectively correspond to whether it is a child or
 * top level "root" variable we create - though this is handled by the callback functions found
 * in var_tracker.h)
 *
 */
struct VNode {

    std::string gdb_name;                   // gdb's varobj name, ie "var1" or "var1.child" - unique and so used in map lookup
    std::optional<std::string> display_exp;     // the expression the user sees, ie "child"
    std::optional<std::string> value;
    std::optional<std::string> type;

    size_t numchild = 0;    // funky behaviour with dynamic objects, check "has_more" aswell

    bool dynamic  = false;  // not present in response = false, dynamic="1" = true
    bool frozen   = false;  // gdb only sends frozen="1" when true with -var-set-frozen
    bool has_more = false;

    bool root = false;


    VNode* parent = nullptr;
    std::vector<VNode*> children;      // filled by NodeRegistry::create_child()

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
     * Parent / children are left empty initially, filling out the tree is handled by the NodeRegistry (defined below).
     */
    [[nodiscard]] static Result<VNode> from(const mi::Value& v);

    void print(std::ostream& os, size_t indent = 0) const;

    
};



struct VSymbol {
    std::string display_name;

    std::optional<std::string> gdb_name; // var1, var2 etc assigned after -var-create
    
    std::optional<std::string> pin;

    size_t line; // TODO : display an <undeclared> tag if we are not past this function line yet
    bool arg = false;
    bool optimized_out = false; // TODO add handling for optimized out variables

    mutable bool created = false; // true after -var-create has been requested

    static Result<VSymbol> from(const mi::Value& v);
};


using VNodeMap = std::unordered_map<std::string, VNode, string_view_hash, std::equal_to<>>;
using SymbolMap = std::unordered_map<std::string, VSymbol, string_view_hash, std::equal_to<>>;


class NodeRegistry {
public:

    NodeRegistry() = default;
    NodeRegistry(const NodeRegistry&)               = delete;
    NodeRegistry& operator=(const NodeRegistry&)    = delete;
    NodeRegistry(const NodeRegistry&&)              = delete;
    NodeRegistry& operator=(const NodeRegistry&&)   = delete;



    VNode* find(const std::string_view gdb_name);
    Result<VNode*> get(const std::string_view gdb_name);

    Result<VNode*> create_root(VNode vroot, std::string_view display_name);
    Result<VNode*> create_child(std::string_view parent_key, VNode vnode);


    Result<> erase(const std::string_view gdb_name);

private:
    Result<VNode*> insert(VNode vnode);     // helper
    void erase_subtree(VNode& vnode);

    VNodeMap nodes_;
};


class ScopedVSymbols {
public:

    explicit ScopedVSymbols(NodeRegistry& registry) : registry_(registry) {}

    ScopedVSymbols(const ScopedVSymbols&) = delete;     
    ScopedVSymbols(ScopedVSymbols&&)      = default;

    Result<VSymbol*> add(VSymbol vsymbol);                                          // when the block is listed
    Result<VNode*> create_root(const std::string_view display_name, VNode vnode);   // when gdb replies to -var-create

    Result<std::pair<VSymbol*, VNode*>> get(const std::string_view display_name);   // VNode* is nullptr until create_root()


    Result<> delete_vnodes();

    const SymbolMap& symbols() const { return symbols_; }

private:

    SymbolMap symbols_;
    NodeRegistry& registry_;

};




}

