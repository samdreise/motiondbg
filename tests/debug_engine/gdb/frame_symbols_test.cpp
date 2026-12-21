#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/frame_symbols.h"
#include "shared/error.h"
#include "test_helpers.h"


using namespace mdbg;

namespace {

constexpr std::string_view MAIN_NESTED_BLOCKS =
    R"MI(^done,func="main()",linkage="main()",level="0",stack="0x7fffffffd950",code="0x0000555555555149",inline_frame="0",pc="0x55555555515f",blocks=[{depth="0",start="0x55555555515f",end="0x555555555166",symbols=[{name="num",line="15",arg="0",optimized_out="0",pin="$mdbg_pin_0"}]},{depth="1",start="0x555555555158",end="0x555555555166",symbols=[{name="num",line="13",arg="0",optimized_out="0",pin="$mdbg_pin_1"}]},{depth="2",start="0x555555555149",end="0x555555555177",symbols=[{name="num",line="11",arg="0",optimized_out="0",pin="$mdbg_pin_2"}]}])MI";

constexpr std::string_view PONG_FIRST_CALL =
    R"MI(^done,func="pong(int)",linkage="_Z4pongi",level="0",stack="0x7fffffffd930",code="0x0000555555555177",inline_frame="0",pc="0x555555555182",blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3",symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_3"}]}])MI";

constexpr std::string_view PONG_RECURSED_CALL =
    R"MI(^done,func="pong(int)",linkage="_Z4pongi",level="0",stack="0x7fffffffd8b0",code="0x0000555555555177",inline_frame="0",pc="0x555555555182",blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3",symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_4"}]}])MI";

constexpr std::string_view INLINED_TWICE =
    R"MI(^done,func="twice(int)",linkage="_Z5twicei",level="0",stack="0x7fffffffd960",code="0x0000555555555124",inline_frame="1",pc="0x55555555512c",blocks=[{depth="0",start="0x555555555124",end="0x55555555512f",symbols=[{name="x",line="1",arg="1",optimized_out="0",pin="$mdbg_pin_0"},{name="doubled",line="2",arg="0",optimized_out="0",pin="$mdbg_pin_1"}]}])MI";

constexpr std::string_view INLINE_CALLER_MAIN =
    R"MI(^done,func="main()",linkage="main()",level="1",stack="0x7fffffffd960",code="0x0000555555555119",inline_frame="0",pc="0x55555555512c",blocks=[{depth="0",start="0x555555555119",end="0x55555555513a",symbols=[{name="r",line="7",arg="0",optimized_out="0",pin="$mdbg_pin_2"}]}])MI";

constexpr std::string_view DEPTH3_ARG_AND_OPTIMIZED_OUT_LOCAL =
    R"MI(^done,func="depth3(bool)",linkage="_Z6depth3b",level="0",stack="0x7fffffffd8f0",code="0x0000555555555119",inline_frame="0",pc="0x555555555125",blocks=[{depth="0",start="0x555555555119",end="0x555555555138",symbols=[{name="flag",line="2",arg="1",optimized_out="0",pin="$mdbg_pin_0"},{name="fun",line="3",arg="0",optimized_out="1"}]}])MI";

constexpr std::string_view MAIN_NO_SYMBOLS =
    R"MI(^done,func="main()",linkage="main()",level="3",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0",pc="0x555555555188",blocks=[{depth="0",start="0x55555555517a",end="0x55555555518f",symbols=[]}])MI";

constexpr std::string_view OPTIMIZED_REGISTER_AND_OPTIMIZED_OUT =
    R"MI(^done,func="scaled(int)",linkage="_Z6scaledi",level="1",stack="0x7fffffffd950",code="0x0000555555555140",inline_frame="0",pc="0x55555555514a",blocks=[{depth="0",start="0x555555555140",end="0x55555555514d",symbols=[{name="x",line="3",arg="1",optimized_out="1"},{name="y",line="4",arg="0",optimized_out="0"},{name="z",line="5",arg="0",optimized_out="1"}]}])MI";


Result<Frame> parse_frame(std::string_view line, uint32_t thread_id = 1) {
    mi::Response response{ mi::Record::from(std::string{ line }).value() };
    return Frame::from(response.get(), thread_id);
}


