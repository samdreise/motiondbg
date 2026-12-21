#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "error.h"
#include "variable_nodes.h"

namespace mdbg {


struct Block {

    struct Key {
        std::string start;
        std::string end;
        size_t depth;
        auto operator<=>(const Block::Key&) const = default;
    };

    struct Symbol {
        std::string name;
        std::optional<std::string> pin;

        size_t line; // TODO : display an <undeclared> tag if we are not past this function line yet
        bool arg = false;
        bool optimized_out = false; // TODO add handling for optimized out variables

        mutable bool created = false;

        static Result<Symbol> from(const mi::Value& v);
    };

    Block::Key key;
    std::vector<Block::Symbol> symbols; // from -mdbg-list-frame-blocks
    mutable VTree vtree;    // filled with var-create from the symbols ^^^^

};


class Frame {
public:

    struct Key {
        // from -mdbg-list-frame-blocks
        std::string call_frame_address;     // from mi responses 'stack' field
        std::string start_address;          // from mi responses 'code' field

        // from StopEvent
        uint32_t thread_id;
        bool inline_frame = false;

        //TODO - move func() out of Frame::Key ?
        std::string func;

        static Result<Key> from(const mi::Value& v, uint32_t thread_id);

        auto operator<=>(const Frame::Key&) const = default;
    };

    struct Info {
        std::string func;
        std::string linkage;
        uint32_t level = 0;     // position on stack at this stop
    };

    Frame() = default;
    static Result<Frame> from(const mi::Value& v, uint32_t thread_id);


    VTree vtree;
    
    const auto& blocks()    const   { return blocks_; }
    const auto& key()       const   { return key_; }
    const auto& info()      const   { return info_; }

private:

    Frame::Key key_;
    Frame::Info info_;
    std::vector<Block> blocks_;

};


using KeyedStackFrame   = std::pair<Frame::Key, std::optional<Frame>>;
using StackFrames       = std::vector<KeyedStackFrame>;


class CallStack {
public:
    Result<StackFrames> update(const mi::Value& v, uint32_t thread_id);
    KeyedStackFrame* find_frame(const Frame::Key& key);

    const StackFrames& frames() const { return frames_; }
    size_t persistent() const { return persistent_; } // count of frames (from main() / 'root' up) that were not deleted

private:
    StackFrames frames_;
    size_t persistent_ = 0;
};


}
