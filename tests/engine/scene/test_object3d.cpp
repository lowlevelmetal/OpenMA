// Unit E08: Object3D, the scene's mesh node (docs/parity/E08-scene-rendering.md).
// Its meshes are unit E04's, made here without a mesh manager or vertex
// data (an empty box); its materials and shaders are other units' (E05,
// E10) and pending. Each test names the original function whose rule it
// checks.
#include "RenderTestNodes.h"
#include "core/Math.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNodeFactory.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Frustum.h"
#include "fmt/IniFile.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// A mesh with a reference the test keeps (so that the node's releases
// never delete it while the test still compares its address).
mgMesh* testMesh() {
    auto* mesh = new IndexedTriangleListMesh(nullptr);
    mesh->addRef();
    return mesh;
}

// The engine's INI files end their lines with CR LF (IniFile::Parse splits
// on CR); the parser keeps a copy.
void parseInto(fmt::IniFile& ini, std::string_view lines) {
    std::string text;
    for (const char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    ini.parse(std::string_view(text));
}

} // namespace

// MA 0x00054eb0 Object3D::Object3D, slot 10 MA 0x0020e410 (GetInterface)
TEST(Object3D, ConstructorDefaultsAndTheRenderItemInterface) {
    auto* object = new Object3D(nullptr);
    EXPECT_EQ(object->type(), SceneNodeType::Object3D);
    EXPECT_EQ(object->shadowType(), Object3D::kShadowProjected);
    EXPECT_EQ(object->shadowMesh(), nullptr);
    EXPECT_FALSE(object->isQuad());
    EXPECT_TRUE(object->meshes().empty());
    EXPECT_EQ(object->flags(), kInitial);
    void* item = nullptr;
    ASSERT_TRUE(object->getInterface(1, &item));
    EXPECT_EQ(static_cast<RenderItem*>(item), static_cast<RenderItem*>(object));
    EXPECT_FALSE(object->getInterface(3, &item));
    EXPECT_TRUE(object->prepare(Frustum{}, Vec3{}));
    // Nothing to draw a shadow volume with.
    EXPECT_FALSE(object->renderShadowVolume(Vec3{0, -1, 0}, false, false));
    object->destroyTree();
}

// MA 0x00055450 Object3D::AddMesh, MA 0x00054bf0 (RemoveMesh), MA 0x00054310
// Object3D::GetMesh, MA 0x000548d0 Object3D::ComputeBoundsFromMeshes: the
// volume follows the meshes (a box) unless one was set explicitly.
TEST(Object3D, MeshesAndTheirBoundingBox) {
    auto* object = new Object3D(nullptr);
    mgMesh* first = testMesh();
    mgMesh* second = testMesh();
    ASSERT_TRUE(object->addMesh(first, true));
    ASSERT_TRUE(object->addMesh(second, false));
    EXPECT_EQ(object->meshes().size(), 2u);
    EXPECT_EQ(object->mesh(0), first);
    EXPECT_EQ(object->mesh(1), second);
    EXPECT_EQ(object->mesh(2), nullptr);
    // The box around the meshes (without vertex data their bounds stay zero) as the volume.
    ASSERT_NE(object->volume(), nullptr);
    EXPECT_EQ(object->volume()->kind(), VolumeKind::Obb);
    EXPECT_EQ(object->flags() & (kNoVolume | kVolumeSet), 0u);
    const Obb& box = static_cast<const OBBVolume*>(object->volume())->local();
    EXPECT_EQ(box.center, (Vec3{0, 0, 0}));
    EXPECT_EQ(box.extent, (Vec3{0, 0, 0}));
    EXPECT_EQ(box.axis[0], (Vec3{1, 0, 0}));
    EXPECT_EQ(box.axis[2], (Vec3{0, 0, 1}));
    EXPECT_TRUE(object->removeMesh(first, true));
    EXPECT_FALSE(object->removeMesh(first, true));
    EXPECT_EQ(object->meshes().size(), 1u);
    // An explicit volume (bit 11) stays.
    object->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{1, 2, 3}, 4.0f}), false);
    ASSERT_NE(object->flags() & kVolumeSet, 0u);
    object->addMesh(testMesh(), true);
    EXPECT_EQ(object->volume()->kind(), VolumeKind::Sphere);
    // ClearBoundingVolume makes the box again.
    object->clearBoundingVolume();
    ASSERT_NE(object->volume(), nullptr);
    EXPECT_EQ(object->volume()->kind(), VolumeKind::Obb);
    object->destroyTree();
}

// MA 0x00054ce0 Object3D::PostLoad: a node without a volume gets the box.
TEST(Object3D, PostLoadGivesAVolumeToANodeWithoutOne) {
    auto* object = new Object3D(nullptr);
    ASSERT_NE(object->flags() & kNoVolume, 0u);
    EXPECT_TRUE(object->postLoad());
    ASSERT_NE(object->volume(), nullptr);
    EXPECT_EQ(object->flags() & (kNoVolume | kVolumeSet), 0u);
    object->destroyTree();
}

// MA 0x00053e20 Object3D::SetShadowType (kept, then passed to the children),
// MA 0x0004c460 on an Object3D child.
TEST(Object3D, ShadowTypeReachesTheChildren) {
    auto* parent = new Object3D(nullptr);
    auto* child = new Object3D(nullptr);
    parent->addChild(child);
    EXPECT_TRUE(parent->setShadowType(Object3D::kShadowVolume));
    EXPECT_EQ(parent->shadowType(), Object3D::kShadowVolume);
    EXPECT_EQ(child->shadowType(), Object3D::kShadowVolume);
    EXPECT_EQ(parent->findShadowType(), Object3D::kShadowVolume);
    parent->destroyTree();
}

