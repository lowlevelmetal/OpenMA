// Unit E06's procedural shapes (MA 0x0004af50-0x0004b5b1) and the render
// helper's mesh data (MA 0x00048ec0-0x0004aea0): the shapes' points and
// normals, the grids' vertices and indices, the wire cube, the box, the
// colour material's state and the oriented box's world matrix. The meshes
// themselves are unit E04's (pending), so the builders make nothing here.
#include "engine/render/MaterialRenderState.h"
#include "engine/sprite/ProcShape.h"
#include "engine/sprite/RenderHelper.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace ma;
using namespace ma::engine;

namespace {
void expectNear(const Vec3& v, float x, float y, float z, float eps = 1e-5f) {
    EXPECT_NEAR(v.x, x, eps);
    EXPECT_NEAR(v.y, y, eps);
    EXPECT_NEAR(v.z, z, eps);
}
} // namespace

// MA 0x0004afc0, 0x0004b060: the cylinder's ring at -cos on y, sin on x.
TEST(ProcShape, Cylinder) {
    ProcShapeCylinder c;
    c.setScale(2.0f, 3.0f, 4.0f);
    c.setCenter({1.0f, 1.0f, 1.0f});
    Vec3 p;
    ASSERT_TRUE(c.samplePosition(0.0f, 0.0f, &p));
    expectNear(p, 1.0f, -2.0f, 1.0f);
    ASSERT_TRUE(c.samplePosition(0.25f, 1.0f, &p));
    expectNear(p, 3.0f, 1.0f, 5.0f);
    ASSERT_TRUE(c.sampleNormal(0.25f, 0.5f, &p));
    expectNear(p, 1.0f, 0.0f, 0.0f);
}

// MA 0x0004b190, 0x0004b0e0: the disc's radius is v; its normal is -z.
TEST(ProcShape, Disc) {
    ProcShapeDisc d;
    d.setRadii(2.0f, 3.0f);
    d.setCenter({0.0f, 0.0f, 7.0f});
    Vec3 p;
    ASSERT_TRUE(d.samplePosition(0.0f, 1.0f, &p));
    expectNear(p, 0.0f, -3.0f, 7.0f);
    ASSERT_TRUE(d.samplePosition(0.5f, 0.0f, &p));
    expectNear(p, 0.0f, 0.0f, 7.0f);
    ASSERT_TRUE(d.sampleNormal(0.3f, 0.3f, &p));
    EXPECT_EQ(p, Vec3(0.0f, 0.0f, -1.0f));
}

// MA 0x0004b2b0, 0x0004b360: the cone's base ring at v 0, its apex at v 1.
TEST(ProcShape, Cone) {
    ProcShapeCone c;
    c.setScale(1.0f, 1.0f, 2.0f);
    c.setCenter({0.0f, 0.0f, 5.0f});
    Vec3 p;
    ASSERT_TRUE(c.samplePosition(0.0f, 0.0f, &p));
    expectNear(p, 0.0f, -1.0f, 5.0f);
    ASSERT_TRUE(c.samplePosition(0.0f, 1.0f, &p));
    expectNear(p, 0.0f, 0.0f, 7.0f);
    // The side's normal before normalizing is (0, -1, 1 * 2) at u 0, v 0.
    ASSERT_TRUE(c.sampleNormal(0.0f, 0.0f, &p));
    expectNear(p, 0.0f, -1.0f / std::sqrt(5.0f), 2.0f / std::sqrt(5.0f));
}

// MA 0x0004b490, 0x0004b520: the sphere's poles on y.
TEST(ProcShape, Sphere) {
    ProcShapeSphere s;
    s.setScale({2.0f, 3.0f, 4.0f});
    Vec3 p;
    ASSERT_TRUE(s.samplePosition(0.0f, 0.0f, &p));
    expectNear(p, 0.0f, 3.0f, 0.0f);
    ASSERT_TRUE(s.samplePosition(0.0f, 0.5f, &p));
    expectNear(p, 0.0f, 0.0f, -4.0f);
    ASSERT_TRUE(s.samplePosition(0.25f, 0.5f, &p));
    expectNear(p, 2.0f, 0.0f, 0.0f);
    ASSERT_TRUE(s.sampleNormal(0.25f, 0.5f, &p));
    expectNear(p, 1.0f, 0.0f, 0.0f);
}

// MA 0x00049b20, 0x00049c60: (cols+1) x (rows+1) vertices with u, v; two
// triangles per cell, reversed when flipped, normals negated.
TEST(RenderHelper, ShapeGrids) {
    ProcShapeDisc d;
    const auto v = shapeGridVertices(d, 2, 1, false);
    ASSERT_EQ(v.size(), 6u);
    EXPECT_EQ(v[1].u, 0.5f);
    EXPECT_EQ(v[1].v, 0.0f);
    EXPECT_EQ(v[4].u, 0.5f);
    EXPECT_EQ(v[4].v, 1.0f);
    EXPECT_EQ(v[4].normal, Vec3(0.0f, 0.0f, -1.0f));
    const auto flipped = shapeGridVertices(d, 2, 1, true);
    EXPECT_EQ(flipped[4].normal, Vec3(0.0f, 0.0f, 1.0f));
    EXPECT_EQ(shapeGridIndices(2, 1, 0, false),
              (std::vector<std::uint16_t>{0, 1, 3, 3, 1, 4, 1, 2, 4, 4, 2, 5}));
    EXPECT_EQ(shapeGridIndices(1, 2, 10, true),
              (std::vector<std::uint16_t>{12, 11, 10, 13, 11, 12, 14, 13, 12, 15, 13, 14}));
}

