#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/stop_event.h"
#include "shared/error.h"

using namespace mdbg;

namespace {

constexpr std::string_view INT_ARGS_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="1",frame={addr="0x0000555555555123",func="add",args=[{name="first",value="3"},{name="second",value="4"}],file="int_args.cpp",fullname="/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/int_args.cpp",line="2",arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="21")";

constexpr std::string_view INT_ARGS_STACK_INFO =
    R"(^done,frame={level="0",addr="0x0000555555555123",func="add",file="int_args.cpp",fullname="/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/int_args.cpp",line="2",arch="i386:x86-64"})";

constexpr std::string_view NO_ARGS_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="1",frame={addr="0x000055555555513b",func="main",args=[],file="int_args.cpp",fullname="/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/int_args.cpp",line="7",arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="10")";

constexpr std::string_view VALUELESS_ARGS_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="1",frame={addr="0x0000555555555123",func="add",args=[{name="first"},{name="second"}],file="int_args.cpp",fullname="/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/int_args.cpp",line="2",arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="23")";

constexpr std::string_view ESCAPED_ARGS_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="1",frame={addr="0x000055555555515c",func="greet",args=[{name="msg",value="0x55555555600b \"hi \\\"there\\\"\\n\""},{name="p",value="..."},{name="count",value="3"}],file="escaped_args.cpp",fullname="/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/escaped_args.cpp",line="9",arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="21")";

constexpr std::string_view LIBRARY_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="2",locno="1",frame={addr="0x00007ffff7912a50",func="write",args=[],from="/usr/lib/libc.so.6",arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="21")";

constexpr std::string_view STRIPPED_STOP =
    R"(*stopped,reason="breakpoint-hit",disp="keep",bkptno="1",frame={addr="0x0000000000401020",func="??",args=[],arch="i386:x86-64"},thread-id="1",stopped-threads="all",core="23")";


mi::Response make_response(std::string line) {
    return mi::Response{ mi::Record::from(std::move(line)).value() };
}

Result<StopFrame> parse_frame(std::string_view line) {
    mi::Response response = make_response(std::string{ line });
    const mi::Value* frame = response.find("frame");
    if (!frame) return fail(ErrorKind::UnexpectedValueField, "test line has no 'frame' field");
    return StopFrame::from(*frame);
}

std::string edited(std::string_view line, std::string_view target, std::string_view replacement) {
    std::string out{ line };
    size_t pos = out.find(target);
    EXPECT_NE(pos, std::string::npos) << "'" << target << "' was not found in the test line";
    if (pos != std::string::npos) out.replace(pos, target.size(), replacement);
    return out;
}

} // namespace


TEST(StopFrame, FailsWhenNotATuple) {
    mi::Response response = make_response(std::string{ INT_ARGS_STOP });

    auto from_string = StopFrame::from(*response.find("stopped-threads"));
    ASSERT_FALSE(from_string);
    EXPECT_EQ(from_string.error().kind, ErrorKind::UnexpectedValueField);

    auto from_list = StopFrame::from(*response.find("frame")->find("args"));
    ASSERT_FALSE(from_list);
    EXPECT_EQ(from_list.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(StopFrame, ReadsAddr) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->addr, "0x0000555555555123");
}

TEST(StopFrame, FailsWithoutAddr) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"(addr="0x0000555555555123",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(StopFrame, ReadsFunc) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->func, "add");
}

TEST(StopFrame, ReadsUnknownFuncFromStrippedBinary) {
    auto frame = parse_frame(STRIPPED_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->func, "??");
    EXPECT_EQ(frame->addr, "0x0000000000401020");
    EXPECT_EQ(frame->file, std::nullopt);
    EXPECT_EQ(frame->fullname, std::nullopt);
    EXPECT_EQ(frame->line, std::nullopt);
    EXPECT_EQ(frame->from_library, std::nullopt);
}

TEST(StopFrame, FailsWithoutFunc) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"(func="add",)", ""));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(StopFrame, ReadsArgNamesAndValues) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->args.size(), 2u);
    EXPECT_EQ(frame->args[0].name, "first");
    EXPECT_EQ(frame->args[0].value, "3");
    EXPECT_EQ(frame->args[1].name, "second");
    EXPECT_EQ(frame->args[1].value, "4");
}

TEST(StopFrame, EmptyArgsListGivesNoArgs) {
    auto frame = parse_frame(NO_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->func, "main");
    EXPECT_TRUE(frame->args.empty());
}

TEST(StopFrame, MissingArgsGivesNoArgs) {
    auto frame = parse_frame(INT_ARGS_STACK_INFO);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->func, "add");
    EXPECT_TRUE(frame->args.empty());
}

