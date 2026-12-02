#pragma once


#include "utils/string_helpers.h"
#include "utils/trace.h"
#include <string_view>
#include <string>
#include "record.h"


namespace dbg::mi {

class ParseTree {
public:
    ParseTree(const dbg::mi::Record& record) : recordsv_(record.start()) {}

private:
    std::string_view recordsv_;
    size_t cursor_ = 0;
    
};

} // namespace dbg::mi

