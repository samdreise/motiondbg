#include <gtest/gtest.h>
#include "utils/string_helpers.h"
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

TEST(StringHelpers, consume_key) {

    std::string_view sv1 = "front,back";
    EXPECT_TRUE(consume_key(sv1, "front"));
    EXPECT_EQ(sv1, ",back");

    std::string_view sv2 = "xfront,back";
    EXPECT_FALSE(consume_key(sv2, "front"));
    EXPECT_EQ(sv2, "xfront,back");


    std::string_view sv3 = "fro";
    EXPECT_FALSE(consume_key(sv3, "front"));
    EXPECT_EQ(sv3, "fro");

    std::string_view exact = "front";
    EXPECT_TRUE(consume_key(exact, "front"));
    EXPECT_TRUE(exact.empty());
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

    auto mixed = create_unescaped_string(R"(a\tb\101c)");
    ASSERT_TRUE(mixed);
    EXPECT_EQ(*mixed, "a\tbAc");
}

TEST(StringHelpers, find_and_consume_char) {
    std::string_view sv = "key=value";
    EXPECT_TRUE(find_and_consume_char(sv, '='));
    EXPECT_EQ(sv, "value");

    std::string_view first_only = "a,b,c";
    EXPECT_TRUE(find_and_consume_char(first_only, ','));
    EXPECT_EQ(first_only, "b,c");

    std::string_view at_end = "abc,";
    EXPECT_TRUE(find_and_consume_char(at_end, ','));
    EXPECT_TRUE(at_end.empty());

    std::string_view missing = "no comma here";
    EXPECT_FALSE(find_and_consume_char(missing, ','));
    EXPECT_EQ(missing, "no comma here");

    std::string_view empty = {};
    EXPECT_FALSE(find_and_consume_char(empty, ','));
}

TEST(StringHelpers, string_view_to_size_t) {
    EXPECT_EQ(string_view_to_size_t("0"), 0u);
    EXPECT_EQ(string_view_to_size_t("42"), 42u);
    EXPECT_EQ(string_view_to_size_t("007"), 7u);
    EXPECT_EQ(string_view_to_size_t("123456"), 123456u);

    auto letter = string_view_to_size_t("4a2");
    ASSERT_FALSE(letter);
    EXPECT_EQ(letter.error().kind, ErrorKind::ReadBadField);

    EXPECT_FALSE(string_view_to_size_t("-1"));  // no negatives
    EXPECT_FALSE(string_view_to_size_t(" 1"));  // no whitespace
    EXPECT_FALSE(string_view_to_size_t("1.5")); // no decimals
}

TEST(StringHelpers, peek_next_char) {
    std::string_view sv = "{tuple}";
    EXPECT_TRUE(peek_next_char(sv, '{'));
    EXPECT_FALSE(peek_next_char(sv, '['));
    EXPECT_EQ(sv, "{tuple}"); // peeking never consumes

    EXPECT_TRUE(peek_next_char(sv, "[{\""));
    EXPECT_FALSE(peek_next_char(sv, "[\""));
    EXPECT_FALSE(peek_next_char(sv, std::string_view{}));
}