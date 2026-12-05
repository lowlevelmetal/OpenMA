// The tree of Moe entities: MoeTreeNode's link edits and the two traversals
// (MA 0x00070b60 Unlink, 0x00070bc0 AttachTo, 0x00070c20, 0x00070c90,
// 0x0006d560 TraversePreOrder, 0x0006d5d0 TraversePostOrder).
#include "MoeTestSupport.h"

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

class MoeTree : public ::testing::Test {
protected:
    void SetUp() override { test::registerMoeRuntime(); }

    MoeEntity* make(const char* name) {
        MoeEntity* e = lib.createEntity(classId("MoeEntity"));
        e->setDescription(name);
        return e;
    }

    static std::string children(const MoeEntity* e) {
        std::string out;
        for (MoeEntity* c = e->child(); c; c = c->sibling())
            out += c->description();
        return out;
    }

    MoeEntityLibrary lib;
};

// AttachTo prepends unless asked to append; a node with a parent is unlinked
// first.
TEST_F(MoeTree, AttachToPrependsOrAppends) {
    MoeEntity* root = make("R");
    MoeEntity* a = make("a");
    MoeEntity* b = make("b");
    MoeEntity* c = make("c");
    a->attachTo(root, false);
    b->attachTo(root, false);
    EXPECT_EQ(children(root), "ba");
    c->attachTo(root, true);
    EXPECT_EQ(children(root), "bac");
    EXPECT_EQ(c->parent(), root);
    // Moving a to the front of another parent unlinks it from root.
    MoeEntity* other = make("O");
    a->attachTo(other, false);
    EXPECT_EQ(children(root), "bc");
    EXPECT_EQ(children(other), "a");
    EXPECT_EQ(a->sibling(), nullptr);
}

// Unlink of the first, a middle and the last child.
TEST_F(MoeTree, UnlinkFirstMiddleLast) {
    MoeEntity* root = make("R");
    MoeEntity* n[4];
    const char* names[] = {"a", "b", "c", "d"};
    for (int i = 0; i < 4; ++i) {
        n[i] = make(names[i]);
        n[i]->attachTo(root, true);
    }
    n[1]->unlink();
    EXPECT_EQ(children(root), "acd");
    EXPECT_EQ(n[1]->parent(), nullptr);
    EXPECT_EQ(n[1]->sibling(), nullptr);
    n[0]->unlink();
    EXPECT_EQ(children(root), "cd");
    n[3]->unlink();
    EXPECT_EQ(children(root), "c");
    n[2]->unlink();
    EXPECT_EQ(root->child(), nullptr);
}

// Detach moves the children to the parent's end, in order, then unlinks.
TEST_F(MoeTree, DetachHandsChildrenToParent) {
    MoeEntity* root = make("R");
    MoeEntity* x = make("x");
    MoeEntity* y = make("y");
    x->attachTo(root, true);
    y->attachTo(root, true);
    MoeEntity* p = make("p");
    MoeEntity* q = make("q");
    p->attachTo(x, true);
    q->attachTo(x, true);
    x->detach();
    EXPECT_EQ(children(root), "ypq");
    EXPECT_EQ(p->parent(), root);
    EXPECT_EQ(x->child(), nullptr);
    EXPECT_EQ(x->parent(), nullptr);
    // Without a parent nothing happens.
    MoeEntity* lone = make("l");
    MoeEntity* kid = make("k");
    kid->attachTo(lone, false);
    lone->detach();
    EXPECT_EQ(children(lone), "k");
}

