#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "mdbg/format/error/error.h"
#include "mdbg/mi/parser.h"
#include "mdbg/state/frame.h"


namespace mdbg {

/**
 * @brief - the frames of the stopped thread, main() / 'root' first.
 *
 * Both updates work the same way: walk from the outside in, keep everything that still matches and
 * rebuild from the first mismatch. Whatever was cut off is handed back so its variables can be cleaned up.
 */
class CallStack {
public:
    struct BlockChanges {
        std::vector<Block> closed;
        std::vector<Block::Id> opened;
    };

    // from -mdbg-list-frame-keys, returns the frames which are gone
    Result<std::vector<Frame>> update_frames(const mi::Value& v, uint32_t thread_id);

    // from -mdbg-list-frame-blocks, no changes if the frame has gone since the request was sent
    BlockChanges update_blocks(Frame listed);

    std::vector<Frame> clear(); // program exited, returns every frame

    // frames whose pc has moved (or who are new) since their blocks were last listed
    bool needs_blocks(const Frame& frame) const { return frame.blocks.empty() || frame.pc.empty() || frame.pc != frame_pc_when_listed(frame); }

    size_t level(size_t index) const { return frames_.size() - 1 - index; } // gdb counts the other way, 0 = innermost

    Frame* find_frame(const Frame::Key& key);
    Block* find_block(Block::Id id);

    const std::vector<Frame>& frames() const { return frames_; }
    size_t persistent() const { return persistent_; } // count of frames (from main() / 'root' up) that were not deleted

private:
    std::vector<Frame> frames_;
    size_t persistent_ = 0;
    Block::Id next_block_id_ = 1;
};

} // namespace mdbg
