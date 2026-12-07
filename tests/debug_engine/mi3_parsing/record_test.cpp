#include <gtest/gtest.h>
#include <vector>
#include "debug_engine/gdb/mi_records.h"

using dbg::mi::Record;
using dbg::mi::RecordType;


TEST(MiRecord, EachTypeCharacterMapsToItsRecordType) {
    EXPECT_EQ(Record{"^done"}.type,             RecordType::Result);
    EXPECT_EQ(Record{"*stopped"}.type,          RecordType::ExecAsync);
    EXPECT_EQ(Record{"=thread-created"}.type,   RecordType::NotifyAsync);
    EXPECT_EQ(Record{"+download"}.type,         RecordType::StatusAsync);
    EXPECT_EQ(Record{R"(~"text")"}.type,        RecordType::Console);
    EXPECT_EQ(Record{R"(@"text")"}.type,        RecordType::Target);
    EXPECT_EQ(Record{R"(&"text")"}.type,        RecordType::Log);
}

TEST(MiRecord, TokenIsClassifiedCorrectly) {
    Record record{"12^done"};
    EXPECT_EQ(record.type, RecordType::Result);
    EXPECT_EQ(record.token, 12u);
    EXPECT_EQ(record.line, "12^done");
    EXPECT_EQ(record.start(), "done");
}

TEST(MiRecord, NoTokenWhenNoDigits) {
    Record record{"^done"};
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "done");
}

TEST(MiRecord, GdbPromptClassifiedCorrectly) {
    Record bare_prompt{"(gdb)"};
    Record spaced_prompt{"(gdb) "};

    EXPECT_EQ(bare_prompt.type, RecordType::Prompt);
    EXPECT_EQ(spaced_prompt.type, RecordType::Prompt);
    EXPECT_EQ(bare_prompt.token, std::nullopt);
}

TEST(MiRecord, LineContainingOnlyDigitsIsOther) {
    Record record{"12345"};

    EXPECT_EQ(record.type, RecordType::Other);
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "12345");
}

TEST(MiRecord, ProgramOutputIsOther) {
    Record record{"Hello world"};

    EXPECT_EQ(record.type, RecordType::Other);
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "Hello world");
}

TEST(MiRecord, BodyStillValidAfterVectorGrows) {
    std::vector<Record> records;
    records.emplace_back("1^done");
    for (int i = 0; i < 100; i++) records.emplace_back("^running");

    EXPECT_EQ(records.front().start(), "done");
}
