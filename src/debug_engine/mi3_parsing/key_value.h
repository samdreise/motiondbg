#pragma once

#include <string_view>
#include <optional>
#include <vector>
#include <cstdint>
#include <string>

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



struct KeyValue;

class KVNode {
public:
    std::vector<KeyValue> key_values;
    std::vector<KVNode> children;

    std::vector<size_t> index;

    bool expanded;
    bool pending;

    std::optional<std::string> get_value(Key key);
    void append_array();
    
};


struct KeyValue {
    Key key;
    std::string value;
};






std::optional<Key> take_key(std::string_view& sv);

std::optional<KeyValue> take_key_value(std::string_view& sv);


std::vector<KeyValue> parse_key_value_pairs(std::string_view& sv);

void create_child_kv_node(KVNode& parent, std::vector<KeyValue>& key_value_pairs);

std::string key_enum_to_string(Key key);

void print_key_value(const KeyValue& kv);
void print_key_value_pairs(const KVNode& kvn, size_t indent);
void print_kvnode(const KVNode& kvn, size_t indent);


} // namespace dbg::mi
