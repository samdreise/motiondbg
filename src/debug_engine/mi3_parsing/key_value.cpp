#include "debug_engine/mi3_parsing/key_value.h"


#include <array>
#include <iostream>
#include "utils/string_helpers.h"


namespace dbg::mi {

// std::array + std::string_view: no heap allocation, so this can be constexpr.
// Entries are in the same order as the Key enum, so kKeysAsStrings[i].key == Key(i).
static constexpr std::array<KeyString, 7> kKeysAsStrings = {{
    { .key = Key::Name,     .str = "name"      },
    { .key = Key::Exp,      .str = "exp"       },
    { .key = Key::NumChild, .str = "numchild"  },
    { .key = Key::Value,    .str = "value"     },
    { .key = Key::Type,     .str = "type"      },
    { .key = Key::ThreadId, .str = "thread-id" },
    { .key = Key::HasMore,  .str = "has_more"  },
}};

static_assert([] {
    for (size_t i = 0; i < kKeysAsStrings.size(); ++i) {
        if (static_cast<size_t>(kKeysAsStrings[i].key) != i) return false;
    }
    return true;
}(), "kKeysAsStrings must list every Key in enum order");




std::optional<std::string> KVNode::get_value(Key key) {

    for (const auto& kv : key_values) {
        if (kv.key == key) return kv.value;
    }

    return std::nullopt;

}


// Exact match of a field name ("numchild") to its Key.
static constexpr std::optional<Key> string_to_key(std::string_view str) {
    for (const KeyString& ks : kKeysAsStrings) {
        if (ks.str == str) return ks.key;
    }
    return std::nullopt;
}

std::optional<Key> take_key(std::string_view& sv) {
    
    auto key = utl::take_until_char(sv, '=');
    
    if (!key) {
        return std::nullopt;
    }

    return  string_to_key(*key);

}

std::optional<KeyValue> take_key_value(std::string_view& sv) {
    KeyValue kv;
    auto key = take_key(sv);
    if (!key) return std::nullopt;

    if (!utl::consume_char(sv, '=')) return std::nullopt;

    auto value = utl::take_quoted_field(sv);
    if (!value) return std::nullopt;

    return KeyValue{ .key = *key, .value = std::move(*value) };
}

std::vector<KeyValue> parse_key_value_pairs(std::string_view& sv) {
    std::vector<KeyValue> key_value_pairs;
    while (!sv.empty()) {

        auto kv = take_key_value(sv);
        if (!kv) break;
        
        key_value_pairs.push_back(*kv);
        
        if (!utl::consume_char(sv, ',')) break;
        
    }

    return key_value_pairs;
}

void create_child_kv_node(KVNode& parent, std::vector<KeyValue>& key_value_pairs) {

    auto index = parent.index;
    index.push_back(parent.children.size());    // size pre increment corresponds to base 0 vector accessing index

    parent.children.emplace_back(KVNode{  .key_values = std::move(key_value_pairs), 
                                                .children = {}, 
                                                .index = std::move(index), 
                                                .expanded = false, 
                                                .pending = false });

}


std::string key_enum_to_string(Key key) {
    for (const auto& kv : kKeysAsStrings) {
        if (key == kv.key) {
            return std::string(kv.str);
        }
    }

    return "Key not found";
}

void print_key_value(const KeyValue& kv) {
    std::string key = key_enum_to_string(kv.key);
    std::cout << key << ": " << kv.value << "\n";
}
void print_key_value_pairs(const KVNode& kvn, size_t indent) {

    for (const auto& kv : kvn.key_values) {
        for (size_t i = 0; i < indent; ++i) {
            std::cout << " ";
        }
        print_key_value(kv);
    }
}

void print_kvnode(const KVNode& kvn, size_t indent) {
    for (size_t i = 0; i < indent; ++i) { std::cout << " "; }

    std::cout << "NODE: ";
    for (const auto& i : kvn.index) {
        std::cout << i << ", ";
    }
    std::cout << "\n";


    print_key_value_pairs(kvn, indent);


    if (!kvn.children.empty()) {
        for (size_t i = 0; i < indent; ++i) { std::cout << " "; }
        std::cout << "CHILDREN: " << kvn.children.size() << "\n";

        size_t child_indent = indent + 2;
        for (const auto& child : kvn.children ) {
            print_kvnode(child, child_indent);
        }

        std::cout << "#######################\n";
    }
    std::cout << "\n";


}

} // namespace dbg::mi
