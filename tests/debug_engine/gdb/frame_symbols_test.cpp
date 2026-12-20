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
    R"MI(^done,func="main()",linkage="main()",level="0",stack="0x7fffffffd950",code="0x0000555555555149",inline_frame="0",pc="0x55555555515f",blocks=[{depth="0",start="0x55555555515f",end="0x555555555166"},{depth="1",start="0x555555555158",end="0x555555555166"},{depth="2",start="0x555555555149",end="0x555555555177"}])MI";

constexpr std::string_view PONG_FIRST_CALL =
    R"MI(^done,func="pong(int)",linkage="_Z4pongi",level="0",stack="0x7fffffffd930",code="0x0000555555555177",inline_frame="0",pc="0x555555555182",blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3"}])MI";

constexpr std::string_view PONG_RECURSED_CALL =
    R"MI(^done,func="pong(int)",linkage="_Z4pongi",level="0",stack="0x7fffffffd8b0",code="0x0000555555555177",inline_frame="0",pc="0x555555555182",blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3"}])MI";

constexpr std::string_view INLINED_TWICE =
    R"MI(^done,func="twice(int)",linkage="_Z5twicei",level="0",stack="0x7fffffffd960",code="0x0000555555555124",inline_frame="1",pc="0x55555555512c",blocks=[{depth="0",start="0x555555555124",end="0x55555555512f"}])MI";

constexpr std::string_view INLINE_CALLER_MAIN =
    R"MI(^done,func="main()",linkage="main()",level="1",stack="0x7fffffffd960",code="0x0000555555555119",inline_frame="0",pc="0x55555555512c",blocks=[{depth="0",start="0x555555555119",end="0x55555555513a"}])MI";


Result<Frame> parse_frame(std::string_view line, uint32_t thread_id = 1) {
    mi::Response response{ mi::Record::from(std::string{ line }).value() };
    return Frame::from(response.get(), thread_id);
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
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"(,blocks=[{depth="0",start="0x555555555177",end="0x5555555551e3"}])", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWhenBlocksNotAList) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"([{depth="0",start="0x555555555177",end="0x5555555551e3"}])", R"("none")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(Frame, FailsWithEmptyBlocks) {
    auto frame = parse_frame(edited(PONG_FIRST_CALL, R"([{depth="0",start="0x555555555177",end="0x5555555551e3"}])", "[]"));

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
