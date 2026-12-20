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
    Record with_token = make_record("12^done");
    EXPECT_EQ(with_token.type, RecordType::Result);
    EXPECT_EQ(with_token.token, 12u);
    EXPECT_EQ(with_token.line, "12^done");
    EXPECT_EQ(with_token.start(), "done");

    Record no_token = make_record("^done");
    EXPECT_EQ(no_token.token, std::nullopt);
    EXPECT_EQ(no_token.start(), "done");
}

TEST(MiRecord, GdbPromptClassifiedCorrectly) {
    Record bare_prompt = make_record("(gdb)");
    Record spaced_prompt = make_record("(gdb) ");

    EXPECT_EQ(bare_prompt.type, RecordType::Prompt);
    EXPECT_EQ(spaced_prompt.type, RecordType::Prompt);
    EXPECT_EQ(bare_prompt.token, std::nullopt);
}

TEST(MiRecord, ProgramOutputIsOther) {
    Record text = make_record("Hello world");
    EXPECT_EQ(text.type, RecordType::Other);
    EXPECT_EQ(text.token, std::nullopt);
    EXPECT_EQ(text.start(), "Hello world");

    Record digits = make_record("12345");
    EXPECT_EQ(digits.type, RecordType::Other);
    EXPECT_EQ(digits.token, std::nullopt);
    EXPECT_EQ(digits.start(), "12345");
}

TEST(MiRecord, EmptyLineFails) {
    auto record = Record::from("");

    ASSERT_FALSE(record);
    EXPECT_EQ(record.error().kind, ErrorKind::BadMiLine);
}

TEST(MiRecord, StartStillValidAfterVectorGrows) {
    std::vector<Record> records;
    records.push_back(make_record("1^done"));
    for (int i = 0; i < 100; i++) records.push_back(make_record("^running"));

    EXPECT_EQ(records.front().start(), "done");
}