constexpr std::string_view STOP_IN_DEPTH1 =
    R"MI(^done,depth="2",frames=[{level="0",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="1",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI";

constexpr std::string_view STOP_IN_DEPTH2 =
    R"MI(^done,depth="3",frames=[{level="0",func="depth2(bool)",stack="0x7fffffffd910",code="0x0000555555555138",inline_frame="0"},{level="1",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="2",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI";

constexpr std::string_view STOP_IN_DEPTH3 =
    R"MI(^done,depth="4",frames=[{level="0",func="depth3(bool)",stack="0x7fffffffd8f0",code="0x0000555555555119",inline_frame="0"},{level="1",func="depth2(bool)",stack="0x7fffffffd910",code="0x0000555555555138",inline_frame="0"},{level="2",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="3",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI";

constexpr std::string_view STOP_IN_DEPTH3_RECURSED =
    R"MI(^done,depth="5",frames=[{level="0",func="depth3(bool)",stack="0x7fffffffd8d0",code="0x0000555555555119",inline_frame="0"},{level="1",func="depth3(bool)",stack="0x7fffffffd8f0",code="0x0000555555555119",inline_frame="0"},{level="2",func="depth2(bool)",stack="0x7fffffffd910",code="0x0000555555555138",inline_frame="0"},{level="3",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="4",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI";

constexpr std::string_view STOP_IN_DEPTH3_FROM_DEPTH1 =
    R"MI(^done,depth="3",frames=[{level="0",func="depth3(bool)",stack="0x7fffffffd910",code="0x0000555555555119",inline_frame="0"},{level="1",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="2",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI";


Result<std::vector<KeyedStackFrame>> update_stack(CallStack& stack, std::string_view line, uint32_t thread_id = 1) {
    mi::Response response{ mi::Record::from(std::string{ line }).value() };
    return stack.update(response.get(), thread_id);
}

} // namespace


TEST(Frame, FailsWhenNotATuple) {
    mi::Response response{ mi::Record::from(std::string{ PONG_FIRST_CALL }).value() };

    auto from_string = Frame::from(*response.find("stack"), 1);
    ASSERT_FALSE(from_string);
    EXPECT_EQ(from_string.error().kind, ErrorKind::UnexpectedValueField);

    auto from_list = Frame::from(*response.find("blocks"), 1);
    ASSERT_FALSE(from_list);
    EXPECT_EQ(from_list.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(Frame, ReadsKey) {
    auto frame = parse_frame(PONG_FIRST_CALL);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->key().call_frame_address, "0x7fffffffd930");
    EXPECT_EQ(frame->key().start_address, "0x0000555555555177");
    EXPECT_EQ(frame->key().thread_id, 1u);
    EXPECT_FALSE(frame->key().inline_frame);
}

TEST(Frame, ReadsThreadIdFromCaller) {
    auto frame = parse_frame(PONG_FIRST_CALL, 7);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->key().thread_id, 7u);
}

TEST(Frame, ReadsInlineFrame) {
    auto frame = parse_frame(INLINED_TWICE);

    ASSERT_TRUE(frame);
    EXPECT_TRUE(frame->key().inline_frame);
}


TEST(Frame, ReadsSingleBlock) {
    auto frame = parse_frame(PONG_FIRST_CALL);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks().size(), 1u);
    EXPECT_EQ(frame->blocks()[0].key.start, "0x555555555177");
    EXPECT_EQ(frame->blocks()[0].key.end, "0x5555555551e3");
    EXPECT_EQ(frame->blocks()[0].key.depth, 0u);
}

TEST(Frame, ReadsNestedBlocks) {
    auto frame = parse_frame(MAIN_NESTED_BLOCKS);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks().size(), 3u);

    EXPECT_EQ(frame->blocks()[0].key.start, "0x55555555515f");
    EXPECT_EQ(frame->blocks()[0].key.end, "0x555555555166");
    EXPECT_EQ(frame->blocks()[0].key.depth, 0u);

    EXPECT_EQ(frame->blocks()[1].key.start, "0x555555555158");
    EXPECT_EQ(frame->blocks()[1].key.end, "0x555555555166");
    EXPECT_EQ(frame->blocks()[1].key.depth, 1u);

    EXPECT_EQ(frame->blocks()[2].key.start, "0x555555555149");
    EXPECT_EQ(frame->blocks()[2].key.end, "0x555555555177");
    EXPECT_EQ(frame->blocks()[2].key.depth, 2u);
}


