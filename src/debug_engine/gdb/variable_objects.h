#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <deque>


#include "mi_record_parser.h"


namespace dbg {

/*
 * @brief - every field name gdb can put in the output of the -var-* commands
 *
 *   -var-create                 name, numchild, value, type, thread-id, has_more, dynamic, displayhint
 *   -var-list-children          numchild, has_more, children=[child={name, exp, numchild, value, type, thread-id, frozen, ...}]
 *   -var-update                 changelist=[{name, value, in_scope, type_changed, new_type, new_num_children, new_children, ...}]
 *   -var-info-expression        lang, exp
 *   -var-info-path-expression   path_expr
 *   -var-show-attributes        attr
 *   -var-show-format / -var-set-format   format
*/
enum class Keynum : int_fast8_t {
    // -var-create / child fields
    Name,               // name
    Exp,                // exp
    NumChild,           // numchild
    Value,              // value
    Type,               // type
    ThreadId,           // thread-id
    HasMore,            // has_more
    DisplayHint,        // displayhint
    Dynamic,            // dynamic
    Frozen,             // frozen

    // -var-list-children
    Children,           // children
    Child,              // child

    // -var-update
    ChangeList,         // changelist
    InScope,            // in_scope
    TypeChanged,        // type_changed
    NewType,            // new_type
    NewNumChildren,     // new_num_children
    NewChildren,        // new_children

    // -var-info-* / -var-show-* / -var-set-format
    Lang,               // lang
    PathExpr,           // path_expr
    Attr,               // attr
    Format,             // format
};

std::optional<Keynum> string_view_to_keynum(std::string_view sv);
std::string_view keynum_to_string(Keynum keynum);


struct KeynumValue {
    Keynum keynum;
    std::string value;
};

struct VNode {
    VNode(const mi::Value& value);

    std::vector<KeynumValue> data;
    std::deque<VNode> children;
    
    std::string_view name() const;
    bool has_children() const;
    std::optional<std::string_view> find(Keynum keynum) const;
    void set(Keynum keynum, std::string& value);
    void print(size_t indent = 0) const;

};


}
