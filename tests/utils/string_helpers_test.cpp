#include <gtest/gtest.h>
#include "mdbg/utils/string_helpers.h"
#include <string_view>
#include <optional>


using namespace utl;
TEST(StringHelpers, consume_char) {
    std::string_view sv1 = "text";
    bool sv1_consumed = consume_char(sv1, 't');

    EXPECT_TRUE(sv1_consumed);
    EXPECT_EQ(sv1, "ext");

    std::string_view sv2 = "hello";
    bool sv2_consumed = consume_char(sv2, 'X');
    EXPECT_FALSE(sv2_consumed);
    EXPECT_EQ(sv2, "hello");

    std::string_view empty = {};
    EXPECT_FALSE(consume_char(empty, 't'));
    EXPECT_TRUE(empty.empty());

    std::string_view repeated = "ttx"; //consume single char
    EXPECT_TRUE(consume_char(repeated, 't'));
    EXPECT_EQ(repeated, "tx");
}

TEST(StringHelpers, create_unescaped_string) {
    auto empty = create_unescaped_string("");
    ASSERT_TRUE(empty);
    EXPECT_EQ(*empty, "");

    auto plain = create_unescaped_string("no escapes here");
    ASSERT_TRUE(plain);
    EXPECT_EQ(*plain, "no escapes here");

    auto lone_backslash = create_unescaped_string(R"(trailing\)"); // ends on a lone R(\)
    ASSERT_FALSE(lone_backslash);
    EXPECT_EQ(lone_backslash.error().kind, ErrorKind::ReadBadField);

    auto unknown_escape = create_unescaped_string(R"(bad\q)");
    ASSERT_FALSE(unknown_escape);
    EXPECT_EQ(unknown_escape.error().kind, ErrorKind::ReadBadField);

    auto mixed = create_unescaped_string(R"(a\tb\101c\"d\\)");
    ASSERT_TRUE(mixed);
    EXPECT_EQ(*mixed, "a\tbAc\"d\\");
}

TEST(StringHelpers, find_and_consume_char) {
    std::string_view first_only = "a,b,c";
    EXPECT_TRUE(find_and_consume_char(first_only, ','));
    EXPECT_EQ(first_only, "b,c");

    std::string_view at_end = "abc,";
    EXPECT_TRUE(find_and_consume_char(at_end, ','));
    EXPECT_TRUE(at_end.empty());

    std::string_view missing = "no comma here";
    EXPECT_FALSE(find_and_consume_char(missing, ','));
    EXPECT_EQ(missing, "no comma here");
}

TEST(StringHelpers, string_view_to_size_t) {
    EXPECT_EQ(string_view_to_size_t("0"), 0u);
    EXPECT_EQ(string_view_to_size_t("42"), 42u);
    EXPECT_EQ(string_view_to_size_t("007"), 7u);

    auto letter = string_view_to_size_t("4a2");
    ASSERT_FALSE(letter);
    EXPECT_EQ(letter.error().kind, ErrorKind::ReadBadField);

    auto empty = string_view_to_size_t("");
    ASSERT_FALSE(empty);
    EXPECT_EQ(empty.error().kind, ErrorKind::UnexpectedValueField);
}