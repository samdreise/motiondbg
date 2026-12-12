#include "debug_engine/gdb/variable_objects.h"
#include <array>
#include <cstddef>
#include <cassert>
#include <iostream>
#include "shared/error.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {


std::expected<VNode, Error> VNode::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value of mi::Value::Tuple type, recieved: v.is_tuple = {}", v.is_tuple());
    }

    VNode vnode;
    
    if (const auto& n = v.find_string("name")) 
        vnode.name = *n;
    else 
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value containing a field 'name'");
   

  
    if (const auto& escaped_value = v.find_string("value")) {
        auto unescaped = utl::create_unescaped_string(*escaped_value);
        if (!unescaped) return add_fail_context(std::move(unescaped.error()), "Could not unescape value of VNode '{}'", vnode.name);
        vnode.value = std::move(*unescaped);
    }

    if (const auto& nc = v.find_string("numchild")) {
        auto numchild = utl::string_view_to_size_t(*nc);
        if (!numchild) return add_fail_context(std::move(numchild.error()), "Could not read numchild of VNode '{}'", vnode.name);
        vnode.numchild = *numchild;
    }

    vnode.exp = v.find_string("exp");
    vnode.type = v.find_string("type");

    vnode.child_ids.reserve(vnode.numchild);

    return vnode;

}


void VNode::print(size_t indent) const {
    std::string pad(indent, ' ');
    std::cout << pad << "name=" << name << "\n";
    if (exp) std::cout << pad << "exp=" << *exp << "\n";
    if (value) std::cout << pad << "value=" << *value << "\n";
    if (type) std::cout << pad << "type=" << *type << "\n";
    std::cout << pad << "numchild=" << numchild << "\n";
    
    if (numchild != 0) {
        std::cout << pad << "CHILDREN=[\n";
//        for ( const auto& child : children) {
//            std::cout << pad << "  CHILD={\n"; // added 2 spaces
//            child->print(indent + 4);
//            std::cout << pad << "  {,\n";
//        }
        std::cout << pad << "]\n";
    }
}


} // namespace dbg
