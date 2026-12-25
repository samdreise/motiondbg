#pragma once

#include <string>
#include <string_view>
#include <cassert>

#include "mdbg/mi/parser.h"
#include "mdbg/mi/records.h"

namespace mdbg {

inline mi::Response make_response(std::string line) {
    return mi::Response{ mi::Record::from(std::move(line)).value() };
}


inline std::string edited(std::string_view line, std::string_view target, std::string_view replacement) {
    std::string out{ line };
    size_t pos = out.find(target);
    assert(pos != std::string::npos);
    if (pos != std::string::npos) out.replace(pos, target.size(), replacement);
    return out;
}



}