TEST(Frame, ReadsPinnedArg) {
    auto frame = parse_frame(PONG_FIRST_CALL);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks()[0].symbols.size(), 1u);

    const auto& symbol = frame->blocks()[0].symbols[0];
    EXPECT_EQ(symbol.name, "pong_in");
    EXPECT_EQ(symbol.line, 25u);
    EXPECT_TRUE(symbol.arg);
    EXPECT_FALSE(symbol.optimized_out);
    EXPECT_EQ(symbol.pin, "$mdbg_pin_3");
}

TEST(Frame, ReadsShadowedSymbolsInEachBlock) {
    auto frame = parse_frame(MAIN_NESTED_BLOCKS);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks().size(), 3u);
    ASSERT_EQ(frame->blocks()[0].symbols.size(), 1u);
    ASSERT_EQ(frame->blocks()[1].symbols.size(), 1u);
    ASSERT_EQ(frame->blocks()[2].symbols.size(), 1u);

    EXPECT_EQ(frame->blocks()[0].symbols[0].name, "num");
    EXPECT_EQ(frame->blocks()[0].symbols[0].line, 15u);
    EXPECT_EQ(frame->blocks()[0].symbols[0].pin, "$mdbg_pin_0");

    EXPECT_EQ(frame->blocks()[1].symbols[0].name, "num");
    EXPECT_EQ(frame->blocks()[1].symbols[0].line, 13u);
    EXPECT_EQ(frame->blocks()[1].symbols[0].pin, "$mdbg_pin_1");

    EXPECT_EQ(frame->blocks()[2].symbols[0].name, "num");
    EXPECT_EQ(frame->blocks()[2].symbols[0].line, 11u);
    EXPECT_EQ(frame->blocks()[2].symbols[0].pin, "$mdbg_pin_2");
}

TEST(Frame, ReadsOptimizedOutLocalWithoutPin) {
    auto frame = parse_frame(DEPTH3_ARG_AND_OPTIMIZED_OUT_LOCAL);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks()[0].symbols.size(), 2u);

    const auto& flag = frame->blocks()[0].symbols[0];
    EXPECT_EQ(flag.name, "flag");
    EXPECT_TRUE(flag.arg);
    EXPECT_FALSE(flag.optimized_out);
    EXPECT_EQ(flag.pin, "$mdbg_pin_0");

    const auto& fun = frame->blocks()[0].symbols[1];
    EXPECT_EQ(fun.name, "fun");
    EXPECT_EQ(fun.line, 3u);
    EXPECT_FALSE(fun.arg);
    EXPECT_TRUE(fun.optimized_out);
    EXPECT_EQ(fun.pin, std::nullopt);
}

TEST(Frame, ReadsRegisterLocalWithoutPin) {
    auto frame = parse_frame(OPTIMIZED_REGISTER_AND_OPTIMIZED_OUT);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks()[0].symbols.size(), 3u);

    EXPECT_EQ(frame->blocks()[0].symbols[0].name, "x");
    EXPECT_TRUE(frame->blocks()[0].symbols[0].arg);
    EXPECT_TRUE(frame->blocks()[0].symbols[0].optimized_out);
    EXPECT_EQ(frame->blocks()[0].symbols[0].pin, std::nullopt);

    EXPECT_EQ(frame->blocks()[0].symbols[1].name, "y");
    EXPECT_FALSE(frame->blocks()[0].symbols[1].optimized_out);
    EXPECT_EQ(frame->blocks()[0].symbols[1].pin, std::nullopt);

    EXPECT_EQ(frame->blocks()[0].symbols[2].name, "z");
    EXPECT_TRUE(frame->blocks()[0].symbols[2].optimized_out);
    EXPECT_EQ(frame->blocks()[0].symbols[2].pin, std::nullopt);
}

