#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "debug_engine/gdb/mi_records.h"

using mdbg::mi::Record;
using mdbg::mi::RecordType;

namespace {

// Helper 
Record make_record(std::string line) {
    return Record::from(std::move(line)).value();
}

} // namespace


TEST(MiRecord, EachTypeCharacterMapsToItsRecordType) {
    EXPECT_EQ(make_record("^done").type,             RecordType::Result);
    EXPECT_EQ(make_record("*stopped").type,          RecordType::ExecAsync);
    EXPECT_EQ(make_record("=thread-created").type,   RecordType::NotifyAsync);
    EXPECT_EQ(make_record("+download").type,         RecordType::StatusAsync);
    EXPECT_EQ(make_record(R"(~"text")").type,        RecordType::Console);
    EXPECT_EQ(make_record(R"(@"text")").type,        RecordType::Target);
    EXPECT_EQ(make_record(R"(&"text")").type,        RecordType::Log);
}

TEST(MiRecord, TokenIsClassifiedCorrectly) {
    Record record = make_record("12^done");
    EXPECT_EQ(record.type, RecordType::Result);
    EXPECT_EQ(record.token, 12u);
    EXPECT_EQ(record.line, "12^done");
    EXPECT_EQ(record.start(), "done");
}

TEST(MiRecord, NoTokenWhenNoDigits) {
    Record record = make_record("^done");
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "done");
}

TEST(MiRecord, GdbPromptClassifiedCorrectly) {
    Record bare_prompt = make_record("(gdb)");
    Record spaced_prompt = make_record("(gdb) ");

    EXPECT_EQ(bare_prompt.type, RecordType::Prompt);
    EXPECT_EQ(spaced_prompt.type, RecordType::Prompt);
    EXPECT_EQ(bare_prompt.token, std::nullopt);
}

TEST(MiRecord, LineContainingOnlyDigitsIsOther) {
    Record record = make_record("12345");

    EXPECT_EQ(record.type, RecordType::Other);
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "12345");
}

TEST(MiRecord, ProgramOutputIsOther) {
    Record record = make_record("Hello world");

    EXPECT_EQ(record.type, RecordType::Other);
    EXPECT_EQ(record.token, std::nullopt);
    EXPECT_EQ(record.start(), "Hello world");
}

TEST(MiRecord, EmptyLineFails) {
    auto record = Record::from("");

    ASSERT_FALSE(record);
    EXPECT_EQ(record.error().kind, ErrorKind::BadMiLine);
}

TEST(MiRecord, BodyStillValidAfterVectorGrows) {
    std::vector<Record> records;
    records.push_back(make_record("1^done"));
    for (int i = 0; i < 100; i++) records.push_back(make_record("^running"));

    EXPECT_EQ(records.front().start(), "done");
}