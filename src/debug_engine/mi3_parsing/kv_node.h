#pragma once

#include <optional>
#include <vector>
#include "key_value.h"

namespace dbg::mi {

class KVNode {
public:
    std::vector<KVString> key_values;
    std::vector<KVNode> children;
    std::vector<size_t> index;

    bool expanded;
    bool pending;

    std::optional<std::string> get_value(Key key);
    size_t num_children();

    void append_array();
    bool get_children(const Record& record);
};


void create_child_kv_node(KVNode& parent, std::vector<KVString>& key_value_pairs);

} // namespace dbg::mi
