#include <gtest/gtest.h>
#include "debug_engine/mi3_parsing/key_value.h"
#include <string_view>
#include <string>
#include <vector>

/*
using mdbg::mi::VarField;
using mdbg::mi::takeVariableKey;
using mdbg::mi::parseStackListLocals;

TEST(MiResult, takeVariableKeyMapsEveryKnownKey) {
    for (const auto& key : mdbg::mi::kVarFieldParseKeys) {
        std::string input = std::string(key.variable) + R"(="x")";
        std::string_view sv = input;
        EXPECT_EQ(takeVariableKey(sv), key.field) << "key: " << key.variable;
        EXPECT_EQ(sv, R"(="x")") << "key: " << key.variable; // '=' is left for the caller
    }
}

TEST(MiResult, takeVariableKey) {
    std::string_view name = R"(name="var1",numchild="0")";
    EXPECT_EQ(takeVariableKey(name), VarField::Name);
    EXPECT_EQ(name, R"(="var1",numchild="0")");

    std::string_view hyphenated = R"(thread-id="1")";
    EXPECT_EQ(takeVariableKey(hyphenated), VarField::ThreadId);

    std::string_view unknown = R"(frozen="1")"; // well formed, just not handled
    EXPECT_EQ(takeVariableKey(unknown), VarField::Unknown);
    EXPECT_EQ(unknown, R"(="1")");

    std::string_view prefix_of_key = R"(nam="x")";
    EXPECT_EQ(takeVariableKey(prefix_of_key), VarField::Unknown);

    std::string_view key_with_suffix = R"(names="x")";
    EXPECT_EQ(takeVariableKey(key_with_suffix), VarField::Unknown);

    std::string_view wrong_case = R"(Name="x")"; // keys are case sensitive
    EXPECT_EQ(takeVariableKey(wrong_case), VarField::Unknown);

    std::string_view no_eq_sign = "name";
    EXPECT_EQ(takeVariableKey(no_eq_sign), VarField::Invalid);
    EXPECT_EQ(no_eq_sign, "name"); // sv is not mutated when malformed

    std::string_view empty = {};
    EXPECT_EQ(takeVariableKey(empty), VarField::Invalid);
}

TEST(MiResult, parseStackListLocals) {
    std::string_view two_locals = R"([name="a",name="b"])";
    EXPECT_EQ(parseStackListLocals(two_locals), (std::vector<std::string>{"a", "b"}));
    EXPECT_EQ(two_locals, "]");

    std::string_view one_local = R"([name="counter"])";
    EXPECT_EQ(parseStackListLocals(one_local), (std::vector<std::string>{"counter"}));

    std::string_view empty_list = "[]";
    EXPECT_TRUE(parseStackListLocals(empty_list).empty());

    std::string_view empty = {};
    EXPECT_TRUE(parseStackListLocals(empty).empty());

    std::string_view no_bracket = R"(name="a",name="b")"; // leading '[' is optional
    EXPECT_EQ(parseStackListLocals(no_bracket), (std::vector<std::string>{"a", "b"}));

    std::string_view escaped = R"([name="a\"b"])";
    EXPECT_EQ(parseStackListLocals(escaped), (std::vector<std::string>{"a\"b"}));

    std::string_view unterminated = R"([name="a)";
    EXPECT_TRUE(parseStackListLocals(unterminated).empty());

    std::string_view malformed_first = R"([name="a\q",name="b"])"; // bad escape is skipped
    EXPECT_EQ(parseStackListLocals(malformed_first), (std::vector<std::string>{"b"}));

    std::string_view stops_at_other_key = R"([name="a",value="1",name="b"])";
    EXPECT_EQ(parseStackListLocals(stops_at_other_key), (std::vector<std::string>{"a"}));
}
*/
