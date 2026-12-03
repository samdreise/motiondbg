#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "record.h"

namespace dbg::mi {

enum class Key : int_fast8_t {
    Name,
    Exp,
    NumChild,
    Value,
    Type,
    ThreadId,
    HasMore,
    DisplayHint,
    Dynamic,
};

struct KeyString {
    Key key;
    std::string_view str;
};

struct KeyValueString {
    Key key;
    std::string value;
};

std::optional<Key> string_to_key(std::string_view str);
std::string key_enum_to_string(Key key);


/*
std::optional<Key> take_key(std::string_view& sv);
std::optional<KVString> take_key_value(std::string_view& sv);
std::vector<KVString> parse_key_value_pairs(std::string_view& sv);
*/

} // namespace dbg::mi
