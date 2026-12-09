#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"

using namespace dbg;

namespace {

std::vector<Keynum> keynums_in_order(const VNode& node) {
    std::vector<Keynum> keynums;
    for (const KeynumValue& kv : node.data) keynums.push_back(kv.keynum);
    return keynums;
}

} // namespace


TEST(Keynum, StringToKeynum) {
    EXPECT_EQ(string_view_to_keynum("name"),             Keynum::Name);
    EXPECT_EQ(string_view_to_keynum("thread-id"),        Keynum::ThreadId);
    EXPECT_EQ(string_view_to_keynum("new_num_children"), Keynum::NewNumChildren);
    EXPECT_EQ(string_view_to_keynum("format"),           Keynum::Format);
}

TEST(Keynum, UnknownStringsGiveNullopt) {
    EXPECT_EQ(string_view_to_keynum(""),          std::nullopt);
    EXPECT_EQ(string_view_to_keynum("nam"),       std::nullopt); // prefix of a key
    EXPECT_EQ(string_view_to_keynum("names"),     std::nullopt); // key with a suffix
    EXPECT_EQ(string_view_to_keynum("Name"),      std::nullopt); // keys are case sensitive
    EXPECT_EQ(string_view_to_keynum("thread_id"), std::nullopt); // gdb uses a hyphen here
}

TEST(Keynum, EveryKeynumRoundTrips) {
    for (size_t i = 0; i <= static_cast<size_t>(Keynum::Format); i++) {
        const Keynum keynum = static_cast<Keynum>(i);
        EXPECT_EQ(string_view_to_keynum(keynum_to_string(keynum)), keynum) << "keynum index: " << i;
    }
}


TEST(VNode, BuiltFromVarCreateResponse) {
    mi::Response response{ mi::Record{ R"(^done,name="var1",numchild="0",value="42",type="int",thread-id="1",has_more="0")" } };
    VNode node{ response.get() };

    EXPECT_EQ(node.name(), "var1");
    EXPECT_EQ(node.find(Keynum::Value), "42");
    EXPECT_EQ(node.find(Keynum::Type), "int");
    EXPECT_EQ(node.find(Keynum::ThreadId), "1");
    EXPECT_EQ(node.data.size(), 6u);
    EXPECT_TRUE(node.children.empty());
}

TEST(VNode, BuiltFromChildTuple) {
    mi::Response response{ mi::Record{ R"(^done,numchild="1",children=[child={name="var1.x",exp="x",numchild="0",value="7",type="int"}],has_more="0")" } };
    VNode child{ response.find("children")->as_list()->at(0) };

    EXPECT_EQ(child.name(), "var1.x");
    EXPECT_EQ(child.find(Keynum::Exp), "x");
    EXPECT_EQ(child.find(Keynum::Value), "7");
}

TEST(VNode, FindMissingKeyGivesNullopt) {
    mi::Response response{ mi::Record{ R"(^done,name="var1",numchild="0")" } };
    VNode node{ response.get() };

    EXPECT_EQ(node.find(Keynum::Value), std::nullopt);
    EXPECT_EQ(node.find(Keynum::DisplayHint), std::nullopt);
}

TEST(VNode, HasChildrenReadsNumchild) {
    mi::Response no_children{ mi::Record{ R"(^done,name="a",numchild="0")" } };
    mi::Response three_children{ mi::Record{ R"(^done,name="b",numchild="3")" } };
    mi::Response no_numchild{ mi::Record{ R"(^done,name="c")" } };

    EXPECT_FALSE(VNode{ no_children.get() }.has_children());
    EXPECT_TRUE(VNode{ three_children.get() }.has_children());
    EXPECT_FALSE(VNode{ no_numchild.get() }.has_children());
}

TEST(VNode, SetOverwritesExistingValue) {
    mi::Response response{ mi::Record{ R"(^done,name="var1",numchild="0",value="1")" } };
    VNode node{ response.get() };

    std::string new_value = "2";
    node.set(Keynum::Value, new_value);

    EXPECT_EQ(node.find(Keynum::Value), "2");
    EXPECT_EQ(node.data.size(), 3u); // replaced, not added
}

TEST(VNode, SetInsertsInKeynumOrder) {
    mi::Response response{ mi::Record{ R"(^done,name="var1.0",numchild="0",value="5")" } };
    VNode node{ response.get() };

    std::string exp = "0";
    node.set(Keynum::Exp, exp); // Exp belongs between Name and NumChild

    EXPECT_EQ(node.find(Keynum::Exp), "0");
    EXPECT_EQ(keynums_in_order(node), (std::vector{ Keynum::Name, Keynum::Exp, Keynum::NumChild, Keynum::Value }));
}

TEST(VNode, SetAppendsWhenKeynumIsLast) {
    mi::Response response{ mi::Record{ R"(^done,name="var1",numchild="0")" } };
    VNode node{ response.get() };

    std::string format = "hexadecimal";
    node.set(Keynum::Format, format);

    EXPECT_EQ(node.find(Keynum::Format), "hexadecimal");
    EXPECT_EQ(keynums_in_order(node), (std::vector{ Keynum::Name, Keynum::NumChild, Keynum::Format }));
}