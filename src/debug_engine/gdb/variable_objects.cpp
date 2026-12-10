#include "debug_engine/gdb/variable_objects.h"
#include <array>
#include <cstddef>
#include <cassert>
#include <iostream>
#include "utils/error.h"
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {


std::expected<VNode, utl::Error> VNode::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        //TODO
        return utl::fail(utl::ErrorKind::UnexpectedValue, "VNode must be created from a mi::Value of mi::Value::Tuple type, recieved: v.is_tuple = {}", v.is_tuple());
    }

    VNode vnode;
    
    if (const auto& n = v.find_string("name")) 
        vnode.name = *n;
    else 
        return utl::fail(utl::ErrorKind::ParsedFields, "VNode must be created from a mi::Value containing a field 'name'");
   

  
    if (const auto& unescaped_value = v.find_string("value")) vnode.value = utl::create_unescaped_string(*unescaped_value); // may need unescaping

    if (const auto& nc = v.find_string("numchild")) vnode.numchild = utl::string_view_to_size_t(*nc);

    vnode.exp = v.find_string("exp");
    vnode.type = v.find_string("type");

    vnode.children.reserve(vnode.numchild);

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
        for ( const auto& child : children) {
            std::cout << pad << "  CHILD={\n"; // added 2 spaces
//            child->print(indent + 4);
            std::cout << pad << "  {,\n";
        }
        std::cout << pad << "]\n";
    }
}


} // namespace dbg
