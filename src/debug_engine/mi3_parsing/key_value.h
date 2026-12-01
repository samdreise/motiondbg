#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "record.h"

namespace dbg::mi {

enum class Key : uint8_t {
    Name,
    Exp,
    NumChild,
    Value,
    Type,
    ThreadId,
    HasMore,
};

struct KeyString {
    Key key;
    std::string_view str;
};

struct KeyValue {
    Key key;
    std::string value;
};

class KVNode {
public:
    std::vector<KeyValue> key_values;
    std::vector<KVNode> children;
    std::vector<size_t> index;

    bool expanded;
    bool pending;

    std::optional<std::string> get_value(Key key);
    size_t num_children();

    void append_array();
    bool get_children(const Record& record);
};


std::string key_enum_to_string(Key key);


std::optional<Key> take_key(std::string_view& sv);
std::optional<KeyValue> take_key_value(std::string_view& sv);
std::vector<KeyValue> parse_key_value_pairs(std::string_view& sv);

std::optional<std::string_view> take_array_field(std::string_view& sv);
std::optional<std::string_view> take_tuple_field(std::string_view& sv);


void create_child_kv_node(KVNode& parent, std::vector<KeyValue>& key_value_pairs);

} // namespace dbg::mi
