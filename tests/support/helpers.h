#pragma once

#include <string>
#include <string_view>
#include <cassert>

#include "mdbg/mi/parser.h"
#include "mdbg/mi/records.h"
#include "mdbg/state/variable.h"

namespace mdbg {

inline mi::Response make_response(std::string line) {
    return mi::Response{ mi::Record::from(std::move(line)).value() };
}

inline VNode make_vnode(std::string gdb_name) {
    VNode vnode;
    vnode.gdb_name = std::move(gdb_name);
    return vnode;
}

inline VSymbol make_vsymbol(std::string display_name) {
    VSymbol vsymbol{};
    vsymbol.display_name = std::move(display_name);
    return vsymbol;
}


inline std::string edited(std::string_view line, std::string_view target, std::string_view replacement) {
    std::string out{ line };
    size_t pos = out.find(target);
    assert(pos != std::string::npos);
    if (pos != std::string::npos) out.replace(pos, target.size(), replacement);
    return out;
}



}
