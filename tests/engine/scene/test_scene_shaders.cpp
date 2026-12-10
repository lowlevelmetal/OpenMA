// Unit E10: the shadow-volume and lightmap-pass vertex shaders the Object3D
// nodes share (docs/parity/E10-scene-node-types.md). Each test names the
// original function whose rule it checks.
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneShaders.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::engine;

// MA 0x000592b0, MA 0x00059200, MA 0x000593f0, MA 0x00059330, MA 0x000591b0
TEST(SceneShaders, ShadowVolumeDefaultsDirectionAndCopy) {
    auto* shader = new ShadowVolumeShader(3);
    EXPECT_EQ(shader->fvf(), 3u);
    EXPECT_EQ(shader->extrusion(), 75.0f);
    EXPECT_EQ(shader->refCount(), 0);
    shader->addRef();
    shader->setLightDirection({0.0f, -3.0f, 4.0f});
    EXPECT_EQ(shader->lightDirection(), (Vec3{0.0f, -0.6f, 0.8f}));
    shader->setRadius(12.0f);
    shader->setAlpha(0.1f);
    shader->setExtrusion(30.0f);
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader->clone(&copy));
    ASSERT_NE(copy, nullptr);
    auto* shadow = static_cast<ShadowVolumeShader*>(copy);
    // The copy is made with the FVF 0x1003 and alpha 0.5, then takes all of
    // the original's (the FVF included, from the base's copy).
    EXPECT_EQ(shadow->fvf(), 3u);
    EXPECT_EQ(shadow->lightDirection(), shader->lightDirection());
    EXPECT_EQ(shadow->radius(), 12.0f);
    EXPECT_EQ(shadow->alpha(), 0.1f);
    EXPECT_EQ(shadow->extrusion(), 30.0f);
    copy->addRef();
    copy->release();
    shader->release();

    ShadowVolumeShader made;
    EXPECT_EQ(made.fvf(), 0x1003u);
    EXPECT_EQ(made.alpha(), 0.5f);
}

// MA 0x00058f40 LightmapPassShader::LightmapPassShader, MA 0x00058ff0
// SetWorldSize, MA 0x00058fb0 SetFVF
TEST(SceneShaders, LightmapPassReferencesItselfAndResetsTheWorldSize) {
    LightmapPassShader::setWorldSize(100.0f, 200.0f);
    EXPECT_EQ(LightmapPassShader::worldSizeX(), 100.0f);
    EXPECT_EQ(LightmapPassShader::worldSizeZ(), 200.0f);
    auto* shader = new LightmapPassShader();
    EXPECT_EQ(shader->refCount(), 1);
    EXPECT_EQ(LightmapPassShader::worldSizeX(), 2048.0f);
    EXPECT_EQ(LightmapPassShader::worldSizeZ(), 2048.0f);
    EXPECT_EQ(shader->fvf(), 0u);
    EXPECT_TRUE(shader->setFvf(0x112));
    EXPECT_EQ(shader->fvf(), 0x112u);
    // Its clone is VertexShaderRef's (slot 4, MA 0x00035870): a plain
    // reference whose own copy (the base's) takes the FVF.
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader->clone(&copy));
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->fvf(), 0x112u);
    copy->release();
    // Copying into it copies nothing (slot 5 is "return false").
    EXPECT_FALSE(shader->copyFrom(*shader));
    shader->release();
}

// MA 0x00054eb0 Object3D::Object3D, MA 0x000550b0 ~Object3D: the first node
// makes both shaders, every node AddRefs them; the lightmap shader keeps the
// reference it gave itself, so it outlives the nodes.
TEST(SceneShaders, Object3DNodesShareTheShaders) {
    VertexShaderRef* shadowBefore = Object3D::shadowVolumeShader();
    {
        Object3D a(nullptr);
        Object3D b(nullptr);
        ASSERT_NE(Object3D::shadowVolumeShader(), nullptr);
        ASSERT_NE(Object3D::lightmapPassShader(), nullptr);
        if (shadowBefore == nullptr) {
            EXPECT_EQ(Object3D::shadowVolumeShader()->refCount(), 2);
        }
        EXPECT_EQ(Object3D::shadowVolumeShader()->fvf(), 3u);
    }
    if (shadowBefore == nullptr) {
        EXPECT_EQ(Object3D::shadowVolumeShader(), nullptr);
    }
    EXPECT_NE(Object3D::lightmapPassShader(), nullptr);
}
