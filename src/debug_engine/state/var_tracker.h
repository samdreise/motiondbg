#pragma once

#include <string>
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_nodes.h"
#include "handler.h"
#include "shared/error.h"
#include <iostream>


namespace mdbg {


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
class VarTracker : public Handler {
public:
    explicit VarTracker (Interface& gdb) :  Handler("VarHandler", gdb), log_("VarHandler", "var_tracker_logs.txt") {

    }

    void on_stopped() override;
    void get_stack_variables();
    void get_var_updates();


    Result<> on_variables_listed(const mi::Response& response);
    Result<> on_var_created(const mi::Response& response, std::string var_exp, bool is_arg = false, bool is_shadowed = false);
    Result<> on_var_update(const mi::Response& response);
    Result<> on_children_listed(const mi::Response& response, VNode* parent);

    void print() { stack_variables().print(std::cout); }
    NodeTree& stack_variables() { return gdb_.stack_variables; }
private:
    bool flag = true;
    StatusLogger log_;

    void request_children(VNode* vnode, std::optional<std::string_view> name = std::nullopt);
    void set_var_update_range(const std::string& name); // call for all dynamic varobj
    

};



} // namespace mdbg



