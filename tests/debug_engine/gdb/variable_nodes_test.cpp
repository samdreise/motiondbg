
#include <gtest/gtest.h>
#include <format>
#include <string>
#include <vector>
#include "debug_engine/gdb/mi_records.h"
#include "debug_engine/gdb/mi_record_parser.h"
#include "debug_engine/gdb/variable_nodes.h"
#include "shared/error.h"

using namespace mdbg;

namespace {

// Helpers


mi::Response make_response(std::string line) {
    return mi::Response{ mi::Record::from(std::move(line)).value() };
}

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
    EXPECT_FALSE(vnode->parent);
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

TEST(VNode, FailsWhenMissingKeyFields) {
    
    mi::Response r1 = make_response(R"(^done,numchild="0",value="42")");
    auto no_name = VNode::from(r1.get());

    ASSERT_FALSE(no_name);
    EXPECT_EQ(no_name.error().kind, ErrorKind::UnexpectedValueField);

    // ######################################################################

    mi::Response r2 = make_response(R"(^done,name="var1",value="42")");

    auto no_numchild = VNode::from(r2.get());

    ASSERT_FALSE(no_numchild);
    EXPECT_EQ(no_numchild.error().kind, ErrorKind::UnexpectedValueField);

    // ######################################################################

    mi::Response r3 = make_response(R"(^done,list=["a"])");
    auto malformed = VNode::from(*r3.find("list"));

    ASSERT_FALSE(malformed);
    EXPECT_EQ(malformed.error().kind, ErrorKind::UnexpectedValueField);
}


TEST(VNode, FailsOnBadNumchild) {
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

TEST(VNode, DynamicAndFrozenAreOptional) {

    mi::Response r1 = make_response(R"(^done,numchild="1",children=[child={name="var1.v",exp="v",numchild="0",type="std::vector<int>",frozen="1",dynamic="1"}],has_more="1")");
    auto present = VNode::from(r1.find("children")->as_list()->at(0));

    ASSERT_TRUE(present);
    EXPECT_TRUE(present->dynamic);
    EXPECT_TRUE(present->frozen);

    // ###################################################################################
    
    mi::Response r2 = make_response(R"(^done,name="var1",numchild="0",value="42")");
    auto gone = VNode::from(r2.get());

    ASSERT_TRUE(gone);
    EXPECT_FALSE(gone->dynamic);
    EXPECT_FALSE(gone->frozen);

}


// scope_from_string

TEST(Scope, ParsesEveryGdbValue) {
    EXPECT_EQ(scope_from_string("true"),    Scope::InScope);
    EXPECT_EQ(scope_from_string("false"),   Scope::OutOfScope);
    EXPECT_EQ(scope_from_string("invalid"), Scope::Invalid);

    auto unknown = scope_from_string("bad");

    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().kind, ErrorKind::UnexpectedValueField);
    EXPECT_FALSE(scope_from_string(""));

}



TEST(VNode, CreateValidDynamicVNode) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="std::vector of length 0, capacity 0",type="std::vector<std::vector<int, std::allocator<int> >, std::allocator<std::vector<int, std::allocator<int> > > >",thread-id="1",displayhint="array",dynamic="1",has_more="1")");
    auto result = VNode::from(response.get());

    ASSERT_TRUE(result);

    VNode vnode = std::move(*result);
    EXPECT_EQ(vnode.name, "var1");
    EXPECT_EQ(vnode.value, "std::vector of length 0, capacity 0");
    EXPECT_EQ(vnode.type, "std::vector<std::vector<int, std::allocator<int> >, std::allocator<std::vector<int, std::allocator<int> > > >");

    EXPECT_EQ(vnode.scope, Scope::InScope);
    EXPECT_FALSE(vnode.root);
    ASSERT_TRUE(vnode.dynamic);
    ASSERT_TRUE(vnode.has_more);
}



