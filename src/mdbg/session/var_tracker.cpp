#include "var_tracker.h"
#include <expected>
#include <format>
#include "mdbg/state/frame.h"
#include "mdbg/mi/parser.h"
#include "mdbg/state/variable.h"
#include "mdbg/format/error/error.h"
#include "mdbg/format/logging/logging.h"
#include "mdbg/utils/trace.h"
#include "mdbg/utils/string_helpers.h"

namespace mdbg {

namespace {

constexpr int kMaxChildrenPerList = 100;

bool is_access_specifier(const mi::Value& child) {
    assert(child.is_tuple());

    return !child.find("type") && child.find("exp") && (*child.find_string("exp") == "public" || *child.find_string("exp") == "private" || *child.find_string("exp") == "protected");
}

// Pretty printed objects may report that they are dynamic 
// instead of listing an actual value for numchild (may be 0) 
// so we look for numchild > 0 or dynamic=1 as our signal 
// for a given VNode having children
bool has_children(const VNode* vnode) {
    return vnode->numchild > 0 || vnode->dynamic; 
}

} // namespace



void VarTracker::on_stopped() {
    for (const KeyedStackFrame& keyed_stackframe : callstack().frames()) {
        if (keyed_stackframe.second) {
            get_frame_vars(*keyed_stackframe.second);
        }
    }
}

void VarTracker::get_frame_vars(const Frame& frame) {
    for (const auto& block : frame.blocks()) {

        // iterate through all symbols in each block of the frame
        for (const auto& symbol : block.symbols ) {
            if (symbol.optimized_out || symbol.created) continue;
            assert(symbol.pin);
            symbol.created = true;
            request_vroot_creation(symbol, block.key, frame.key());
        }
    }
}

void VarTracker::request_vroot_creation(const Block::Symbol& symbol, const Block::Key& bk, const Frame::Key& fk) {
    assert(symbol.pin);
    request_command(std::format("-var-create - @ *{}", *symbol.pin), [this, symbol, bk, fk](const mi::Response& response) {
        return on_vroot_created(response, symbol, bk, fk);
    });
}


void VarTracker::set_var_update_range(const std::string& name) {

    // similarly to capping the listed children from idx 0 - 100 -var-update 
    // must also be sent with a max range flag or EVERYTHING WILL BE DESTROYED
    // when we attempt to update 5,000,000,000 children
    request_command(std::format("-var-set-update-range {} 0 {}", name, kMaxChildrenPerList));
}

Result<> VarTracker::on_vroot_created(const mi::Response& response, const Block::Symbol& symbol, const Block::Key& bk, const Frame::Key& fk) {

    auto keyed_stackframe = callstack().find_frame(fk);
    if (!keyed_stackframe || !keyed_stackframe->second) return {};

    const auto& v = response.get();
    VRoot vroot;

    vroot.display_name = symbol.name;
    vroot.arg = symbol.arg;

    auto vnode = VNode::from(v);
    if (!vnode) return add_fail_context(vnode, "Could not create vroot '{}'", vroot.display_name);
   
    auto frame = *keyed_stackframe->second;

    for (const auto& block : frame.blocks()) {
        if (block.key != bk) continue;
        
        auto inserted = block.vtree.add_vroot(vroot); // inserted (if successful) will be a pointer to the heap address of the move constructed VRoot from our 'vroot'
        if (!inserted) return add_fail_context(inserted, "");

        auto emplaced = block.vtree.emplace_vnode_onto_vroot(v, **inserted); // double dereference as emplace_vnode_onto_vroot takes a reference not a pointer -> TODO takes a pointer instead?

        if (!emplaced) return std::unexpected(emplaced.error());

        vroot = **inserted; // update convenience variable after move for printing
        std::println(log_os_, "######EMPLACED###### \n '{}'", vroot.display_name);
        vroot.vnode->print(log_os_);
        break;
    }

    return {};

}

Result<> VarTracker::on_variables_listed(const mi::Response& listed_variables) {
    const mi::Value* variable_list = listed_variables.find("variables");
    if (!variable_list || !variable_list->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-stack-list-variables reply has no 'variables' list");

    std::println("GOT LISTED VARIABLES:");
    std::println("\n\n");
    // stack-list-variables --simple-values may return the following fields:
    // name=
    // type=
    // value=
    //
    // ##OPTIONAL##
    //
    // --SHADOWED VARIABLES--
    // # following fields may be given for a shadowed variable pair ie some:
    // func foo() {
    //      int a = 0; // 'outer' shadowed variable         [shadowed=1]
    //      {
    //          int a = 0; // 'inner' shadowed variable
    //      }
    //
    // }
    //
    // # (shadowed=true will come with the outer shadowed variable)
    //
    // filename=
    // fullname=
    // line=
    // shadowed=1 // 'outer' a will have this flag
    //
    //
    // --FUNCTION ARGUEMENTS--
    // func bar(int b, int c) {
    //      ...
    // }
    //
    // arg=1                // for both b & c
    for (const mi::Value& var : *variable_list->as_list()) {
        const auto var_name = var.find_string("name");
        if (!var_name) return fail(ErrorKind::UnexpectedValueField, "-stack-list-variables entry was not a string");


        bool duplicated = false;


        //const auto var_arg = var.find_string("arg");
        //if (var_arg) {
        //    func_name = "::" + gdb_.stop_event()->frame->func;
        //}
        

        
        if (!duplicated) {
            std::println("Creating variable: {}", *var_name);
            //request_command(std::format("-var-create - * {}", *var_name), [var_exp = std::string{*var_name}, this](const mi::Response& response) mutable { 
                //return on_var_created(response, std::move(var_exp));
            //});
        }
    }


    return {};
}


void VarTracker::request_children(VNode* vnode, std::optional<std::string_view> name) {
    std::string_view parent_name;

    if (name) {
        parent_name = (*name);
    } else {
        parent_name = vnode->name;
    }

    if (vnode->dynamic) {
        request_command(
            std::format("-var-list-children --simple-values {} 0 {}", parent_name, kMaxChildrenPerList),
            [this, vnode](const mi::Response& response){
                return on_children_listed(response, vnode);
            });

    } else {

        request_command(
            std::format("-var-list-children --simple-values {}", parent_name),
            [this, vnode](const mi::Response& response){
                return on_children_listed(response, vnode);
            });

    }
};

Result<> VarTracker::on_children_listed(const mi::Response& response, VNode* parent) { 

    const mi::Value* children = response.find("children");
    if (!children) return {};
    if (!children->is_list()) return fail(ErrorKind::UnexpectedValueField, "-var-list-children 'children' was not a list: {}", response.get_line());

    for (const auto& child : *children->as_list()) {

        auto name = child.find_string("name");

        if (is_access_specifier(child)) {

            if (!name) return fail(ErrorKind::UnexpectedValueField, "Field 'name' was missing from 'child' in response: {}", response.get_line());

            request_children(parent, name);
            continue;
        }

        
        
    }

    
    return {};
}

Result<> VarTracker::on_var_update(const mi::Response& response) {
    const mi::Value* changelist = response.find("changelist");
    if (!changelist || !changelist->is_list())
        return fail(ErrorKind::UnexpectedValueField, "-var-update reply has no 'changelist' list, responded: {}", response.get_line());

    std::println("{}CHANGELIST:", ansi::bright_blue);
    std::println("{}", ansi::reset);

    for (const mi::Value& change : *changelist->as_list()) {
        auto name = change.find_string("name");
        if (!name) return fail(ErrorKind::UnexpectedValueField, "-var-update did not provide needed field 'name', responded: {}", response.get_line());
        
        

//        if (!vnode) {
//            continue; // access specifier (we hope)
//        }
//
//        if (auto in_scope = change.find_string("in_scope")) {
//            auto scope = scope_from_string(*in_scope);
//
//
//            if (!scope) return add_fail_context(scope, "Reading in_scope of '{}'", *name);
//
//            if (*scope == Scope::Invalid) {
//                auto rm = stack_variables().remove(vnode);
//                if (!rm) return add_fail_context(rm, "While attempting to update '{}'", *name);
//                continue;
//            }
//
//            if (*scope == Scope::OutOfScope) {
//                std::println("name={} exp={} went out of scope, removing...\n\n\n\n", vnode->name, *vnode->exp);
//                request_command(std::format("-var-delete {}", vnode->name), nullptr);
//                auto rm = stack_variables().remove(vnode);
//                if (!rm) return add_fail_context(rm, "Could not remove '{}' on stack frame exit", *name);
//                continue;
//
//            }
//
//        }
//
//        if (auto updated_value = change.find_string("value")) {
//            auto value = utl::create_unescaped_string(*updated_value);
//            if (!value) return add_fail_context(value, "Reading new value of '{}'", *name);
//            vnode->value = std::move(*value);
//        }
//
//        if (auto new_num_children = change.find_string("new_num_children")) {
//
//            auto new_count = utl::string_view_to_size_t(*new_num_children);
//            if (!new_count) return add_fail_context(new_count, "Could not update variable '{}'", *name);
//
//
//            // handles the case that the dynamic array got larger
//            if (auto new_children = change.find("new_children")) {
//                if (!new_children || !new_children->is_list()) return fail(ErrorKind::UnexpectedValueField, "Could not find needed field 'new_children'");
//
//            }
//
//            vnode->numchild = *new_count;
//        }
//
    }

    return {};
}


} // namespace mdbg
