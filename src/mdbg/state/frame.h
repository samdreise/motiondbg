#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "mdbg/format/error/error.h"
#include "mdbg/mi/parser.h"


namespace mdbg {

/**
 * @brief - one lexical scope of a frame, and the names of the variables which live in it.
 *
 * A Block never owns its variables, 'roots' are names to be looked up in the NodeMap. When the block
 * closes each name is deleted from both the NodeMap and gdb (VarTracker::close_block)
 */
struct Block {

    using Id = size_t; // unique for the whole session, given out by the CallStack. 0 = not on the stack

    struct Key {
        std::string start;
        std::string end;
        size_t depth;   // 0 = the function's own scope, counting up as blocks nest

        auto operator<=>(const Block::Key&) const = default;
    };

    struct Symbol {
        std::string name;
        std::optional<std::string> pin; // gdb convenience variable holding the symbol's address, missing if it has none (register / optimized out)

        size_t line; // TODO : display an <undeclared> tag if we are not past this function line yet
        bool arg = false;
        bool optimized_out = false; // TODO add handling for optimized out variables

        static Result<Symbol> from(const mi::Value& v);
    };

    Block::Key key;
    std::vector<Block::Symbol> symbols; // from -mdbg-list-frame-blocks

    Block::Id id = 0;
    std::vector<std::string> roots;     // varobj names of this block's variables
};


struct Frame {

    struct Key {
        std::string call_frame_address;     // from mi responses 'stack' field
        std::string start_address;          // from mi responses 'code' field

        uint32_t thread_id;                 // from the stop
        bool inline_frame = false;

        //TODO - move func() out of Frame::Key ?
        std::string func;

        static Result<Key> from(const mi::Value& v, uint32_t thread_id);

        auto operator<=>(const Frame::Key&) const = default;
    };

    Frame::Key key;
    std::string pc;             // where execution is within the frame, decides which blocks are open
    std::vector<Block> blocks;  // outermost (function scope) first, empty until -mdbg-list-frame-blocks replies

    // from the response of -mdbg-list-frame-blocks
    static Result<Frame> from(const mi::Value& v, uint32_t thread_id);
};

} // namespace mdbg
