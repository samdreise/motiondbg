#include <gtest/gtest.h>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "test_mi_line_sender.h"

using namespace mdbg;

namespace {

// Helper
mi::Record make_record(std::string line) {
    return mi::Record::from(std::move(line)).value();
}

mi::Status get_status_of_line(std::string line) {
    return mi::Response{ make_record(std::move(line)) }.status();
}

} // namespace

TEST(Response, ParsesBreakpointDialogueCorrectly) {
    TestMiLineSender sender(MILINES_PATH); //defined in CMakeLists
    mi::Response response{ make_record(sender.gets()) };

    ASSERT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.status_message(), "done");
    EXPECT_TRUE(response.get().is_tuple());    // top level value tree should be tuple

    const mi::Value* bkpt = response.find("bkpt");
    ASSERT_NE(bkpt, nullptr);
    ASSERT_TRUE(bkpt->is_tuple());

    const mi::Value::Tuple& fields = *bkpt->as_tuple();
    ASSERT_EQ(fields.size(), 12u); // parsed record should have 12 seperate kv pairs

    EXPECT_EQ(fields.at(0).key, "number");
    EXPECT_EQ(*fields.at(0).value.as_string(), "1");

    EXPECT_EQ(fields.at(1).key, "type");
    EXPECT_EQ(*fields.at(1).value.as_string(), "breakpoint");

    EXPECT_EQ(fields.at(2).key, "disp");
    EXPECT_EQ(*fields.at(2).value.as_string(), "keep");

    EXPECT_EQ(fields.at(3).key, "enabled");
    EXPECT_EQ(*fields.at(3).value.as_string(), "y");

    EXPECT_EQ(fields.at(4).key, "addr");
    EXPECT_EQ(*fields.at(4).value.as_string(), "0x00000000000021f5");

    EXPECT_EQ(fields.at(5).key, "func");
    EXPECT_EQ(*fields.at(5).value.as_string(), "main()");

    EXPECT_EQ(fields.at(6).key, "file");
    EXPECT_EQ(*fields.at(6).value.as_string(), "target.cpp");

    EXPECT_EQ(fields.at(7).key, "fullname");
    EXPECT_EQ(*fields.at(7).value.as_string(), "/home/sjd/Projects/motiondbg/debug_target/target.cpp");

    EXPECT_EQ(fields.at(8).key, "line");
    EXPECT_EQ(*fields.at(8).value.as_string(), "19");

    //thread-groups should be a LIST
    EXPECT_EQ(fields.at(9).key, "thread-groups");
    ASSERT_TRUE(fields.at(9).value.is_list()); // is a list: thread-groups=[i1]
    EXPECT_EQ(*fields.at(9).value.as_list()->at(0).as_string(), "i1");

    EXPECT_EQ(fields.at(10).key, "times");
    EXPECT_EQ(*fields.at(10).value.as_string(), "0");

    EXPECT_EQ(fields.at(11).key, "original-location");
    EXPECT_EQ(*fields.at(11).value.as_string(), "main");
}

TEST(Response, ParsesKeyedListOfTuples) {
    TestMiLineSender sender(MILINES_PATH);
    sender.gets(); // skip the breakpoint line
    mi::Response response{ make_record(sender.gets()) };

    ASSERT_EQ(response.status(), mi::Status::Ok);

    const mi::Value* children = response.find("children");
    ASSERT_NE(children, nullptr);
    ASSERT_TRUE(children->is_list());
    ASSERT_EQ(children->as_list()->size(), 10u);

    const mi::Value& first = children->as_list()->front();
    ASSERT_TRUE(first.is_tuple());
    EXPECT_EQ(*first.find("name")->as_string(), "var1.0");
    EXPECT_EQ(*first.find("value")->as_string(), "-9040");

    EXPECT_EQ(*response.find("has_more")->as_string(), "0"); // top level field that is behind the children=[],has_more="0"}
}

TEST(Response, SimpleTokenAndDoneResponse) {
    mi::Response response{ make_record("7^done") };

    EXPECT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.token(), 7u);
    EXPECT_EQ(response.status_message(), "done");
    EXPECT_FALSE(response.async());
    ASSERT_TRUE(response.get().is_tuple());
    EXPECT_TRUE(response.get().as_tuple()->empty());
}

TEST(Response, ErrorMessageSuccessfullyCaptured) {
    mi::Response response{ make_record(R"(^error,msg="No symbol \"x\" in current context.")") };

    EXPECT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.status_message(), "error");
    EXPECT_EQ(response.error_message(), R"(No symbol \"x\" in current context.)");
}

TEST(Response, RunningOrExit) {
    mi::Response running{ make_record("^running") };
    mi::Response exit{ make_record("^exit") };

    EXPECT_EQ(running.status(), mi::Status::Ok);
    EXPECT_EQ(running.status_message(), "running");
    EXPECT_EQ(exit.status(), mi::Status::Ok);
    EXPECT_EQ(exit.status_message(), "exit");
}

TEST(Response, ParsesAsyncStoppedRecord) {
    mi::Response response{ make_record(
        R"(*stopped,reason="breakpoint-hit",bkptno="1",frame={func="main",args=[],line="19"},thread-id="1",stopped-threads="all")"
    ) };

    ASSERT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.type(), mi::RecordType::ExecAsync);
    EXPECT_EQ(response.status_message(), "stopped");
    EXPECT_TRUE(response.async());
    EXPECT_EQ(*response.find("reason")->as_string(), "breakpoint-hit");

    const mi::Value* frame = response.find("frame");
    ASSERT_NE(frame, nullptr);
    EXPECT_EQ(*frame->find("line")->as_string(), "19");

    const mi::Value* args = frame->find("args");
    ASSERT_NE(args, nullptr);
    EXPECT_TRUE(args->is_list());           // [] is an empty list
    EXPECT_TRUE(args->as_list()->empty());
}

