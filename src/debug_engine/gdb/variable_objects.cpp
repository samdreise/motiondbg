#include "debug_engine/gdb/variable_objects.h"
#include <array>
#include <cstddef>
#include <cassert>
#include <iostream>
#include "utils/trace.h"


namespace dbg {

namespace {

struct KeynumString {
    Keynum keynum;
    std::string_view sv;
};

// entries ordered such that kKeynumStrings[i].key == Keynum(i)
constexpr std::array kKeynumStrings = {
    KeynumString{ .keynum = Keynum::Name,            .sv = "name"             },
    KeynumString{ .keynum = Keynum::Exp,             .sv = "exp"              },
    KeynumString{ .keynum = Keynum::NumChild,        .sv = "numchild"         },
    KeynumString{ .keynum = Keynum::Value,           .sv = "value"            },
    KeynumString{ .keynum = Keynum::Type,            .sv = "type"             },
    KeynumString{ .keynum = Keynum::ThreadId,        .sv = "thread-id"        },
    KeynumString{ .keynum = Keynum::HasMore,         .sv = "has_more"         },
    KeynumString{ .keynum = Keynum::DisplayHint,     .sv = "displayhint"      },
    KeynumString{ .keynum = Keynum::Dynamic,         .sv = "dynamic"          },
    KeynumString{ .keynum = Keynum::Frozen,          .sv = "frozen"           },

    KeynumString{ .keynum = Keynum::Children,        .sv = "children"         },
    KeynumString{ .keynum = Keynum::Child,           .sv = "child"            },

    KeynumString{ .keynum = Keynum::ChangeList,      .sv = "changelist"       },
    KeynumString{ .keynum = Keynum::InScope,         .sv = "in_scope"         },
    KeynumString{ .keynum = Keynum::TypeChanged,     .sv = "type_changed"     },
    KeynumString{ .keynum = Keynum::NewType,         .sv = "new_type"         },
    KeynumString{ .keynum = Keynum::NewNumChildren,  .sv = "new_num_children" },
    KeynumString{ .keynum = Keynum::NewChildren,     .sv = "new_children"     },

    KeynumString{ .keynum = Keynum::Lang,            .sv = "lang"             },
    KeynumString{ .keynum = Keynum::PathExpr,        .sv = "path_expr"        },
    KeynumString{ .keynum = Keynum::Attr,            .sv = "attr"             },
    KeynumString{ .keynum = Keynum::Format,          .sv = "format"           },
};

// ensures ordered entries
static_assert([] {
    for (size_t i = 0; i < kKeynumStrings.size(); ++i) {
        if (static_cast<size_t>(kKeynumStrings[i].keynum) != i) return false;
    }
    return static_cast<size_t>(Keynum::Format) + 1 == kKeynumStrings.size();
}(), "kKeynumStrings must match to every Keynum in order");

} // namespace

std::optional<Keynum> string_view_to_keynum(std::string_view sv) {
    for (const KeynumString& ks : kKeynumStrings) {
        if (ks.sv == sv) return ks.keynum;
    }
    return std::nullopt;
}

std::string_view keynum_to_string(Keynum keynum) {
    return kKeynumStrings[static_cast<size_t>(keynum)].sv;
}

VNode::VNode(const mi::Value& value) {
    if (!value.is_tuple()) {
        utl::trace("\n[ERROR] VNode::VNode(const mi::Value& value) >> construction failed - non tuple value passed through\n");
        return;
    }

    data.reserve(value.as_tuple()->size());
    for (const auto& kv : *value.as_tuple()) {
        auto keynum = string_view_to_keynum(kv.key);
        if (!keynum) return;

        data.emplace_back(KeynumValue{ .keynum = *keynum, .value = std::string{*kv.value.as_string()} });

    }
    assert(find(Keynum::Name));
}

std::string_view VNode::name() const {
    return *find(Keynum::Name);
}

bool VNode::has_children() const {
    auto numchild = find(Keynum::NumChild);
    return numchild && *numchild != "0";
}

std::optional<std::string_view> VNode::find(Keynum keynum) const {

    for ( const auto& kv : data ) {
        if (kv.keynum == keynum) return kv.value;
    }

    return std::nullopt;
}

void VNode::set(Keynum keynum, std::string& value) {
    auto it = std::ranges::find_if(data, [&](Keynum k){ return k >= keynum; }, &KeynumValue::keynum);

    if (it != data.end() && it->keynum == keynum) {
        it->value = std::move(value); 
    } else {
        data.insert(it, { .keynum = keynum, .value = std::move(value)});
    }
}

void VNode::print(size_t indent) const {
    std::string pad(indent, ' ');
    for ( const auto& kv : data) {
        std::cout << pad << keynum_to_string(kv.keynum) << '=' << kv.value << "\n";
    }
    if (find(Keynum::NumChild) != "0") {
        std::cout << pad << "CHILDREN=[\n";
        for ( const auto& child : children) {
            std::cout << pad << "  CHILD={\n"; // added 2 spaces
            child.print(indent + 4);
            std::cout << pad << "  {,\n";
        }
        std::cout << pad << "]\n";
    }
}


} // namespace dbg
