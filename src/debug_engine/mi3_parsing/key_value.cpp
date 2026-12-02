#include "debug_engine/mi3_parsing/key_value.h"

#include <array>
#include <iostream>

#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"

namespace dbg::mi {

//entries are in the same order as the Key enum to ensure kKeysAsStrings[i].key == Key(i).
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


// Exact match of a field name ("numchild") to its Key.
static constexpr std::optional<Key> string_to_key(std::string_view str) {
    for (const KeyString& ks : kKeysAsStrings) {
        if (ks.str == str) return ks.key;
    }
    return std::nullopt;
}

std::string key_enum_to_string(Key key) {
    for (const auto& kv : kKeysAsStrings) {
        if (key == kv.key) return std::string(kv.str);
    }
    return "Key not found";
}


std::optional<Key> take_key(std::string_view& sv) {
    auto key = utl::take_until_char(sv, '=');
    if (!key) return std::nullopt;

    return string_to_key(*key);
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


std::optional<std::string> KVNode::get_value(Key key) {
    for (const auto& kv : key_values) {
        if (kv.key == key) return kv.value;
    }
    return std::nullopt;
}

size_t KVNode::num_children() {
    auto numchild = get_value(Key::NumChild);
    if (!numchild) return 0;

    return static_cast<size_t>(std::stoi(*numchild));
}

bool KVNode::get_children(const Record& record) {
    auto s = record_response_status_ok(record, "done,");
    if (!s) return false;
    std::string_view sv = *s;

    auto kv = take_key_value(sv);
    if (!kv || kv->key != mi::Key::NumChild) return false;

    auto numchild = static_cast<size_t>(std::stoi(kv->value));
    if (!utl::consume_char(sv, ',')) return false;

    std::cout << "NumChild: " << numchild << "\n";
    std::cout << sv << "\n";

    return true;
}


void create_child_kv_node(KVNode& parent, std::vector<KeyValue>& key_value_pairs) {
    auto index = parent.index;
    index.push_back(parent.children.size());    // size pre increment corresponds to base 0 vector accessing index

    parent.children.emplace_back(KVNode{ .key_values = std::move(key_value_pairs),
                                         .children = {},
                                         .index = std::move(index),
                                         .expanded = false,
                                         .pending = false });
}

} // namespace dbg::mi