TEST(Response, MalformedInputCaught) {
    EXPECT_EQ(get_status_of_line(R"(^done,bkpt={number="1")"),  mi::Status::Malformed); // unclosed {
    EXPECT_EQ(get_status_of_line(R"(^done,number="1)"),         mi::Status::Malformed); // unclosed "
    EXPECT_EQ(get_status_of_line(R"(^done,number=)"),           mi::Status::Malformed); // no value
    EXPECT_EQ(get_status_of_line(R"(^done,=1)"),                mi::Status::Malformed); // no key
    EXPECT_EQ(get_status_of_line(R"(^done,list=[)"),            mi::Status::Malformed); // cut off straight after [
    EXPECT_EQ(get_status_of_line(R"(^done,list=["a")"),         mi::Status::Malformed); // unclosed [
    EXPECT_EQ(get_status_of_line(R"(^done,number="1"junk)"),    mi::Status::Malformed); // leftover characters
}

TEST(Response, StreamOrPromptRecordHandling) {
    EXPECT_EQ(get_status_of_line(R"(~"hello\n")"),  mi::Status::Null);
    EXPECT_EQ(get_status_of_line(R"(@"hello\n")"),  mi::Status::Null);
    EXPECT_EQ(get_status_of_line(R"(&"info\n")"),   mi::Status::Null);
    EXPECT_EQ(get_status_of_line("(gdb)"),          mi::Status::Null);
}

TEST(Response, ProgramOutputStaysMalformed) {
    mi::Response response{ make_record("Hello world") };

    EXPECT_EQ(response.status(), mi::Status::Malformed);
    EXPECT_FALSE(response.async());
    EXPECT_EQ(response.find("anything"), nullptr);
}

TEST(Response, MalformedKeepsResultsParsedBeforeTheError) {
    mi::Response response{ make_record(R"(^done,good="1",bad=)") };

    EXPECT_EQ(response.status(), mi::Status::Malformed);
    EXPECT_FALSE(response.async());

    const mi::Value* good = response.find("good");
    ASSERT_NE(good, nullptr);
    EXPECT_EQ(*good->as_string(), "1");
    EXPECT_EQ(response.find("bad"), nullptr);
}

TEST(Response, NoTokenWhenNoneGiven) {
    mi::Response response{ make_record("^done") };

    EXPECT_EQ(response.token(), std::nullopt);
}

TEST(Response, ErrorWithoutMsgHasEmptyErrorMessage) {
    mi::Response response{ make_record("^error") };

    EXPECT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.error_message(), "");
}

TEST(Response, DoneNeverSetsErrorMessage) {
    mi::Response response{ make_record(R"(^done,msg="not an error")") };

    EXPECT_EQ(response.error_message(), "");
}

TEST(Response, ParsesNotifyAsyncRecord) {
    mi::Response response{ make_record(R"(=thread-created,id="1",group-id="i1")") };

    ASSERT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(response.type(), mi::RecordType::NotifyAsync);
    EXPECT_EQ(response.status_message(), "thread-created");
    EXPECT_TRUE(response.async());
    EXPECT_EQ(*response.find("id")->as_string(), "1");
    EXPECT_EQ(*response.find("group-id")->as_string(), "i1");
}

TEST(Response, StringsStayEscaped) {
    mi::Response response{ make_record(R"(^done,value="say \"hi\"\n")") };

    ASSERT_EQ(response.status(), mi::Status::Ok);
    EXPECT_EQ(*response.find("value")->as_string(), R"(say \"hi\"\n)");
}

TEST(Response, ParsesListOfUnkeyedTuples) {
    mi::Response response{ make_record(R"(^done,changelist=[{name="var1",value="1"},{name="var2",value="2"}])") };

    ASSERT_EQ(response.status(), mi::Status::Ok);

    const mi::Value* changelist = response.find("changelist");
    ASSERT_NE(changelist, nullptr);
    ASSERT_TRUE(changelist->is_list());
    ASSERT_EQ(changelist->as_list()->size(), 2u);

    const mi::Value& second = changelist->as_list()->at(1);
    EXPECT_EQ(*second.find("name")->as_string(), "var2");
    EXPECT_EQ(*second.find("value")->as_string(), "2");
}

TEST(Response, ParsesNestedLists) {
    mi::Response response{ make_record(R"(^done,grid=[["a","b"],[],["c"]])") };

    ASSERT_EQ(response.status(), mi::Status::Ok);

    const mi::Value::List& grid = *response.find("grid")->as_list();
    ASSERT_EQ(grid.size(), 3u);
    EXPECT_EQ(grid.at(0).as_list()->size(), 2u);
    EXPECT_TRUE(grid.at(1).as_list()->empty());
    EXPECT_EQ(*grid.at(2).as_list()->at(0).as_string(), "c");
}

TEST(Value, FindReturnsNullWhenMissingOrNotATuple) {
    mi::Response response{ make_record(R"(^done,name="x",list=["a"])") };

    EXPECT_EQ(response.find("missing"), nullptr);
    EXPECT_EQ(response.find("name")->find("anything"), nullptr); // string
    EXPECT_EQ(response.find("list")->find("anything"), nullptr); // list
}

TEST(Value, FindReturnsFirstMatchingKey) {
    mi::Response response{ make_record(R"(^done,dup="first",dup="second")") };

    EXPECT_EQ(*response.find("dup")->as_string(), "first");
}