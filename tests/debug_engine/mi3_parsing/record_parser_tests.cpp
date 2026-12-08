#include <gtest/gtest.h>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "test_mi_line_sender.h"

using namespace dbg;


TEST(Response, ParsesBreakpointDialogueCorrectly) {
    TestMiLineSender sender(MILINES_PATH); //defined in CMakeLists
    mi::Response response{ mi::Record{ sender.gets() } };

    ASSERT_TRUE(response.ok());
    EXPECT_EQ(response.status_code(), mi::Response::StatusCode::Done);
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
    mi::Response response{ mi::Record{ sender.gets() } };

    ASSERT_TRUE(response.ok());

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
    mi::Response response{ mi::Record{ "7^done" } };

    EXPECT_TRUE(response.ok());
    EXPECT_EQ(response.token(), 7u);
    EXPECT_EQ(response.status_message(), "done");
    ASSERT_TRUE(response.get().is_tuple());
    EXPECT_TRUE(response.get().as_tuple()->empty());
}

TEST(Response, ErrorMessageSuccessfullyCaptured) {
    mi::Response response{ mi::Record{ R"(^error,msg="No symbol \"x\" in current context.")" } };

    EXPECT_FALSE(response.ok());
    EXPECT_EQ(response.status_code(), mi::Response::StatusCode::Error);
    EXPECT_EQ(response.error_message(), R"(No symbol \"x\" in current context.)"); 
}

TEST(Response, RunningOrExit) {
    mi::Response running{ mi::Record{ "^running" } };
    mi::Response exit{ mi::Record{ "^exit" } };

    EXPECT_EQ(running.status_code(), mi::Response::StatusCode::Running);
    EXPECT_TRUE(running.ok());
    EXPECT_EQ(exit.status_code(), mi::Response::StatusCode::Exit);
    EXPECT_FALSE(exit.ok());
}

TEST(Response, ParsesAsyncStoppedRecord) {
    mi::Response response{ mi::Record{
        R"(*stopped,reason="breakpoint-hit",bkptno="1",frame={func="main",args=[],line="19"},thread-id="1",stopped-threads="all")"
    } };

    ASSERT_TRUE(response.ok());
    EXPECT_EQ(response.type(), mi::RecordType::ExecAsync);
    EXPECT_EQ(response.status_message(), "stopped");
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
    EXPECT_EQ(mi::Response{ mi::Record{ R"(^done,bkpt={number="1")" } }.status_code(),  mi::Response::StatusCode::Malformed); // unclosed {
    EXPECT_EQ(mi::Response{ mi::Record{ R"(^done,number="1)" } }.status_code(),         mi::Response::StatusCode::Malformed); // unclosed "
    EXPECT_EQ(mi::Response{ mi::Record{ R"(^done,number=)" } }.status_code(),           mi::Response::StatusCode::Malformed); // no value
    EXPECT_EQ(mi::Response{ mi::Record{ R"(^done,=1)" } }.status_code(),                mi::Response::StatusCode::Malformed); // no key
    EXPECT_EQ(mi::Response{ mi::Record{ R"(^get_rekt_nerd)" } }.status_code(),          mi::Response::StatusCode::Malformed); // unknown class
}

TEST(Response, StreamOrPromptRecordHandling) {
    EXPECT_EQ(mi::Response{ mi::Record{ R"(~"hello\n")" } }.status_code(),  mi::Response::StatusCode::Malformed);
    EXPECT_EQ(mi::Response{ mi::Record{ "(gdb)" } }.status_code(),          mi::Response::StatusCode::Malformed);
}
