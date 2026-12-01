#include <gtest/gtest.h>
#include "debug_engine/mi3_parsing/record.h"


TEST(MiRecord, EachTypeCharacterMapsToItsRecordType) {
    EXPECT_EQ(dbg::mi::classify_line("^done").type,             dbg::mi::RecordType::Result);
    EXPECT_EQ(dbg::mi::classify_line("*stopped").type,          dbg::mi::RecordType::ExecAsync);
    EXPECT_EQ(dbg::mi::classify_line("=thread-created").type,   dbg::mi::RecordType::NotifyAsync);
    EXPECT_EQ(dbg::mi::classify_line("+download").type,         dbg::mi::RecordType::StatusAsync);
    EXPECT_EQ(dbg::mi::classify_line(R"(~"text")").type,        dbg::mi::RecordType::Console);
    EXPECT_EQ(dbg::mi::classify_line(R"(@"text")").type,        dbg::mi::RecordType::Target);
    EXPECT_EQ(dbg::mi::classify_line(R"(&"text")").type,        dbg::mi::RecordType::Log);
}

TEST(MiRecord, TokenIsClassifiedCorrectly) {
    dbg::mi::Record record = dbg::mi::classify_line("12^done");
    EXPECT_EQ(record.type, dbg::mi::RecordType::Result);
    EXPECT_EQ(record.token, 12u);
    EXPECT_EQ(record.response, "12^done");
}

TEST(MiRecord, GdbPromptClassifiedCorrectly) {
    dbg::mi::Record bare_prompt = dbg::mi::classify_line("(gdb)");
    dbg::mi::Record spaced_prompt = dbg::mi::classify_line("(gdb) ");

    EXPECT_EQ(bare_prompt.type, dbg::mi::RecordType::Prompt);
    EXPECT_EQ(spaced_prompt.type, dbg::mi::RecordType::Prompt);
    EXPECT_EQ(bare_prompt.token, std::nullopt);
}

TEST(MiRecord, LineContainingOnlyDigitsIsOther) {
    dbg::mi::Record record = dbg::mi::classify_line("12345");

    EXPECT_EQ(record.type, dbg::mi::RecordType::Other);
    EXPECT_EQ(record.token, std::nullopt);
}
