#pragma once

#include <cstddef>

#include "debug_engine/mi3_parsing/key_value.h"

namespace dbg::mi {

void print_key_value(const KVString& kv);
void print_key_value_pairs(const KVNode& kvn, size_t indent);
void print_kvnode(const KVNode& kvn, size_t indent);

} // namespace dbg::mi
