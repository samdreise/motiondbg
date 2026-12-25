
#include <gtest/gtest.h>
#include <format>
#include <string>
#include "mdbg/mi/parser.h"
#include "mdbg/state/variable.h"
#include "mdbg/format/error/error.h"
#include "support/helpers.h"



using namespace mdbg;


// VNode::from
TEST(VNode, BuiltFromVarCreateResponse) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="42",type="int",thread-id="1",has_more="0")");
    auto vnode = VNode::from(response.get());

    ASSERT_TRUE(vnode);
    EXPECT_EQ(vnode->gdb_name, "var1");
    EXPECT_EQ(vnode->value, "42");
    EXPECT_EQ(vnode->type, "int");
    EXPECT_EQ(vnode->numchild, 0u);
    EXPECT_FALSE(vnode->parent);
}

TEST(VNode, BuiltFromChildTuple) {
    mi::Response response = make_response(R"(^done,numchild="1",children=[child={name="var1.x",exp="x",numchild="0",value="7",type="int"}],has_more="0")");
    auto child = VNode::from(response.find("children")->as_list()->at(0));

    ASSERT_TRUE(child);
    EXPECT_EQ(child->gdb_name, "var1.x");
    EXPECT_EQ(child->display_exp, "x");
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
    EXPECT_EQ(vnode->display_exp, std::nullopt);
    EXPECT_EQ(vnode->numchild, 2u);
}

TEST(VNode, AccessSpecifierPseudoChildIsBuilt) {
    // public / private / protected have no type or value - from() must still build them so they can be spotted and skipped
    mi::Response response = make_response(R"(^done,numchild="1",children=[child={name="var1.public",exp="public",numchild="2"}],has_more="0")");
    auto child = VNode::from(response.find("children")->as_list()->at(0));

    ASSERT_TRUE(child);
    EXPECT_EQ(child->display_exp, "public");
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

TEST(VNode, CreateValidDynamicVNode) {
    mi::Response response = make_response(R"(^done,name="var1",numchild="0",value="std::vector of length 0, capacity 0",type="std::vector<std::vector<int, std::allocator<int> >, std::allocator<std::vector<int, std::allocator<int> > > >",thread-id="1",displayhint="array",dynamic="1",has_more="1")");
    auto result = VNode::from(response.get());

    ASSERT_TRUE(result);

    VNode vnode = std::move(*result);
    EXPECT_EQ(vnode.gdb_name, "var1");
    EXPECT_EQ(vnode.value, "std::vector of length 0, capacity 0");
    EXPECT_EQ(vnode.type, "std::vector<std::vector<int, std::allocator<int> >, std::allocator<std::vector<int, std::allocator<int> > > >");

    ASSERT_TRUE(vnode.dynamic);
    ASSERT_TRUE(vnode.has_more);
}


// NodeRegistry
TEST(NodeRegistry, CreatesRootAndChildren) {
    NodeRegistry nodes;
    auto root  = nodes.create_root(make_vnode("var1"), "point");
    auto child = nodes.create_child("var1", make_vnode("var1.public.x"));

    ASSERT_TRUE(root);
    ASSERT_TRUE(child);
    EXPECT_TRUE((*root)->root);
    EXPECT_EQ((*root)->display_exp, "point");
    EXPECT_FALSE((*child)->root);
    EXPECT_EQ((*child)->parent, *root);
    ASSERT_EQ((*root)->children.size(), 1u);
    EXPECT_EQ((*root)->children[0], *child);
}

TEST(NodeRegistry, PointersStayValidAsItGrows) {
    NodeRegistry nodes;
    auto root = nodes.create_root(make_vnode("var1"), "a");
    ASSERT_TRUE(root);

    for (int i = 0; i < 1000; i++) ASSERT_TRUE(nodes.create_root(make_vnode(std::format("pad{}", i)), "pad"));

    EXPECT_EQ(nodes.find("var1"), *root);
}

TEST(NodeRegistry, DuplicateNameFailsAndAddsNothing) {
    NodeRegistry nodes;
    ASSERT_TRUE(nodes.create_root(make_vnode("var1"), "a"));
    ASSERT_TRUE(nodes.create_child("var1", make_vnode("var1.x")));

    auto duplicate = nodes.create_child("var1", make_vnode("var1.x"));
    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().kind, ErrorKind::VNodeAlreadyExists);
    EXPECT_EQ(nodes.find("var1")->children.size(), 1u);
}

