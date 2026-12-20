#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include "variable_nodes.h"
#include "stop_event.h"
#include "error.h"

namespace mdbg {

struct Block {

    struct Key {
        std::string start;
        std::string end;
        size_t depth;
        auto operator<=>(const Block::Key&) const = default;
    };

    Block::Key key;
    VTree vtree;

};

class Frame {
public:

    Frame() = default;
    static Result<Frame> from(const mi::Value& v);
    
    struct Key {
        // from -mdbg-list-frame-blocks
        std::string call_frame_address;     // from mi responses 'stack' field
        std::string start_address;          // from mi responses 'code' field

        // from StopEvent
        uint32_t thread_id;
        uint32_t artificial = 0;

        auto operator<=>(const Frame::Key&) const = default;
    };

    struct Info {
        std::string func;
        std::string linkage;
        std::string fullname;
        uint32_t level;         // position on stack at this stop
    };

    VTree vtree;

    


    const auto& key()   const   { return key_; }
    const auto& info()  const   { return info_; }

private:

    Frame::Key key_;
    Frame::Info info_;
    std::vector<Block> blocks_;

};

}
