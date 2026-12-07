#pragma once

#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/state/gdb_interface.h"

namespace dbg {

class Handler {
public:
    virtual ~Handler() = default;

    void request(const char* args, ResponseCallback callback = nullptr) {
        gdb_.request_command(args, [this, args, callback = std::move(callback)](const mi::Response& response) {
            if (response.ok()) { 
                if (callback) callback(response); 
            }
        });
    }


protected:
    explicit Handler(GdbInterface& gdb) : gdb_(gdb) { gdb_.add_handler(*this); }

    virtual void on_response_error(std::string_view cmd, const mi::Response& response);
    virtual std::string_view name() const = 0;

    GdbInterface& gdb_;
};

} // namespace dbg::
