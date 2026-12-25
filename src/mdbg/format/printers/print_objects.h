#pragma once


#include <ostream>
#include "frame_symbols.h"
#include "mdbg/format/formatting.h"


namespace utl {

using namespace mdbg;

void print_object(std::ostream& os, size_t indent, const Block::Key& bk, bool multiline = true);
void print_object(std::ostream& os, size_t indent, const Block::Symbol& symbol);
void print_object(std::ostream& os, size_t indent, const Block& block);

void print_object(std::ostream& os, size_t indent, const Frame::Key& fk, bool multiline = true);
void print_object(std::ostream& os, size_t indent, const Frame::Info& info);
void print_object(std::ostream& os, size_t indent, const Frame& frame);


void print_object(std::ostream& os, size_t indent, const CallStack& stack);


}
