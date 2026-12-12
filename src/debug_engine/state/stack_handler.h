#pragma once

#include <string>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"
#include "handler.h"
#include "shared/error.h"


namespace dbg {

/**
 * @brief - builds and updates the tree of locals (gdb_.state.locals) for the current frame
 *
 *   get_locals()   -stack-list-locals  -> on_locals_listed()   >> Sends -var-create for each local
 *                  to create the top/root level local variable object in the VNode tree.
 *
 *                  -var-create                  -> on_var_created()       Adds the top/root level 
 *                  variable to the VNodeTree. If numchild != 0, we then request -var-list-chilren
 *                  for this VNode's vnode.name
 *
 *                  -var-list-children           -> on_children_listed()   parses all child VNodes from
 *                  the response, then adds the created children to their parent so they can be logically
 *                  displayed as a tree. This layers is called, recursively on children of children
 *                  to fully build out the VNodeTree.
 *           
 *
 *   on_stopped()   -var-update --all-values *   -> on_var_update()        updates values / scope
 *
 * Callbacks capture NodeIDs, never VNode& / VNode* - the tree can grow (and move its nodes) before a reply arrives.
 */
class StackHandler : public Handler {
public:
    explicit StackHandler (GdbInterface& gdb) : Handler("StackHandler", gdb) {}

    void on_stopped() override;
    void get_locals();

private:
    VNodeTree& tree() { return gdb_.state.locals; }

    void request_children(NodeID parent, const std::string& varobj_name);
    void set_var_update_range_limit(const std::string& varobj_name); // call for all dynamic varobj

    Result<> on_locals_listed(const mi::Response& response);
    Result<> on_var_created(const mi::Response& response, const std::string& exp);
    Result<> on_children_listed(const mi::Response& response, NodeID parent);
    Result<> on_var_update(const mi::Response& response);
};


} // namespace dbg