TEST(Frame, ReadsBlockWithNoSymbols) {
    auto frame = parse_frame(MAIN_NO_SYMBOLS);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->blocks().size(), 1u);
    EXPECT_TRUE(frame->blocks()[0].symbols.empty());
}


TEST(Frame, RecursiveCallsHaveDifferentKeys) {
    auto first    = parse_frame(PONG_FIRST_CALL);
    auto recursed = parse_frame(PONG_RECURSED_CALL);

    ASSERT_TRUE(first);
    ASSERT_TRUE(recursed);
    EXPECT_TRUE(first->key() != recursed->key());
}

TEST(Frame, InlinedFrameAndCallerHaveDifferentKeys) {
    auto inlined = parse_frame(INLINED_TWICE);
    auto caller  = parse_frame(INLINE_CALLER_MAIN);

    ASSERT_TRUE(inlined);
    ASSERT_TRUE(caller);
    EXPECT_EQ(inlined->key().call_frame_address, caller->key().call_frame_address);
    EXPECT_TRUE(inlined->key() != caller->key());
}


TEST(Frame, FailsWithoutStack) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(stack="0x7fffffffd930",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithoutCode) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(code="0x0000555555555177",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithoutInlineFrame) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(inline_frame="0",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithoutBlocks) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(,blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3",symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_3"}]}])", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlocksNotAList) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"([{depth="0",start="0x555555555177",end="0x5555555551e3",symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_3"}]}])", R"("none")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithEmptyBlocks) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"([{depth="0",start="0x555555555177",end="0x5555555551e3",symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_3"}]}])", "[]"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlockMissingStart) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(start="0x555555555177",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlockMissingEnd) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(,end="0x5555555551e3")", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlockMissingDepth) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(depth="0",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlockDepthNotANumber) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(depth="0")", R"(depth="zero")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::ReadBadField);
}

TEST(Frame, FailsWhenBlockMissingSymbols) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(,symbols=[{name="pong_in",line="25",arg="1",optimized_out="0",pin="$mdbg_pin_3"}])", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenSymbolMissingName) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(name="pong_in",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenSymbolMissingLine) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(line="25",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenSymbolLineNotANumber) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(line="25")", R"(line="twenty")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::ReadBadField);
}

TEST(Frame, FailsWhenSymbolMissingArg) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(arg="1",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenSymbolMissingOptimizedOut) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(optimized_out="0",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithEmptyPin) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(pin="$mdbg_pin_3")", R"(pin="")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(CallStack, FirstUpdateAddsEveryFrameAsNew) {
    CallStack stack;
    auto removed = update_stack(stack, STOP_IN_DEPTH1);

    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed->empty());
    EXPECT_EQ(stack.persistent(), 0u);

    ASSERT_EQ(stack.frames().size(), 2u);
    EXPECT_EQ(stack.frames()[0].first.func, "main()");
    EXPECT_EQ(stack.frames()[1].first.func, "depth1(bool)");
    EXPECT_FALSE(stack.frames()[0].second);
    EXPECT_FALSE(stack.frames()[1].second);
}

TEST(CallStack, PassesThreadIdIntoKeys) {
    CallStack stack;
    auto removed = update_stack(stack, STOP_IN_DEPTH1, 4);

    ASSERT_TRUE(removed);
    ASSERT_EQ(stack.frames().size(), 2u);
    EXPECT_EQ(stack.frames()[0].first.thread_id, 4u);
    EXPECT_EQ(stack.frames()[1].first.thread_id, 4u);
}

TEST(CallStack, KeepsMatchingFramesAndAddsDeeperOnes) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH1));
    auto removed = update_stack(stack, STOP_IN_DEPTH2);

    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed->empty());
    EXPECT_EQ(stack.persistent(), 2u);

    ASSERT_EQ(stack.frames().size(), 3u);
    EXPECT_EQ(stack.frames()[2].first.func, "depth2(bool)");
}

