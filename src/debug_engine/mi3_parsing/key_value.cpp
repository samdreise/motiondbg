#include "debug_engine/mi3_parsing/key_value.h"

#include <array>
#include <iostream>

#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"

namespace dbg::mi {

//entries are in the same order as the Key enum to ensure kKeysAsStrings[i].key == Key(i).
static constexpr std::array<KeyString, 9> kKeysAsStrings = {{
    { .key = Key::Name,         .str = "name"      },
    { .key = Key::Exp,          .str = "exp"       },
    { .key = Key::NumChild,     .str = "numchild"  },
    { .key = Key::Value,        .str = "value"     },
    { .key = Key::Type,         .str = "type"      },
    { .key = Key::ThreadId,     .str = "thread-id" },
    { .key = Key::HasMore,      .str = "has_more"  },
    { .key = Key::DisplayHint,  .str = "displayhint"  },
    { .key = Key::Dynamic,      .str = "dynamic"  },
}};

static_assert([] {
    for (size_t i = 0; i < kKeysAsStrings.size(); ++i) {
        if (static_cast<size_t>(kKeysAsStrings[i].key) != i) return false;
    }
    return true;
}(), "kKeysAsStrings must list every Key in enum order");


// Exact match of a field name ("numchild") to its Key.
std::optional<Key> string_to_key(std::string_view str) {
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


/*
std::optional<Key> take_key(std::string_view& sv) {
    auto key = utl::take_until_char(sv, '=');
    if (!key) return std::nullopt;

    return string_to_key(*key);
}

std::optional<KVString> take_key_value(std::string_view& sv) {
    KVString kv;
    auto key = take_key(sv);
    if (!key) return std::nullopt;

    if (!utl::consume_char(sv, '=')) return std::nullopt;

    auto value = utl::take_quoted_field(sv);
    if (!value) return std::nullopt;

    return KVString{ .key = *key, .value = std::move(*value) };
}

std::vector<KVString> parse_key_value_pairs(std::string_view& sv) {
    std::vector<KVString> key_value_pairs;

    while (!sv.empty()) {
        auto kv = take_key_value(sv);
        if (!kv) break;

        key_value_pairs.push_back(*kv);

        if (!utl::consume_char(sv, ',')) break;
    }

    return key_value_pairs;
}
*/


} // namespace dbg::mi
