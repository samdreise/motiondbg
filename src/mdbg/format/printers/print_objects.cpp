#include "mdbg/format/printers/print_objects.h"


namespace utl {

void print_object(std::ostream& os, size_t indent, const Block::Key& bk, bool multiline) {
    IndentOStream out{indent, os};

    if (!multiline) {
        out.println("Block::Key={{ {:c=y}, {:c=y}, {:c=y} }}", KeyValue{"start", bk.start}, KeyValue{"end", bk.end}, KeyValue{"depth", bk.depth});
        return;
    }

    IndentOStream inner{indent + 1, os};

    out.println("Block::Key={{");
    inner.println("{:c=y}", KeyValue{"start", bk.start});
    inner.println("{:c=y}", KeyValue{"end", bk.end});
    inner.println("{:c=y}", KeyValue{"depth", bk.depth});
    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const VSymbol& symbol) {
    IndentOStream out{indent, os};
    IndentOStream inner{indent + 1, os};

    out.println("VSymbol={{");
    inner.println("{:c=y}", KeyValue{"display_name", symbol.display_name});
    if (symbol.gdb_name) inner.println("{:c=y}", KeyValue{"gdb_name", *symbol.gdb_name});
    if (symbol.pin) inner.println("{:c=y}", KeyValue{"pin", *symbol.pin});
    inner.println("{:c=y}", KeyValue{"line", symbol.line});
    inner.println("{:c=y}", KeyValue{"arg", symbol.arg});
    inner.println("{:c=y}", KeyValue{"optimized_out", symbol.optimized_out});
    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const Block& block) {
    IndentOStream out{indent, os};
    IndentOStream inner{indent + 1, os};

    out.println("Block={{");
    print_object(os, indent + 1, block.key, false);

    inner.println("vsymbols=[");
    for (const auto& [display_name, symbol] : block.vsymbols.symbols()) {
        print_object(os, indent + 2, symbol);
    }
    inner.println("]");

    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const Frame::Key& fk, bool multiline) {
    IndentOStream out{indent, os};

    if (!multiline) {
        out.println("Frame::Key={{ {:c=y}, {:c=y}, {:c=y}, {:c=y}, {:c=y} }}",
                    KeyValue{"call_frame_address", fk.call_frame_address},
                    KeyValue{"start_address", fk.start_address},
                    KeyValue{"thread_id", fk.thread_id},
                    KeyValue{"inline_frame", fk.inline_frame},
                    KeyValue{"func", fk.func});
        return;
    }

    IndentOStream inner{indent + 1, os};

    out.println("Frame::Key={{");
    inner.println("{:c=y}", KeyValue{"call_frame_address", fk.call_frame_address});
    inner.println("{:c=y}", KeyValue{"start_address", fk.start_address});
    inner.println("{:c=y}", KeyValue{"thread_id", fk.thread_id});
    inner.println("{:c=y}", KeyValue{"inline_frame", fk.inline_frame});
    inner.println("{:c=y}", KeyValue{"func", fk.func});
    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const Frame::Info& info) {
    IndentOStream out{indent, os};
    IndentOStream inner{indent + 1, os};

    out.println("Frame::Info={{");
    inner.println("{:c=y}", KeyValue{"func", info.func});
    inner.println("{:c=y}", KeyValue{"linkage", info.linkage});
    inner.println("{:c=y}", KeyValue{"level", info.level});
    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const Frame& frame) {
    IndentOStream out{indent, os};
    IndentOStream inner{indent + 1, os};

    out.println("Frame={{");
    print_object(os, indent + 1, frame.key(), false);
    print_object(os, indent + 1, frame.info());

    inner.println("blocks=[");
    for (const auto& block : frame.blocks()) {
        print_object(os, indent + 2, block);
    }
    inner.println("]");

    out.println("}}");
}

void print_object(std::ostream& os, size_t indent, const CallStack& stack) {
    IndentOStream out{indent, os};
    IndentOStream inner{indent + 1, os};

    out.println("CallStack={{");
    inner.println("{:c=y}", KeyValue{"persistent", stack.persistent()});

    inner.println("frames=[");
    for (const auto& entry : stack.frames()) {
        if (entry.second) print_object(os, indent + 2, *entry.second);
        else print_object(os, indent + 2, entry.first, false);
    }
    inner.println("]");

    out.println("}}");
}


}