TEST(CallStack, SameStopTwiceKeepsEveryFrame) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH2));
    auto removed = update_stack(stack, STOP_IN_DEPTH2);

    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed->empty());
    EXPECT_EQ(stack.persistent(), 3u);
    EXPECT_EQ(stack.frames().size(), 3u);
}

TEST(CallStack, RecursiveCallAddsNewFrameForSameFunction) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH3));
    auto removed = update_stack(stack, STOP_IN_DEPTH3_RECURSED);

    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed->empty());
    EXPECT_EQ(stack.persistent(), 4u);

    ASSERT_EQ(stack.frames().size(), 5u);
    EXPECT_EQ(stack.frames()[3].first.func, "depth3(bool)");
    EXPECT_EQ(stack.frames()[3].first.call_frame_address, "0x7fffffffd8f0");
    EXPECT_EQ(stack.frames()[4].first.func, "depth3(bool)");
    EXPECT_EQ(stack.frames()[4].first.call_frame_address, "0x7fffffffd8d0");
}

TEST(CallStack, CutsOffReturnedFramesAndRebuilds) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH3_RECURSED));
    auto removed = update_stack(stack, STOP_IN_DEPTH3_FROM_DEPTH1);

    ASSERT_TRUE(removed);
    EXPECT_EQ(stack.persistent(), 2u);

    ASSERT_EQ(removed->size(), 3u);
    EXPECT_EQ((*removed)[0].first.func, "depth2(bool)");
    EXPECT_EQ((*removed)[1].first.func, "depth3(bool)");
    EXPECT_EQ((*removed)[2].first.func, "depth3(bool)");

    ASSERT_EQ(stack.frames().size(), 3u);
    EXPECT_EQ(stack.frames()[0].first.func, "main()");
    EXPECT_EQ(stack.frames()[1].first.func, "depth1(bool)");
    EXPECT_EQ(stack.frames()[2].first.func, "depth3(bool)");
}

TEST(CallStack, NewFrameAtReturnedFramesAddressIsNotKept) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH2));
    auto removed = update_stack(stack, STOP_IN_DEPTH3_FROM_DEPTH1);

    ASSERT_TRUE(removed);
    EXPECT_EQ(stack.persistent(), 2u);

    ASSERT_EQ(removed->size(), 1u);
    ASSERT_EQ(stack.frames().size(), 3u);
    EXPECT_EQ((*removed)[0].first.func, "depth2(bool)");
    EXPECT_EQ(stack.frames()[2].first.func, "depth3(bool)");
    EXPECT_EQ((*removed)[0].first.call_frame_address, stack.frames()[2].first.call_frame_address);
}

TEST(CallStack, FailsWithoutFrames) {
    CallStack stack;
    auto removed = update_stack(stack, edited(STOP_IN_DEPTH1, ",frames=[", ",listed=["));

    ASSERT_FALSE(removed);
    EXPECT_EQ(removed.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(CallStack, FailsWithEmptyFrames) {
    CallStack stack;
    auto removed = update_stack(stack, edited(STOP_IN_DEPTH1,
        R"MI([{level="0",func="depth1(bool)",stack="0x7fffffffd930",code="0x0000555555555151",inline_frame="0"},{level="1",func="main()",stack="0x7fffffffd940",code="0x000055555555517a",inline_frame="0"}])MI",
        "[]"));

    ASSERT_FALSE(removed);
    EXPECT_EQ(removed.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(CallStack, FailedUpdateLeavesStackUnchanged) {
    CallStack stack;
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH1));
    ASSERT_TRUE(update_stack(stack, STOP_IN_DEPTH2));

    auto removed = update_stack(stack, edited(STOP_IN_DEPTH3, R"(stack="0x7fffffffd8f0",)", ""));

    ASSERT_FALSE(removed);
    EXPECT_EQ(removed.error().kind, ErrorKind::UnexpectedValueField);
    EXPECT_EQ(stack.persistent(), 2u);

    ASSERT_EQ(stack.frames().size(), 3u);
    EXPECT_EQ(stack.frames()[0].first.func, "main()");
    EXPECT_EQ(stack.frames()[1].first.func, "depth1(bool)");
    EXPECT_EQ(stack.frames()[2].first.func, "depth2(bool)");
}
