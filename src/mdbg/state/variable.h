#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "mdbg/format/error/error.h"
#include "mdbg/mi/parser.h"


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
 * @brief - one gdb variable object, either a root (a symbol in some Block) or a child (struct member,
 * array element etc).
 *
 * VNodes are owned by the NodeMap and nothing else. Parent / children are held as varobj names rather
 * than pointers, so a node that has since been deleted is just a failed lookup and never a dangling pointer.
 */
struct VNode {

    std::string name;                   // gdb's varobj name, ie "var1" or "var1.child" - unique and so used in map lookup
    std::optional<std::string> exp;     // the expression the user sees, ie "child" - the symbol's name for a root
    std::optional<std::string> value;
    std::optional<std::string> type;

    size_t numchild = 0;    // gdb reports 0 for dynamic objects until their children are listed, see may_have_children()

    bool dynamic  = false;  // not present in response = false, dynamic="1" = true
    bool frozen   = false;  // gdb only sends frozen="1" when true with -var-set-frozen
    bool has_more = false;
    bool arg      = false;  // root is a function arguement

    std::string parent;                 // empty for a root
    std::vector<std::string> children;  // in the order gdb listed them

    bool is_root() const { return parent.empty(); }

    // pretty printed objects may report dynamic=1 rather than a real numchild
    bool may_have_children() const { return numchild > 0 || dynamic; }

    /**
     * @brief - create a VNode from the response of either -var-create (root) or one entry of
     * -var-list-children (child). parent / children are filled in by the NodeMap.
     *
     * Fails if v is not a tuple, has no 'name' or 'numchild', or 'value' / 'numchild' can't be read.
     *
     * A missing 'value' is not an error, ie structs, arrays and unions listed with --simple-values
     */
    [[nodiscard]] static Result<VNode> from(const mi::Value& v);
};

} // namespace mdbg
