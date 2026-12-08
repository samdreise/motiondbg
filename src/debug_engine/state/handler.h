#pragma once

#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/state/gdb_interface.h"

namespace dbg {

class Handler {
public:
    virtual ~Handler() { gdb_.remove_handler(*this); }
    Handler(const Handler&) = delete;
    Handler& operator=(const Handler&) = delete;

    void request(const char* args, ResponseCallback callback = nullptr);

    const std::string name;

protected:
    explicit Handler(const char* name, GdbInterface& gdb);

    virtual void on_response_error(const char* args, const mi::Response& response);

    GdbInterface& gdb_;
};

} // namespace dbg::