// MA 0x00055270 Object3D::Clone, MA 0x00055340 Object3D::CopyFrom: the
// renderer, the meshes (shared: without a material a mesh is not unique,
// slot 30), the shadow type.
TEST(Object3D, CloneCopiesTheMeshesAndTheShadowType) {
    auto* object = new Object3D(nullptr);
    object->setName("rock");
    object->addMesh(testMesh(), true);
    object->setShadowType(Object3D::kShadowLightmapPass);
    SceneNode* copy = object->clone();
    ASSERT_NE(copy, nullptr);
    ASSERT_EQ(copy->type(), SceneNodeType::Object3D);
    auto* copied = static_cast<Object3D*>(copy);
    EXPECT_EQ(copied->name(), "rock");
    EXPECT_EQ(copied->meshes(), object->meshes());
    EXPECT_EQ(copied->shadowType(), Object3D::kShadowLightmapPass);
    EXPECT_EQ(copied->renderer(), object->renderer());
    copy->destroyTree();
    object->destroyTree();
}

// MA 0x000554d0 Object3D::LoadMeshes: the count first; a missing mesh line
// or a mesh the renderer does not give fails.
TEST(Object3D, LoadMeshesNeedsTheCountAndEveryMesh) {
    auto* object = new Object3D(nullptr);
    fmt::IniFile none;
    parseInto(none, "[N]\ntype = 3DOBJECT\n");
    ASSERT_TRUE(none.findSection("[N]"));
    EXPECT_FALSE(object->loadMeshes(none));
    fmt::IniFile missing;
    parseInto(missing, "[N]\nnum_meshes = 1\n");
    ASSERT_TRUE(missing.findSection("[N]"));
    EXPECT_FALSE(object->loadMeshes(missing));
    // The renderer's resource lookup (unit E03) is pending: not found.
    fmt::IniFile one;
    parseInto(one, "[N]\nnum_meshes = 1\nmesh = \"rock.mesh\"\n");
    ASSERT_TRUE(one.findSection("[N]"));
    EXPECT_FALSE(object->loadExtra(one, 2.0f));
    EXPECT_TRUE(object->meshes().empty());
    // No meshes asked for: loaded.
    fmt::IniFile zero;
    parseInto(zero, "[N]\nnum_meshes = 0\n");
    ASSERT_TRUE(zero.findSection("[N]"));
    EXPECT_TRUE(object->loadMeshes(zero));
    object->destroyTree();
}

// MA 0x00054280 Object3D::IsTransparent: the accumulated override's blend
// mode (mask bit 1, bits 2-4: 2 alpha, 3 additive, 4 subtractive).
TEST(Object3D, IsTransparentReadsTheBlendMode) {
    auto* object = new Object3D(nullptr);
    EXPECT_FALSE(object->isTransparent());
    for (const std::uint32_t mode : {0u, 1u, 2u, 3u, 4u, 5u}) {
        MaterialRenderState state;
        state.mask = 0x2;
        state.bits = mode << 2;
        object->setRenderState(state);
        object->updateTransforms(true); // no parent: the accumulated state is the node's own
        EXPECT_EQ(object->isTransparent(), mode >= 2 && mode <= 4) << mode;
    }
    MaterialRenderState unmasked;
    unmasked.bits = 2u << 2;
    object->setRenderState(unmasked);
    object->updateTransforms(true);
    EXPECT_FALSE(object->isTransparent());
    object->destroyTree();
}

// MA 0x00054ba0 (slot 46, query type 3) and MA 0x000545e0: the bounding
// sphere decides whether the query goes on; the mesh has no data, so no
// triangle is hit.
TEST(Object3D, QueryType3TestsTheSphereThenTheMeshes) {
    auto* object = new Object3D(nullptr);
    object->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{0, 0, 0}, 2.0f}), false);
    object->addMesh(testMesh(), false);
    object->setPosition({0, 0, 10});
    object->updateTransforms(true);
    SceneQuery query;
    const Vec3 ray[2] = {{0, 0, 0}, {0, 0, 1}};
    query.initRay(ray, 100.0f);
    query.type = 3;
    SceneQueryResult result;
    bool descend = false;
    EXPECT_FALSE(object->queryType3(query, result, &descend));
    EXPECT_TRUE(descend);
    query.origin = {10, 0, 0};
    EXPECT_FALSE(object->queryType3(query, result, &descend));
    EXPECT_FALSE(descend);
    object->destroyTree();
}

// The node factory makes Object3D for 3DOBJECT (and a missing type), with
// its file manager (OpenMA).
TEST(Object3D, TheFactoryMakesThem) {
    SceneNodeFactory factory(nullptr, nullptr);
    SceneNode* node = nullptr;
    ASSERT_TRUE(factory.createObject3D(&node, nullptr));
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->type(), SceneNodeType::Object3D);
    node->destroyTree();
    ASSERT_TRUE(factory.createObject3D(&node, testMesh()));
    EXPECT_EQ(static_cast<Object3D*>(node)->meshes().size(), 1u);
    node->destroyTree();
}
