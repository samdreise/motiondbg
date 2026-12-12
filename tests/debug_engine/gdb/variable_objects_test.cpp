#include <gtest/gtest.h>
#include <format>
#include <string>
#include <vector>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_objects.h"

using namespace dbg;

namespace {

// Helper
mi::Response make_response(std::string line) {
    return mi::Response{ mi::Record::from(std::move(line)).value() };
}

// Helper
VNode make_vnode(std::string line) {
    mi::Response response = make_response(std::move(line));
    return VNode::from(response.get()).value();
}

} // namespace


// VNode::from
TEST(VNode, BuiltFromVarCreateResponse) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="42",type="int",thread-id="1",has_more="0")");
    auto vnode = VNode::from(response.get());

    ASSERT_TRUE(vnode);
    EXPECT_EQ(vnode->name, "var1");
    EXPECT_EQ(vnode->value, "42");
    EXPECT_EQ(vnode->type, "int");
    EXPECT_EQ(vnode->numchild, 0u);
    EXPECT_EQ(vnode->parent, std::nullopt);
    EXPECT_TRUE(vnode->child_ids.empty());
}

TEST(VNode, BuiltFromChildTuple) {
    mi::Response response = make_response(R"(^done,numchild="1",children=[child={name="var1.x",exp="x",numchild="0",value="7",type="int"}],has_more="0")");
    auto child = VNode::from(response.find("children")->as_list()->at(0));

    ASSERT_TRUE(child);
    EXPECT_EQ(child->name, "var1.x");
    EXPECT_EQ(child->exp, "x");
    EXPECT_EQ(child->value, "7");
}

TEST(VNode, ValueIsUnescaped) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="\"hi\\n\"",type="const char *")");
    auto vnode = VNode::from(response.get());

    ASSERT_TRUE(vnode);
    EXPECT_EQ(vnode->value, "\"hi\\n\"");
}

TEST(VNode, MissingOptionalFieldsAreNullopt) {
    // ie a struct listed with --simple-values has no value
    mi::Response response = make_response(R"(^done,name="var1",numchild="2",type="Point")");
    auto vnode = VNode::from(response.get());

    ASSERT_TRUE(vnode);
    EXPECT_EQ(vnode->value, std::nullopt);
    EXPECT_EQ(vnode->exp, std::nullopt);
    EXPECT_EQ(vnode->numchild, 2u);
}

TEST(VNode, AccessSpecifierPseudoChildIsBuilt) {
    // public / private / protected have no type or value - from() must still build them so they can be spotted and skipped
    mi::Response response = make_response(R"(^done,numchild="1",children=[child={name="var1.public",exp="public",numchild="2"}],has_more="0")");
    auto child = VNode::from(response.find("children")->as_list()->at(0));

    ASSERT_TRUE(child);
    EXPECT_EQ(child->exp, "public");
    EXPECT_EQ(child->type, std::nullopt);
    EXPECT_EQ(child->value, std::nullopt);
}

TEST(VNode, FailsWithoutName) {
    mi::Response response = make_response(R"(^done,numchild="0",value="42")");
    auto vnode = VNode::from(response.get());

    ASSERT_FALSE(vnode);
    EXPECT_EQ(vnode.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(VNode, FailsWhenNotATuple) {
    mi::Response response = make_response(R"(^done,list=["a"])");
    auto vnode = VNode::from(*response.find("list"));

    ASSERT_FALSE(vnode);
    EXPECT_EQ(vnode.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(VNode, FailsOnNonNumericNumchild) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="12a")");
    auto vnode = VNode::from(response.get());

    ASSERT_FALSE(vnode);
    EXPECT_EQ(vnode.error().kind, ErrorKind::ReadBadField);
    EXPECT_EQ(vnode.error().context.size(), 1u); // from() added context on the way up
}

TEST(VNode, FailsWithoutNumchild) {
    mi::Response response = make_response(R"(^done,name="var1",value="42")");
    auto vnode = VNode::from(response.get());

    ASSERT_FALSE(vnode);
    EXPECT_EQ(vnode.error().kind, ErrorKind::UnexpectedValueField);
}

TEST(VNode, DynamicAndFrozenDefaultToFalseWhenMissing) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="42")");
    auto vnode = VNode::from(response.get());

    ASSERT_TRUE(vnode);
    EXPECT_FALSE(vnode->dynamic);
    EXPECT_FALSE(vnode->frozen);
    EXPECT_EQ(vnode->scope, Scope::InScope);
}

TEST(VNode, DynamicAndFrozenReadWhenPresent) {
    mi::Response response = make_response(R"(^done,numchild="1",children=[child={name="var1.v",exp="v",numchild="0",type="std::vector<int>",frozen="1",dynamic="1"}],has_more="1")");
    auto child = VNode::from(response.find("children")->as_list()->at(0));

    ASSERT_TRUE(child);
    EXPECT_TRUE(child->dynamic);
    EXPECT_TRUE(child->frozen);
}


