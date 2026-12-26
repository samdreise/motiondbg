#pragma once

#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "mdbg/format/error/error.h"
#include "mdbg/state/variable.h"

namespace mdbg {


struct Block {

    struct Key {
        std::string start;
        std::string end;
        size_t depth;
        auto operator<=>(const Block::Key&) const = default;
    };


    Block::Key key;
    ScopedVSymbols vsymbols; // from -mdbg-list-frame-blocks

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
    static Result<Frame> from(const mi::Value& v, uint32_t thread_id, NodeRegistry& nodes);

    Block* find_block(const Block::Key& key);   // nullptr if missing
    [[nodiscard]] std::vector<Block> update_blocks(Frame listed); // can't discard because we need to delete all removed blocks variables

    auto& blocks()                  { return blocks_; }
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

    // --- Managing Callstack's frames --- //

    Result<StackFrames> update_frames(const mi::Value& v, uint32_t thread_id);
    KeyedStackFrame* find_frame(const Frame::Key& key);

    const StackFrames& frames() const { return frames_; }
    size_t persistent() const { return persistent_; } // count of frames (from main() / 'root' up) that were not deleted
    
    std::vector<Block> update_blocks(Frame listed); 

    // --- Creating Variables --- //

    NodeRegistry& nodes() { return nodes_; }

private:

    NodeRegistry nodes_; // declared before frames_ for block referencing purposes

    StackFrames frames_;
    size_t persistent_ = 0;
};

// bad things happen if the CallStack moves...
static_assert(!std::is_move_constructible_v<CallStack> && !std::is_move_assignable_v<CallStack>);


}
