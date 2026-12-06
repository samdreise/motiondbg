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


} // namespace dbg::mi