TEST(NodeRegistry, MissingParentFailsAndAddsNothing) {
    NodeRegistry nodes;
    auto orphan = nodes.create_child("var1", make_vnode("var1.x"));

    ASSERT_FALSE(orphan);
    EXPECT_EQ(orphan.error().kind, ErrorKind::VNodeLookupFailed);
    EXPECT_EQ(nodes.find("var1.x"), nullptr);
}

TEST(NodeRegistry, EraseRemovesDescendantsAndUnlinksFromParent) {
    NodeRegistry nodes;
    ASSERT_TRUE(nodes.create_root(make_vnode("var1"), "a"));
    ASSERT_TRUE(nodes.create_child("var1", make_vnode("var1.x")));
    ASSERT_TRUE(nodes.create_child("var1.x", make_vnode("var1.x.y")));
    ASSERT_TRUE(nodes.create_child("var1", make_vnode("var1.z")));

    ASSERT_TRUE(nodes.erase("var1.x"));
    EXPECT_EQ(nodes.find("var1.x"), nullptr);
    EXPECT_EQ(nodes.find("var1.x.y"), nullptr);
    ASSERT_EQ(nodes.find("var1")->children.size(), 1u);
    EXPECT_EQ(nodes.find("var1")->children[0], nodes.find("var1.z"));

    auto again = nodes.erase("var1.x");
    ASSERT_FALSE(again);
    EXPECT_EQ(again.error().kind, ErrorKind::VNodeLookupFailed);
}


// ScopedVSymbols
TEST(ScopedVSymbols, LinksSymbolToItsRoot) {
    NodeRegistry nodes;
    ScopedVSymbols vsymbols{ nodes };
    ASSERT_TRUE(vsymbols.add(make_vsymbol("a")));

    auto before = vsymbols.get("a");
    ASSERT_TRUE(before);
    EXPECT_EQ(before->second, nullptr); // gdb has not replied yet

    ASSERT_TRUE(vsymbols.create_root("a", make_vnode("var1")));

    auto after = vsymbols.get("a");
    ASSERT_TRUE(after);
    EXPECT_EQ(after->first->gdb_name, "var1");
    EXPECT_EQ(after->second, nodes.find("var1"));

    EXPECT_FALSE(vsymbols.create_root("a", make_vnode("var2"))); // already has a root
    EXPECT_EQ(nodes.find("var2"), nullptr);
}

TEST(ScopedVSymbols, UnknownAndDuplicateSymbolsFail) {
    NodeRegistry nodes;
    ScopedVSymbols vsymbols{ nodes };
    ASSERT_TRUE(vsymbols.add(make_vsymbol("a")));

    auto duplicate = vsymbols.add(make_vsymbol("a"));
    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().kind, ErrorKind::VSymbolAlreadyExists);

    auto unknown = vsymbols.get("b");
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().kind, ErrorKind::VSymbolLookupFailed);
}

TEST(ScopedVSymbols, DeleteOnlyRemovesItsOwnNodes) {
    NodeRegistry nodes;
    ScopedVSymbols inner{ nodes };
    ScopedVSymbols outer{ nodes };
    ASSERT_TRUE(inner.add(make_vsymbol("num")));
    ASSERT_TRUE(outer.add(make_vsymbol("num"))); // shadowed
    ASSERT_TRUE(inner.create_root("num", make_vnode("var1")));
    ASSERT_TRUE(outer.create_root("num", make_vnode("var2")));
    ASSERT_TRUE(nodes.create_child("var1", make_vnode("var1.x")));

    ASSERT_TRUE(inner.delete_vnodes());
    EXPECT_EQ(nodes.find("var1"), nullptr);
    EXPECT_EQ(nodes.find("var1.x"), nullptr);
    EXPECT_TRUE(nodes.find("var2"));

    EXPECT_TRUE(inner.delete_vnodes()); // nothing left, not an error
}
