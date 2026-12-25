#include "mdbg/state/variable.h"
#include "mdbg/utils/string_helpers.h"

namespace mdbg {

Result<Scope> scope_from_string(std::string_view sv) {
    if (sv == "true")    return Scope::InScope;
    if (sv == "false")   return Scope::OutOfScope;
    if (sv == "invalid") return Scope::Invalid;

    return fail(ErrorKind::UnexpectedValueField, "Unknown in_scope value: '{}'", sv);
}

Result<VNode> VNode::from(const mi::Value& v) {
    if (!v.is_tuple()) {
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value of mi::Value::Tuple type");
    }

    VNode vnode;

    auto name = v.find_string("name");
    if (!name || name->empty())
        return fail(ErrorKind::UnexpectedValueField, "VNode must be created from a mi::Value containing a non empty field 'name'");

    vnode.name = *name;

    if (auto escaped_value = v.find_string("value")) {
        auto unescaped = utl::create_unescaped_string(*escaped_value);
        if (!unescaped) return add_fail_context(unescaped, "Could not unescape value of VNode '{}'", vnode.name);
        vnode.value = std::move(*unescaped);
    }

    auto numchild_text = v.find_string("numchild"); // always sent by -var-create and -var-list-children
    if (!numchild_text)
        return fail(ErrorKind::UnexpectedValueField, "VNode '{}' has no 'numchild' field", vnode.name);

    auto numchild = utl::string_view_to_size_t(*numchild_text);
    if (!numchild) return add_fail_context(numchild, "Could not read numchild of VNode '{}'", vnode.name);
    vnode.numchild = *numchild;

    vnode.exp  = v.find_string("exp");
    vnode.type = v.find_string("type");

    if (auto dynamic = v.find_string("dynamic")) {
        vnode.dynamic = (*dynamic == "1");
    }

    if (auto frozen = v.find_string("frozen")) {
        vnode.frozen = (*frozen == "1");
    }

    if (auto has_more = v.find_string("has_more")) {
        vnode.has_more = (*has_more == "1");
    }

    return vnode;
}

} // namespace mdbg
