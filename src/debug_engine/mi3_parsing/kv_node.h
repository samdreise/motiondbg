#pragma once

#include <optional>
#include <vector>
#include "key_value.h"
#include "record_parser.h"



namespace dbg::mi {

class KVNode {
public:
    KVNode( const Value::Tuple& tuple );

    std::vector<KeyValueString> key_values;
    std::vector<KVNode> children;
    std::vector<size_t> index;

    bool expanded;
    bool pending;

    std::optional<std::string> get_value(Key key);
    size_t num_children();

};


void create_child_kv_node(KVNode& parent, std::vector<KeyValueString>& key_value_pairs);

} // namespace dbg::mi
