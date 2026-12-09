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

TEST(StringHelpers, take_until_char) {

    std::string_view sv = "LHS=RHS";
    auto result = take_until_char(sv, '=');

    ASSERT_TRUE(result);
    EXPECT_EQ(*result, "LHS");
    EXPECT_EQ(sv, "=RHS");


    std::string_view no_eq_sign = "Text does not contain an equal sign";
    EXPECT_FALSE(take_until_char(no_eq_sign, '='));
    EXPECT_EQ(no_eq_sign, "Text does not contain an equal sign"); // sv is not mutated as the key was not found

    std::string_view char_at_front = "=RHS"; // returns an empty view, sv is unchanged
    auto empty_result = take_until_char(char_at_front, '=');
    ASSERT_TRUE(empty_result);
    EXPECT_EQ(*empty_result, "");
    EXPECT_EQ(char_at_front, "=RHS");


    std::string_view empty = {};
    EXPECT_FALSE(take_until_char(empty, '='));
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

TEST(StringHelpers, take_unescaped_quoted_field) {
    std::string_view empty = {};
    EXPECT_FALSE(take_quoted_field(empty));

    std::string_view quoted_field_not_at_front = R"(value="expression")";
    EXPECT_TRUE(consume_key(quoted_field_not_at_front, "value="));
    auto quoted_field = take_quoted_field(quoted_field_not_at_front);
    EXPECT_TRUE(quoted_field);
    EXPECT_EQ(*quoted_field, "expression");

    std::string_view invalid = R"(value="expr)"; // non terminating string
    EXPECT_TRUE(consume_key(invalid, "value="));
    auto malformed_quoted_field = take_quoted_field(invalid);
    EXPECT_FALSE(malformed_quoted_field);
    EXPECT_EQ(invalid, R"("expr)"); // invalid string was not returned

    std::string_view empty_field = R"("")";
    auto empty_result = take_quoted_field(empty_field);
    ASSERT_TRUE(empty_result);
    EXPECT_EQ(*empty_result, "");
    EXPECT_TRUE(empty_field.empty());

    std::string_view no_leading_quote = R"(abc")";
    EXPECT_FALSE(take_quoted_field(no_leading_quote));
    EXPECT_EQ(no_leading_quote, R"(abc")");

    std::string_view lone_quote = R"(")";
    EXPECT_FALSE(take_quoted_field(lone_quote));

    std::string_view trailing = R"("a",b="c")";
    auto first = take_quoted_field(trailing);
    ASSERT_TRUE(first);
    EXPECT_EQ(*first, "a");
    EXPECT_EQ(trailing, R"(,b="c")");
}

TEST(StringHelpers, take_escaped_quoted_field) {
    std::string_view escaped_quote = R"("a\"b")";
    auto quote_result = take_quoted_field(escaped_quote);
    ASSERT_TRUE(quote_result);
    EXPECT_EQ(*quote_result, "a\"b");
    EXPECT_EQ(quote_result->size(), 3u);
    EXPECT_TRUE(escaped_quote.empty());

    std::string_view escaped_backslash = R"("\\")";
    auto backslash_result = take_quoted_field(escaped_backslash);
    ASSERT_TRUE(backslash_result);
    EXPECT_EQ(backslash_result->size(), 1u);
    EXPECT_EQ(*backslash_result, "\\");

    std::string_view simple_escapes = R"("\n\t\r\a\b\f\v")";
    auto simple_result = take_quoted_field(simple_escapes);
    ASSERT_TRUE(simple_result);
    EXPECT_EQ(simple_result->size(), 7u);
    EXPECT_EQ(*simple_result, "\n\t\r\a\b\f\v");

    std::string_view octal = R"("\101")";
    auto octal_result = take_quoted_field(octal);
    ASSERT_TRUE(octal_result);
    EXPECT_EQ(*octal_result, "A");


    std::string_view octal_max = R"("\377")";
    auto octal_max_result = take_quoted_field(octal_max);
    ASSERT_TRUE(octal_max_result);
    ASSERT_EQ(octal_max_result->size(), 1u);
    EXPECT_EQ((*octal_max_result)[0], '\xFF');

    std::string_view octal_nul = R"("\000")"; // embedded NUL is kept as a byte
    auto octal_nul_result = take_quoted_field(octal_nul);
    ASSERT_TRUE(octal_nul_result);
    ASSERT_EQ(octal_nul_result->size(), 1u);
    EXPECT_EQ((*octal_nul_result)[0], '\0');

    std::string_view octal_then_digit = R"("\1012")"; // only 3 digits belong to the octal
    auto octal_then_digit_result = take_quoted_field(octal_then_digit);
    ASSERT_TRUE(octal_then_digit_result);
    EXPECT_EQ(*octal_then_digit_result, "A2");

    std::string_view unknown_escape = R"("bad\q")";
    EXPECT_FALSE(take_quoted_field(unknown_escape));
    EXPECT_EQ(unknown_escape, R"("bad\q")"); // sv is not mutated on a malformed escape

    std::string_view short_octal = R"("\12")"; // gdb always emits 3 digit octals
    EXPECT_FALSE(take_quoted_field(short_octal));

    std::string_view escaped_unterminated = R"("abc\")"; // the only R(") is escaped
    EXPECT_FALSE(take_quoted_field(escaped_unterminated));

    std::string_view escape_with_trailing = R"("x\ny",rest)";
    auto trailing_result = take_quoted_field(escape_with_trailing);
    ASSERT_TRUE(trailing_result);
    EXPECT_EQ(*trailing_result, "x\ny");
    EXPECT_EQ(escape_with_trailing, ",rest");

    std::string_view mi_payload = R"("\"Hello, world!\\n\"")"; // example from the header doc
    auto mi_result = take_quoted_field(mi_payload);
    ASSERT_TRUE(mi_result);
    EXPECT_EQ(*mi_result, "\"Hello, world!\\n\"");
}

TEST(StringHelpers, create_unescaped_string) {
    auto empty = create_unescaped_string("");
    ASSERT_TRUE(empty);
    EXPECT_EQ(*empty, "");

    auto plain = create_unescaped_string("no escapes here");
    ASSERT_TRUE(plain);
    EXPECT_EQ(*plain, "no escapes here");

    EXPECT_FALSE(create_unescaped_string(R"(trailing\)")); // ends on a lone R(\)

    auto mixed = create_unescaped_string(R"(a\tb\101c)");
    ASSERT_TRUE(mixed);
    EXPECT_EQ(*mixed, "a\tbAc");
}

TEST(StringHelpers, take_quoted_field_as_size_t) {
    std::string_view num42 = R"("42")";
    std::string_view num4a2 = R"("4a2")";
    std::string_view raw42 = "42";
    std::string_view invalid = R"("")";
    EXPECT_EQ(take_quoted_field_as_size_t(num42), 42u);
    EXPECT_EQ(take_quoted_field_as_size_t(num4a2), std::nullopt);
    EXPECT_EQ(take_quoted_field_as_size_t(raw42), std::nullopt); // not quoted
    EXPECT_EQ(take_quoted_field_as_size_t(invalid), std::nullopt); // empty number is invalid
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
