#pragma once

#include <cstddef>

#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/kv_node.h"

namespace dbg::mi {

void print_key_value(const KeyValueString& kv);
void print_key_value_pairs(const KVNode& kvn, size_t indent);
void print_kvnode(const KVNode& kvn, size_t indent);

} // namespace dbg::mi
