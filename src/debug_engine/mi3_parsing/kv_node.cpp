#include "kv_node.h"


namespace dbg::mi {

KVNode::KVNode( const Value::Tuple& tuple) {

    
    for (const auto& svkv : tuple) {
        auto key = string_to_key(svkv.svkey);
        if (!key) break;

        if (!svkv.value.is_string()) break;
        key_values.emplace_back(KeyValueString{.key = *key, .value = std::string{ *svkv.value.as_string() }});
    }

}





} // namespace dbg::mi
