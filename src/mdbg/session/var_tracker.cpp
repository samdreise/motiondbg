#include "mdbg/session/var_tracker.h"
#include <cassert>
#include <format>
#include <print>

namespace mdbg {

namespace {

constexpr size_t kMaxChildrenPerList = 100;

// public / private / protected come listed as the 1-3 children of a class/struct and do not have a type
bool is_access_specifier(const VNode& vnode) {
    return !vnode.type && (vnode.display_exp == "public" || vnode.display_exp == "private" || vnode.display_exp == "protected");
}

// Pretty printed objects may report that they are dynamic
// instead of listing an actual value for numchild (may be 0)
// so we look for numchild > 0 or dynamic=1 as our signal
// for a given VNode having children
//
// Asking for a range, ie "-var-list-children var1 0 100", only limits the work for dynamic
// objects (std::vector etc). For a plain array (int a[5000000]) gdb first creates a varobj for
// every element and only then replies with the 100 asked for, so it stalls and eats memory.
// Hence plain objects with too many children are not listed at all.
bool may_list_children(const VNode& vnode) {
    return vnode.dynamic || (vnode.numchild > 0 && vnode.numchild <= kMaxChildrenPerList);
}

} // namespace



void VarTracker::on_stopped() {
    for (const auto& [key, frame] : stack().frames()) {
        if (frame) request_frame_vars(*frame);
    }
}

void VarTracker::request_frame_vars(const Frame& frame) {
    for (const Block& block : frame.blocks()) {
        for (const auto& [display_name, symbol] : block.vsymbols.symbols()) {
            if (symbol.created || !symbol.pin) continue; // optimized out / register variables have no pin

            symbol.created = true;
            request_root(symbol, block.key, frame.key());
        }
    }
}


void VarTracker::request_root(const VSymbol& symbol, const Block::Key& bk, const Frame::Key& fk) {
    assert(symbol.pin);
    request_command(std::format("-var-create - @ *{}", *symbol.pin), [this, display_name = symbol.display_name, bk, fk](const mi::Response& response) {
        return on_root_created(response, display_name, bk, fk);
    });
}

Result<> VarTracker::on_root_created(const mi::Response& response, const std::string& display_name, const Block::Key& bk, const Frame::Key& fk) {
    auto vnode = VNode::from(response.get());   if (!vnode) return add_fail_context(vnode, "Could not read root VNode of '{}'", display_name);

    KeyedStackFrame* entry = stack().find_frame(fk);
    Block* block = (entry && entry->second) ? entry->second->find_block(bk) : nullptr;

    if (!block) { // went out of scope before the response arrived
        request_command(std::format("-var-delete {}", vnode->gdb_name));
        return {};
    }

    auto root = block->vsymbols.create_root(display_name, std::move(*vnode));   if (!root) return add_fail_context(root, "Could not create '{}' in frame '{}'", display_name, fk.func);

    std::println(log_os_, "created root '{}'", display_name);
    (*root)->print(log_os_);

    if (may_list_children(**root)) request_children((*root)->gdb_name, (*root)->gdb_name, (*root)->dynamic);

    return {};
}


void VarTracker::request_children(const std::string& parent_name, const std::string& listed_name, bool dynamic) {
    std::string command = std::format("-var-list-children --simple-values {}", listed_name);
    if (dynamic) command += std::format(" 0 {}", kMaxChildrenPerList);

    request_command(std::move(command), [this, parent_name](const mi::Response& response) {
        return on_children_listed(response, parent_name);
    });
}

Result<> VarTracker::on_children_listed(const mi::Response& response, const std::string& parent_name) {
    VNode* parent = stack().nodes().find(parent_name);  if (!parent) return {}; // went out of scope before the reply arrived

    const mi::Value* children = response.find("children");  if (!children) return {}; // ie an empty vector
    if (!children->is_list()) return fail(ErrorKind::UnexpectedValueField, "-var-list-children 'children' was not a list: {}", response.get_line());

    for (const mi::Value& listed : *children->as_list()) {
        auto vnode = VNode::from(listed);   if (!vnode) return add_fail_context(vnode, "Could not read child of '{}'", parent_name);

        if (is_access_specifier(*vnode)) {
            request_children(parent_name, vnode->gdb_name, false);
            continue;
        }

        auto child = stack().nodes().create_child(parent_name, std::move(*vnode));  if (!child) return add_fail_context(child, "Could not add child to '{}'", parent_name);
    }

    std::println(log_os_, "listed children of '{}'", parent_name);
    parent->print(log_os_);

    return {};
}


} // namespace mdbg
