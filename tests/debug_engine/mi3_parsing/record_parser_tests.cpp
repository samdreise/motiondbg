#include <gtest/gtest.h>
#include <cassert>
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/record_parser.h"
#include "test_mi_line_sender.h"

using namespace dbg;


TEST(RecordParser, ParsesBreakpointDialogueCorrectly) {
    TestMiLineSender sender(MILINES_PATH); //defined in CMakeLists
    mi::Record record = mi::classify_line(sender.gets());
    mi::RecordParser parsed_record(record, "done,");
    EXPECT_TRUE(parsed_record.get().is_tuple());    // top level value tree should be tuple
    
    const auto& tuple = parsed_record.get();
    const auto& kvp = tuple.find("bkpt");

    EXPECT_TRUE(kvp->as_tuple()->size() == 12); // parsed record should have 12 seperate 12 kv pairs

    EXPECT_EQ(kvp->as_tuple()->at(0).svkey, "number");
    EXPECT_EQ(*kvp->as_tuple()->at(0).value.as_string(), "1");

    EXPECT_EQ(kvp->as_tuple()->at(1).svkey, "type");
    EXPECT_EQ(*kvp->as_tuple()->at(1).value.as_string(), "breakpoint");

    EXPECT_EQ(kvp->as_tuple()->at(2).svkey, "disp");
    EXPECT_EQ(*kvp->as_tuple()->at(2).value.as_string(), "keep");

    EXPECT_EQ(kvp->as_tuple()->at(3).svkey, "enabled");
    EXPECT_EQ(*kvp->as_tuple()->at(3).value.as_string(), "y");

    EXPECT_EQ(kvp->as_tuple()->at(4).svkey, "addr");
    EXPECT_EQ(*kvp->as_tuple()->at(4).value.as_string(), "0x00000000000021f5");

    EXPECT_EQ(kvp->as_tuple()->at(5).svkey, "func");
    EXPECT_EQ(*kvp->as_tuple()->at(5).value.as_string(), "main()");

    EXPECT_EQ(kvp->as_tuple()->at(6).svkey, "file");
    EXPECT_EQ(*kvp->as_tuple()->at(6).value.as_string(), "target.cpp");

    EXPECT_EQ(kvp->as_tuple()->at(7).svkey, "fullname");
    EXPECT_EQ(*kvp->as_tuple()->at(7).value.as_string(), "/home/sjd/Projects/motiondbg/debug_target/target.cpp");

    EXPECT_EQ(kvp->as_tuple()->at(8).svkey, "line");
    EXPECT_EQ(*kvp->as_tuple()->at(8).value.as_string(), "19");

    //thread-groups should be a LIST
    EXPECT_EQ(kvp->as_tuple()->at(9).svkey, "thread-groups");
    EXPECT_TRUE(kvp->as_tuple()->at(9).value.is_list()); // is a list: thread-groups=[i1]
    EXPECT_EQ(*kvp->as_tuple()->at(9).value.as_list()->at(0).as_string(), "i1");

    
    EXPECT_EQ(kvp->as_tuple()->at(10).svkey, "times");
    EXPECT_EQ(*kvp->as_tuple()->at(10).value.as_string(), "0");

    EXPECT_EQ(kvp->as_tuple()->at(11).svkey, "original-location");
    EXPECT_EQ(*kvp->as_tuple()->at(11).value.as_string(), "main");
}



