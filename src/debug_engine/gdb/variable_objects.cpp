#include "debug_engine/gdb/variable_objects.h"
#include <array>
#include <cstddef>
#include <cassert>
#include <iostream>
#include "utils/trace.h"
#include "utils/string_helpers.h"

namespace dbg {



VNode::VNode(const mi::Value& v) {
    if (!v.is_tuple()) {
        //TODO
        return;
    }
    
    // name and type are explicitly required to create a vnode
    if (const auto& n = v.find_string("name")) name = *n;
  
    if (const auto& unescaped_value = v.find_string("value")) value = utl::create_unescaped_string(*unescaped_value); // may need unescaping

    if (const auto& nc = v.find_string("numchild")) numchild = utl::string_view_to_size_t(*nc);

    exp = v.find_string("exp");
    type = v.find_string("type");

    children.reserve(numchild);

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
            child->print(indent + 4);
            std::cout << pad << "  {,\n";
        }
        std::cout << pad << "]\n";
    }
}


} // namespace dbg