TEST(NodeTree, AddRootAndChildren) {

    mi::Response response = make_response(R"(^done,name="var1",numchild="1",value="{...}",type="point",thread-id="1",has_more="0")");
    NodeTree tree;
    auto result = tree.add_root(response.get());

    ASSERT_TRUE(result);

    auto find = tree.get("var1");

    ASSERT_TRUE(find);

    VNode& var1 = **find;
    EXPECT_TRUE(var1.root);
    EXPECT_EQ(var1.parent, nullptr);
    EXPECT_EQ(var1.name, "var1");
    EXPECT_EQ(var1.exp, "var1");
    EXPECT_EQ(var1.numchild, 1lu);
    EXPECT_EQ(var1.value, "{...}");
    EXPECT_EQ(var1.type, "point");
    ASSERT_FALSE(var1.has_more);

    mi::Response listed_children = make_response(R"(^done,numchild="2",children=[child={name="var1.public.x",exp="x",numchild="0",value="73728",type="int",thread-id="1"},child={name="var1.public.y",exp="y",numchild="0",value="0",type="int",thread-id="1"}],has_more="0")");
    auto x = (*listed_children.get().find("children")).as_list()->at(0);
    auto y = (*listed_children.get().find("children")).as_list()->at(1);

    auto added_x = tree.add_child(&var1, x);
    auto added_y = tree.add_child(&var1, y);

    EXPECT_TRUE(added_x);
    EXPECT_TRUE(added_y);

    auto& var1x = *var1.children[0];
    auto& var1y = *var1.children[1];

    auto var1x_from_tree = tree.get("var1.public.x");
    auto var1y_from_tree = tree.get("var1.public.y");

    EXPECT_TRUE(var1x_from_tree);
    EXPECT_TRUE(var1y_from_tree);

    EXPECT_EQ(*var1x_from_tree, var1.children[0]);
    EXPECT_EQ(*var1y_from_tree, var1.children[1]);

    EXPECT_EQ(var1x.name, "var1.public.x");
    EXPECT_EQ(var1x.exp, "x");
    EXPECT_EQ(var1x.numchild, 0lu);
    EXPECT_EQ(var1x.value, "73728");
    EXPECT_EQ(var1x.type, "int");


    EXPECT_EQ(var1y.name, "var1.public.y");
    EXPECT_EQ(var1y.exp, "y");
    EXPECT_EQ(var1y.numchild, 0lu);
    EXPECT_EQ(var1y.value, "0");
    EXPECT_EQ(var1y.type, "int");
}

TEST(NodeTree, AddArg) {
    mi::Response response = make_response(R"(^done,name="argc",arg="1",numchild="0",value="1",type="int")");
    NodeTree tree;

    auto result = tree.add_arg(response.get());
    ASSERT_TRUE(result);

    auto find = tree.get("argc");
    ASSERT_TRUE(find);

    VNode& argc = **find;
    EXPECT_TRUE(argc.arg);
    EXPECT_EQ(argc.parent, nullptr);
    EXPECT_EQ(argc.name, "argc");
    EXPECT_EQ(argc.exp, "argc");
    EXPECT_EQ(argc.value, "1");
    EXPECT_EQ(argc.type, "int");
    EXPECT_EQ(argc.numchild, 0lu);
}

TEST(NodeTree, AddDuplicateArgFails) {
    mi::Response first = make_response(R"(^done,name="argc",arg="1",numchild="0",value="1",type="int")");
    mi::Response duplicate = make_response(R"(^done,name="argc",arg="1",numchild="0",value="99",type="int")");
    NodeTree tree;

    ASSERT_TRUE(tree.add_arg(first.get()));

    auto result = tree.add_arg(duplicate.get());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().kind, ErrorKind::VNodeAlreadyExists);

    auto find = tree.get("argc");
    ASSERT_TRUE(find);
    EXPECT_EQ((*find)->value, "1");
}




/*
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
*/