TEST(StopFrame, ArgsWithoutValuesHaveNulloptValue) {
    auto frame = parse_frame(VALUELESS_ARGS_STOP);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->args.size(), 2u);
    EXPECT_EQ(frame->args[0].name, "first");
    EXPECT_EQ(frame->args[0].value, std::nullopt);
    EXPECT_EQ(frame->args[1].name, "second");
    EXPECT_EQ(frame->args[1].value, std::nullopt);
}

TEST(StopFrame, ArgValuesAreUnescaped) {
    auto frame = parse_frame(ESCAPED_ARGS_STOP);

    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->args.size(), 3u);
    EXPECT_EQ(frame->args[0].name, "msg");
    EXPECT_EQ(frame->args[0].value, R"(0x55555555600b "hi \"there\"\n")");
    EXPECT_EQ(frame->args[1].name, "p");
    EXPECT_EQ(frame->args[1].value, "...");
    EXPECT_EQ(frame->args[2].name, "count");
    EXPECT_EQ(frame->args[2].value, "3");
}

TEST(StopFrame, FailsWhenArgsIsNotAList) {
    auto frame = parse_frame(edited(NO_ARGS_STOP, "args=[]", R"(args="none")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(StopFrame, FailsWhenArgHasNoName) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"({name="first",value="3"})", R"({value="3"})"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(StopFrame, FailsWhenArgValueHasBadEscape) {
    auto frame = parse_frame(edited(ESCAPED_ARGS_STOP, R"({name="count",value="3"})", R"({name="count",value="\q"})"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::ReadBadField);
    EXPECT_EQ(frame.error().context.size(), 1u);
}


TEST(StopFrame, ReadsFile) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->file, "int_args.cpp");
}

TEST(StopFrame, FileIsNulloptWithoutDebugInfo) {
    auto frame = parse_frame(LIBRARY_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->file, std::nullopt);
}


TEST(StopFrame, ReadsFullname) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->fullname, "/home/sjd/Projects/motiondbg/tests/debug_engine/gdb/stop_frame_targets/int_args.cpp");
}

TEST(StopFrame, FullnameIsNulloptWithoutDebugInfo) {
    auto frame = parse_frame(LIBRARY_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->fullname, std::nullopt);
}


TEST(StopFrame, ReadsLine) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->line, 2u);
}

TEST(StopFrame, LineIsNulloptWithoutDebugInfo) {
    auto frame = parse_frame(LIBRARY_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->line, std::nullopt);
}

TEST(StopFrame, FailsOnNonNumericLine) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"(line="2")", R"(line="2a")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::ReadBadField);
    EXPECT_EQ(frame.error().context.size(), 1u);
}

TEST(StopFrame, FailsOnEmptyLine) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"(line="2")", R"(line="")"));

    ASSERT_FALSE(frame);
    EXPECT_EQ(frame.error().kind, ErrorKind::UnexpectedValueField);
    EXPECT_EQ(frame.error().context.size(), 1u);
}


TEST(StopFrame, ReadsFromLibrary) {
    auto frame = parse_frame(LIBRARY_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->func, "write");
    EXPECT_EQ(frame->from_library, "/usr/lib/libc.so.6");
}

TEST(StopFrame, FromLibraryIsNulloptWithDebugInfo) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->from_library, std::nullopt);
}


TEST(StopFrame, ReadsArch) {
    auto frame = parse_frame(INT_ARGS_STOP);

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->arch, "i386:x86-64");
}

TEST(StopFrame, ArchIsNulloptWhenMissing) {
    auto frame = parse_frame(edited(INT_ARGS_STOP, R"(,arch="i386:x86-64")", ""));

    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->arch, std::nullopt);
}


namespace {

Result<StopEvent> parse_event(std::string_view line) {
    mi::Response response = make_response(std::string{ line });
    return StopEvent::from(response.get());
}

} // namespace


