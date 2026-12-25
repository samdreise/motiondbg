#pragma once

#include <string>
#include "mdbg/mi/parser.h"
#include "mdbg/state/frame.h"
#include "mdbg/state/variable.h"
#include "mdbg/session/handler.h"
#include "mdbg/format/error/error.h"


namespace mdbg {


/**
 * @brief - creates the VNodes for every symbol on the callstack
 *
 *   on_stopped()   -var-create          -> on_root_created()      links the root VNode to its VSymbol,
 *                                                                 then requests the root's children
 *
 *                  -var-list-children   -> on_children_listed()   adds one level of children to the root
 *
 * Callbacks generally should capture keys and names to avoid dangling pointers
 */
class VarTracker : public Handler {
public:
    explicit VarTracker (Interface& gdb) :  Handler("VarTracker", gdb) {}

    void on_stopped() override;


private:

    CallStack& stack() { return gdb_.callstack; }

    void request_frame_vars(const Frame& frame);

    void request_root(const VSymbol& symbol, const Block::Key& bk, const Frame::Key& fk);
    Result<> on_root_created(const mi::Response& response, const std::string& display_name, const Block::Key& bk, const Frame::Key& fk);

    // listed_name differs from parent_name only for access specifiers, ie listing "var1.public" adds children to "var1"
    void request_children(const std::string& parent_name, const std::string& listed_name, bool dynamic);
    Result<> on_children_listed(const mi::Response& response, const std::string& parent_name);

};


} // namespace mdbg