// scope_from_string

TEST(Scope, ParsesEveryGdbValue) {
    EXPECT_EQ(scope_from_string("true"),    Scope::InScope);
    EXPECT_EQ(scope_from_string("false"),   Scope::OutOfScope);
    EXPECT_EQ(scope_from_string("invalid"), Scope::Invalid);
}

TEST(Scope, FailsOnUnknownValue) {
    auto unknown = scope_from_string("maybe");
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().kind, ErrorKind::UnexpectedValueField);
    EXPECT_FALSE(scope_from_string(""));
}


// VNodeTree
TEST(VNodeTree, AddRootThenChildrenLinksBothWays) {
    VNodeTree tree;
    auto root = tree.add(make_vnode(R"(^done,name="var1",numchild="2",type="Point")"));
    ASSERT_TRUE(root);

    auto x = tree.add(make_vnode(R"(^done,name="var1.x",exp="x",numchild="0",value="7",type="int")"), *root);
    auto y = tree.add(make_vnode(R"(^done,name="var1.y",exp="y",numchild="0",value="9",type="int")"), *root);
    ASSERT_TRUE(x);
    ASSERT_TRUE(y);

    EXPECT_EQ((*tree.get(*root))->child_ids, (std::vector{ *x, *y }));
    EXPECT_EQ((*tree.get(*x))->parent, *root);
    EXPECT_EQ((*tree.get(*root))->parent, std::nullopt);
    EXPECT_EQ(tree.size(), 3u);
}

TEST(VNodeTree, ChildrenStillCorrectAfterVectorGrows) {
    VNodeTree tree;
    auto root = tree.add(make_vnode(R"(^done,name="var1",numchild="1")"));
    ASSERT_TRUE(root);
    ASSERT_TRUE(tree.add(make_vnode(R"(^done,name="var1.x",exp="x",numchild="0",value="7")"), *root));

    for (int i = 0; i < 100; i++) { // force nodes_ to reallocate a few times
        ASSERT_TRUE(tree.add(make_vnode(std::format(R"(^done,name="pad{}",numchild="0")", i))));
    }

    auto children = tree.get_children(*root);
    ASSERT_TRUE(children);
    ASSERT_EQ(children->size(), 1u);
    EXPECT_EQ((*children)[0]->name, "var1.x");
    EXPECT_EQ((*children)[0]->value, "7");
}

TEST(VNodeTree, FindByName) {
    VNodeTree tree;
    auto id = tree.add(make_vnode(R"(^done,name="var1",numchild="0",value="42")"));
    ASSERT_TRUE(id);

    auto by_id = tree.find_id("var1");
    ASSERT_TRUE(by_id);
    EXPECT_EQ(*by_id, *id);

    auto node = tree.find("var1");
    ASSERT_TRUE(node);
    EXPECT_EQ((*node)->value, "42");

    auto missing = tree.find("nope");
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().kind, ErrorKind::VNodeLookupFailed);
}

TEST(VNodeTree, DuplicateNameFails) {
    VNodeTree tree;
    ASSERT_TRUE(tree.add(make_vnode(R"(^done,name="var1",numchild="0")")));

    auto dup = tree.add(make_vnode(R"(^done,name="var1",numchild="0")"));
    ASSERT_FALSE(dup);
    EXPECT_EQ(dup.error().kind, ErrorKind::VNodeAlreadyExists);
    EXPECT_EQ(tree.size(), 1u); // nothing half added
}

TEST(VNodeTree, MissingParentFailsAndAddsNothing) {
    VNodeTree tree;
    auto orphan = tree.add(make_vnode(R"(^done,name="lost",numchild="0")"), NodeID{ 99 });

    ASSERT_FALSE(orphan);
    EXPECT_EQ(orphan.error().kind, ErrorKind::VNodeLookupFailed);
    EXPECT_EQ(tree.size(), 0u);
    EXPECT_FALSE(tree.find("lost"));
}

TEST(VNodeTree, GetOutOfRangeFails) {
    VNodeTree tree;

    auto node = tree.get(NodeID{ 0 });
    ASSERT_FALSE(node);
    EXPECT_EQ(node.error().kind, ErrorKind::VNodeLookupFailed);

    EXPECT_FALSE(tree.get_children(NodeID{ 0 }));
}

TEST(VNodeTree, ClearEmptiesTree) {
    VNodeTree tree;
    ASSERT_TRUE(tree.add(make_vnode(R"(^done,name="var1",numchild="0")")));

    tree.clear();
    EXPECT_EQ(tree.size(), 0u);
    EXPECT_FALSE(tree.find("var1"));
    EXPECT_TRUE(tree.add(make_vnode(R"(^done,name="var1",numchild="0")"))); // name is free again
}