TEST(StopEvent, FailsWhenNotATuple) {
    mi::Response response = make_response(std::string{ INT_ARGS_STOP });

    auto event = StopEvent::from(*response.find("reason"));

    ASSERT_FALSE(event);
    EXPECT_EQ(event.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(StopEvent, ReadsBreakpointHit) {
    auto event = parse_event(INT_ARGS_STOP);

    ASSERT_TRUE(event);
    EXPECT_EQ(event->reason, "breakpoint-hit");
    EXPECT_EQ(event->disp, "keep");
    EXPECT_EQ(event->bkptno, 1);
    EXPECT_EQ(event->thread_id, 1);
    EXPECT_EQ(event->core, 21);
    EXPECT_TRUE(event->all_threads_stopped);
    EXPECT_TRUE(event->stopped_threads.empty());

    ASSERT_TRUE(event->frame);
    EXPECT_EQ(event->frame->func, "add");
}

TEST(StopEvent, ReadsStoppedThreadsList) {
    auto event = parse_event(edited(INT_ARGS_STOP, R"(stopped-threads="all")", R"(stopped-threads=["1","3"])"));

    ASSERT_TRUE(event);
    EXPECT_FALSE(event->all_threads_stopped);
    EXPECT_EQ(event->stopped_threads, (std::vector<int>{ 1, 3 }));
}

TEST(StopEvent, FailsOnNonNumericThreadId) {
    auto event = parse_event(edited(INT_ARGS_STOP, R"(thread-id="1")", R"(thread-id="one")"));

    ASSERT_FALSE(event);
    EXPECT_EQ(event.error().kind, ErrorKind::ReadBadField);
}

TEST(StopEvent, FailsWhenFrameIsBad) {
    auto event = parse_event(edited(INT_ARGS_STOP, R"(func="add",)", ""));

    ASSERT_FALSE(event);
    EXPECT_EQ(event.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(StopEvent, ExitedNormallyHasNoFrameOrThread) {
    auto event = parse_event(R"(*stopped,reason="exited-normally")");

    ASSERT_TRUE(event);
    EXPECT_EQ(event->reason, "exited-normally");
    EXPECT_FALSE(event->frame);
    EXPECT_EQ(event->thread_id, std::nullopt);
    EXPECT_EQ(event->exit_code, std::nullopt);
}

TEST(StopEvent, ExitCodeIsReadAsOctal) {
    auto event = parse_event(R"(*stopped,reason="exited",exit-code="012")");

    ASSERT_TRUE(event);
    EXPECT_EQ(event->exit_code, 10);
}

TEST(StopEvent, ReadsWatchpointTrigger) {
    auto event = parse_event(
        R"(*stopped,reason="watchpoint-trigger",wpt={number="2",exp="total"},value={old="1",new="2"},frame={addr="0x0000555555555123",func="main",args=[]},thread-id="1",stopped-threads="all",core="3")"
    );

    ASSERT_TRUE(event);
    ASSERT_TRUE(event->watchpoint);
    EXPECT_EQ(event->watchpoint->number, 2);
    EXPECT_EQ(event->watchpoint->exp, "total");
    EXPECT_EQ(event->watchpoint->old_value, "1");
    EXPECT_EQ(event->watchpoint->new_value, "2");
    EXPECT_EQ(event->watchpoint->value, std::nullopt);
}

TEST(StopEvent, ReadsReadWatchpointTrigger) {
    auto event = parse_event(
        R"(*stopped,reason="read-watchpoint-trigger",hw-rwpt={number="3",exp="total"},value={value="5"},frame={addr="0x0000555555555123",func="main",args=[]},thread-id="1",stopped-threads="all",core="3")"
    );

    ASSERT_TRUE(event);
    ASSERT_TRUE(event->watchpoint);
    EXPECT_EQ(event->watchpoint->number, 3);
    EXPECT_EQ(event->watchpoint->value, "5");
    EXPECT_EQ(event->watchpoint->old_value, std::nullopt);
}

TEST(StopEvent, ReadsWatchpointScope) {
    auto event = parse_event(
        R"(*stopped,reason="watchpoint-scope",wpnum="2",frame={addr="0x0000555555555123",func="main",args=[]},thread-id="1",stopped-threads="all",core="3")"
    );

    ASSERT_TRUE(event);
    EXPECT_EQ(event->wpnum, 2);
    EXPECT_FALSE(event->watchpoint);
}

TEST(StopEvent, ReadsFunctionFinished) {
    auto event = parse_event(
        R"(*stopped,reason="function-finished",frame={addr="0x000055555555513b",func="main",args=[]},gdb-result-var="$1",return-value="0x55555555600b \"hi\"",thread-id="1",stopped-threads="all",core="3")"
    );

    ASSERT_TRUE(event);
    EXPECT_EQ(event->gdb_result_var, "$1");
    EXPECT_EQ(event->return_value, R"(0x55555555600b "hi")");
}

TEST(StopEvent, ReadsSignalReceived) {
    auto event = parse_event(
        R"(*stopped,reason="signal-received",signal-name="SIGSEGV",signal-meaning="Segmentation fault",frame={addr="0x0000555555555123",func="main",args=[]},thread-id="1",stopped-threads="all",core="3")"
    );

    ASSERT_TRUE(event);
    EXPECT_EQ(event->signal_name, "SIGSEGV");
    EXPECT_EQ(event->signal_meaning, "Segmentation fault");
}