// Pre-order: the callback before the filter, a pruned node is visited, a
// false callback stops everything; the next sibling is read before the
// visit, so a node unlinked by its own visit does not end the walk.
TEST_F(MoeTree, PreOrderOrderPruneAndAbort) {
    MoeEntity* root = make("R");
    MoeEntity* a = make("a");
    MoeEntity* b = make("b");
    MoeEntity* a1 = make("1");
    MoeEntity* a2 = make("2");
    a->attachTo(root, true);
    b->attachTo(root, true);
    a1->attachTo(a, true);
    a2->attachTo(a, true);

    std::string seen;
    traversePreOrder(*root, [&](MoeEntity& e) {
        seen += e.description();
        return true;
    });
    EXPECT_EQ(seen, "Ra12b");

    seen.clear();
    traversePreOrder(
        *root,
        [&](MoeEntity& e) {
            seen += e.description();
            return true;
        },
        [&](MoeEntity& e) { return &e != a; });
    EXPECT_EQ(seen, "Rab") << "a is visited, its children are not";

    seen.clear();
    EXPECT_FALSE(traversePreOrder(*root, [&](MoeEntity& e) {
        seen += e.description();
        return &e != a1;
    }));
    EXPECT_EQ(seen, "Ra1");

    // A null function pointer is "no filter".
    bool (*none)(MoeEntity&) = nullptr;
    seen.clear();
    traversePreOrder(
        *root,
        [&](MoeEntity& e) {
            seen += e.description();
            return true;
        },
        none);
    EXPECT_EQ(seen, "Ra12b");

    // a unlinks itself during its visit: b, read before, is still visited.
    seen.clear();
    traversePreOrder(*root, [&](MoeEntity& e) {
        seen += e.description();
        if (&e == a)
            a->unlink();
        return true;
    });
    EXPECT_EQ(seen, "Ra12b");
    EXPECT_EQ(children(root), "b");
}

// Post-order: filter first, then the children, then the node.
TEST_F(MoeTree, PostOrderOrder) {
    MoeEntity* root = make("R");
    MoeEntity* a = make("a");
    MoeEntity* b = make("b");
    MoeEntity* a1 = make("1");
    a->attachTo(root, true);
    b->attachTo(root, true);
    a1->attachTo(a, true);
    std::string seen;
    traversePostOrder(*root, [&](MoeEntity& e) {
        seen += e.description();
        return true;
    });
    EXPECT_EQ(seen, "1abR");
    seen.clear();
    traversePostOrder(
        *root,
        [&](MoeEntity& e) {
            seen += e.description();
            return true;
        },
        [&](MoeEntity& e) { return &e != a; });
    EXPECT_EQ(seen, "abR");
    EXPECT_EQ(root->countTree(), 4);
    EXPECT_EQ(a->countDescendants(), 1);
}

// The class lookups among children and siblings (MA 0x0006d6f0, 0x0006d760,
// 0x0006d7d0, 0x0006bd70, 0x0006bdf0).
TEST_F(MoeTree, ChildAndSiblingLookups) {
    MoeEntity* root = make("R");
    MoeEntity* e1 = make("e1");
    MoeEntity* set = lib.createEntity(classId("MoeEntitySet"));
    MoeEntity* e2 = make("e2");
    MoeEntity* group = lib.createEntity(classId("MoeGroupSet"));
    for (MoeEntity* e : {e1, set, e2, group})
        e->attachTo(root, true);
    const std::uint32_t moeEntity = classId("MoeEntity");
    const std::uint32_t entitySet = classId("MoeEntitySet");
    EXPECT_EQ(root->findChildOfClass(entitySet), set);
    EXPECT_EQ(root->findChildOfClass(moeEntity), e1) << "every class is kind of MoeEntity";
    EXPECT_EQ(root->findChildExactly(moeEntity), e1);
    EXPECT_EQ(root->findChildExactly(classId("MoeGroupSet")), group);
    EXPECT_EQ(root->findChildByClassName("moegroupset"), group);
    EXPECT_EQ(e1->findNextSiblingOfClass(moeEntity), set) << "starts at the next sibling";
    EXPECT_EQ(set->findNextSiblingOfClass(entitySet), nullptr);
    EXPECT_EQ(group->findPrevSiblingOfClass(moeEntity), e2) << "the last one before";
    EXPECT_EQ(group->findPrevSiblingOfClass(entitySet), set);
    EXPECT_EQ(e1->findPrevSiblingOfClass(moeEntity), nullptr) << "the first child has none";
    EXPECT_EQ(root->findPrevSiblingOfClass(moeEntity), nullptr) << "no parent";
    EXPECT_TRUE(set->isKindOf(moeEntity));
    EXPECT_FALSE(set->isExactly(moeEntity));
    EXPECT_STREQ(set->typeName(), "Entity Set");
    EXPECT_STREQ(group->typeName(), "MoeGroupSet");
}

} // namespace