// MA 0x00048fd0: the wire cube's corners times the size and its
// unnormalized normals; 15 line pairs covering the 12 edges.
TEST(RenderHelper, WireCube) {
    const auto v = wireCubeVertices(2.0f);
    EXPECT_EQ(v[0], -2.0f);
    EXPECT_EQ(v[3], -1.0f);
    EXPECT_EQ(v[6 * 6 + 0], 2.0f);
    EXPECT_EQ(v[6 * 6 + 5], 1.0f);
    const auto& i = wireCubeIndices();
    EXPECT_EQ(i.front(), 0);
    EXPECT_EQ(i.back(), 4);
}

// MA 0x00049e60: the box's corners repeat every 8 vertices; each group of
// four has its face's normal.
TEST(RenderHelper, BoxVertices) {
    Vec3 corners[8];
    for (int k = 0; k < 8; ++k)
        corners[k] = {static_cast<float>(k), 0.0f, 0.0f};
    Obb box;
    const auto v = boxVertices(corners, box);
    EXPECT_EQ(v[9].position.x, 1.0f);
    EXPECT_EQ(v[0].normal, Vec3(1.0f, 0.0f, 0.0f));
    EXPECT_EQ(v[5].normal, Vec3(-1.0f, 0.0f, 0.0f));
    EXPECT_EQ(v[8].normal, Vec3(0.0f, 1.0f, 0.0f));
    EXPECT_EQ(v[10].normal, Vec3(0.0f, -1.0f, 0.0f));
    EXPECT_EQ(v[16].normal, Vec3(0.0f, 0.0f, -1.0f));
    EXPECT_EQ(v[17].normal, Vec3(0.0f, 0.0f, 1.0f));
    EXPECT_EQ(v[2].u, 1.0f);
    EXPECT_EQ(v[2].v, 1.0f);
    EXPECT_EQ(boxIndices()[0], 3);
}

// MA 0x0004a250: opaque or alpha-blended with alpha/255.
TEST(RenderHelper, ColorMaterialState) {
    MaterialRenderState own;
    MaterialRenderState s = colorMaterialState(own, 0xff);
    EXPECT_EQ(s.bits & 0x3u, 0x3u);
    EXPECT_EQ((s.bits >> 2) & 7u, 1u);
    EXPECT_NE(s.bits & MaterialRenderState::kZWrite, 0u);
    EXPECT_EQ(s.mask & MaterialRenderState::kAlphaSet, 0u);
    s = colorMaterialState(own, 0x80);
    EXPECT_EQ((s.bits >> 2) & 7u, 2u);
    EXPECT_EQ(s.bits & MaterialRenderState::kZWrite, 0u);
    EXPECT_NE(s.mask & MaterialRenderState::kAlphaSet, 0u);
    EXPECT_EQ(s.alpha, static_cast<float>(128.0 * static_cast<double>(std::bit_cast<float>(0x3b808081u))));
    EXPECT_EQ(s.bits & 0x20u, 0x20u);
}

// MA 0x0004a3d0: the box's axes scaled by its extents and its centre.
TEST(RenderHelper, ObbWorldMatrix) {
    Obb box;
    box.center = {1.0f, 2.0f, 3.0f};
    box.extent = {2.0f, 3.0f, 4.0f};
    const Mat44 m = obbWorldMatrix(box);
    EXPECT_EQ(m.m[0][0], 2.0f);
    EXPECT_EQ(m.m[1][1], 3.0f);
    EXPECT_EQ(m.m[2][2], 4.0f);
    EXPECT_EQ(m.m[0][3], 0.0f);
    EXPECT_EQ(m.m[3][0], 1.0f);
    EXPECT_EQ(m.m[3][2], 3.0f);
    EXPECT_EQ(m.m[3][3], 1.0f);
}

// MA 0x00048fa0, 0x0004ae80: the singleton and the counted attach; with the
// meshes pending nothing is made or drawn.
TEST(RenderHelper, AttachWhilePending) {
    {
        RenderHelper helper;
        EXPECT_EQ(RenderHelper::current(), &helper);
        EXPECT_TRUE(helper.attach(nullptr));
        EXPECT_TRUE(helper.attach(nullptr));
        EXPECT_EQ(helper.attachCount(), 2);
        EXPECT_EQ(helper.wireCube(), nullptr);
        EXPECT_TRUE(helper.drawSphere({0, 0, 0}, 0.0001f, 8, {0, 0, 0, 0xff}));
        EXPECT_FALSE(helper.drawSphere({0, 0, 0}, 1.0f, 8, {0, 0, 0, 0xff}));
        mgMesh* mesh = nullptr;
        EXPECT_FALSE(helper.buildSphereMesh(0.0f, 8, nullptr, &mesh));
        EXPECT_FALSE(helper.buildColoredCylinderMesh(1.0f, 2.0f, 8, {0, 0, 0, 0xff}, true, &mesh));
        EXPECT_EQ(mesh, nullptr);
    }
    EXPECT_EQ(RenderHelper::current(), nullptr);
}
