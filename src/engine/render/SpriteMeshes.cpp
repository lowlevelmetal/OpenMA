#include "engine/render/SpriteMeshes.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/E04Pending.h"
#include "engine/render/IndexData.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/MeshManager.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/sprite/Sprite2DMgr.h"

#include <cstring>

namespace ma::engine {

namespace {

constexpr std::uint32_t kFvfColoured = 0x29;   // FVF_POINT | FVF_DIFFUSE | FVF_RHW
constexpr std::uint32_t kFvfTextured = 0x1029; // and FVF_UV1

// The material of the sprite meshes: its own render state with the mask
// and the bits given (MaterialRenderState: mask |= mask, bits = bits & ~2 |
// bits), through slots 5 and 4.
void setUnlit(mgMaterialBase* material, std::uint32_t mask, std::uint32_t bits) {
    if (material == nullptr) // OpenMA: null while unit E05 is pending
        return;
    MaterialRenderState state = *material->renderState(); // slot 5
    state.mask |= mask;
    state.bits = (state.bits & ~0x2u) | bits;
    material->setRenderState(state); // slot 4
}

// The mesh made from the parts, the parts' own references dropped (the
// vertex group's slot 9, the index list's slot 7, the material's slot 14).
mgMesh* finish(mgRenderer* renderer, std::int32_t type, VertexGroup* vertices, IndexList* indices,
               mgMaterialBase* material) {
    mgMesh* mesh = nullptr;
    if (!renderer->createMesh(type, vertices, indices, material, &mesh)) // slot 8
        mesh = nullptr;
    if (vertices != nullptr) // OpenMA: the original releases them unchecked
        vertices->release();
    if (indices != nullptr)
        indices->release();
    if (material != nullptr)
        material->release();
    return mesh;
}

} // namespace

// MA 0x00046ce0
mgMesh* makeSpriteQuadMesh(mgRenderer* renderer) {
    if (renderer == nullptr) // OpenMA: a sprite manager not attached to a renderer (tests)
        return nullptr;
    const std::uint16_t indices[6] = {0, 1, 2, 3, 2, 1};
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kFvfTextured, 4, nullptr, &vertices); // slot 11
    if (vertices != nullptr) {
        // 4 vertices of 0x1c bytes: x, y, z, rhw, colour, u, v.
        if (auto* p = static_cast<std::byte*>(vertices->lock(2))) { // kept at the manager's +0x14
            std::memset(p, 0, 0x70);
            const float zero = 0.0f;
            std::memcpy(p + 0x0c, &zero, 4);
            std::memcpy(p + 0x28, &zero, 4);
            std::memcpy(p + 0x44, &zero, 4);
            std::memcpy(p + 0x60, &zero, 4);
            const std::uint32_t colour = 0x0fffffff;
            std::memcpy(p + 0x10, &colour, 4);
        }
        vertices->unlock(); // slot 3
    }
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(1, &material); // slot 13, BASE
    setUnlit(material, 0x1, 0x1);
    IndexList* list = nullptr;
    renderer->createIndexList(6, indices, &list); // slot 12
    return finish(renderer, MeshManager::kIndexedTriangleList, vertices, list, material);
}

// MA 0x00046e20
mgMesh* makeSolidQuadMesh(mgRenderer* renderer) {
    if (renderer == nullptr)
        return nullptr;
    const std::uint16_t indices[6] = {0, 1, 2, 3, 2, 1};
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kFvfColoured, 4, nullptr, &vertices); // slot 11
    if (vertices != nullptr) {
        // 4 vertices of 0x14 bytes: x, y, z, rhw, colour.
        if (auto* p = static_cast<std::byte*>(vertices->lock(2))) { // kept at the manager's +0x0c
            std::memset(p, 0, 0x50);
            const float zero = 0.0f;
            std::memcpy(p + 0x0c, &zero, 4);
            std::memcpy(p + 0x20, &zero, 4);
            std::memcpy(p + 0x34, &zero, 4);
            std::memcpy(p + 0x48, &zero, 4);
        }
        vertices->unlock(); // slot 3
    }
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(0, &material); // slot 13, SOLID
    setUnlit(material, 0x11, 0x101);
    IndexList* list = nullptr;
    renderer->createIndexList(6, indices, &list); // slot 12
    return finish(renderer, MeshManager::kIndexedTriangleList, vertices, list, material);
}

// MA 0x00047180
mgMesh* makeSpritePointMesh(mgRenderer* renderer) {
    if (renderer == nullptr)
        return nullptr;
    const std::uint16_t indices[1] = {0};
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kFvfColoured, 1, nullptr, &vertices); // slot 11
    IndexList* list = nullptr;
    renderer->createIndexList(1, indices, &list); // slot 12
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(0, &material); // slot 13, SOLID
    setUnlit(material, 0x11, 0x101);
    return finish(renderer, MeshManager::kPoints, vertices, list, material);
}

// MA 0x00047260
mgMesh* makeSpriteLineMesh(mgRenderer* renderer) {
    if (renderer == nullptr)
        return nullptr;
    const std::uint16_t indices[2] = {0, 1};
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kFvfColoured, 2, nullptr, &vertices); // slot 11
    IndexList* list = nullptr;
    renderer->createIndexList(2, indices, &list); // slot 12
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(0, &material); // slot 13, SOLID
    setUnlit(material, 0x11, 0x101);
    return finish(renderer, MeshManager::kLines, vertices, list, material);
}

// MA 0x00047350
mgMesh* makeSpriteLineLoopMesh(mgRenderer* renderer, std::int32_t count) {
    if (renderer == nullptr)
        return nullptr;
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kFvfColoured, count, nullptr, &vertices); // slot 11
    IndexList* list = nullptr;
    renderer->createIndexList(count * 2, nullptr, &list); // slot 12
    if (list != nullptr) {
        if (std::uint16_t* p = list->lock()) { // slot 3
            std::int32_t i = 0;
            for (; i < count - 1; ++i) {
                p[0] = static_cast<std::uint16_t>(i);
                p[1] = static_cast<std::uint16_t>(i + 1);
                p += 2;
            }
            p[0] = static_cast<std::uint16_t>(i);
            p[1] = 0;
        }
        list->unlock(); // slot 4
    }
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(0, &material); // slot 13, SOLID
    setUnlit(material, 0x11, 0x101);
    return finish(renderer, MeshManager::kLines, vertices, list, material);
}

// MA 0x00047470
mgMesh* createSolidQuadForPool() {
    return makeSolidQuadMesh(Sprite2DMgr::get()->renderer());
}

// MA 0x00047480
mgMesh* createSpriteQuadForPool() {
    return makeSpriteQuadMesh(Sprite2DMgr::get()->renderer());
}

// MA 0x00047490
mgMesh* createLineLoopForPool() {
    return makeSpriteLineLoopMesh(Sprite2DMgr::get()->renderer(), 0x28);
}

// MA 0x000474a0
mgMesh* createLineForPool() {
    return makeSpriteLineMesh(Sprite2DMgr::get()->renderer());
}

// MA 0x00046f60 (x87: the half sizes kept unrounded for the centre's x,
// rounded where stored; each corner's sums at 53 bits, rounded once when
// stored)
void rotatedRectCorners(const std::int32_t* rect, float angle, Vec3* c0, Vec3* c1, Vec3* c2, Vec3* c3) {
    const float a = static_cast<float>(math::wrapRadians2Pi(angle)); // FSTP over the argument
    const X87 halfWidth = static_cast<X87>(rect[2]) * 0.5f;          // 0x2e9e64
    const auto halfWidthF = static_cast<float>(halfWidth);
    const auto halfHeightF = static_cast<float>(static_cast<X87>(rect[3]) * 0.5f);
    const auto cx = static_cast<float>(static_cast<X87>(rect[0]) + halfWidth);
    const auto cy = static_cast<float>(static_cast<X87>(rect[1]) + halfHeightF);
    const auto corner = [&](Vec3* c, float x, float y) {
        c->x = x;
        c->y = y;
        c->z = 0.0f;
        float s = 0.0f, co = 0.0f;
        math::sinCos(a, &s, &co); // Math::SinCos (the thunk MA 0x001f5dc0)
        const X87 ry = static_cast<X87>(co) * c->y + static_cast<X87>(s) * c->x;
        const X87 rx = static_cast<X87>(co) * c->x - static_cast<X87>(s) * c->y;
        c->x = static_cast<float>(rx + cx);
        c->y = static_cast<float>(ry + cy);
    };
    corner(c0, halfWidthF, -halfHeightF);
    corner(c1, -halfWidthF, -halfHeightF);
    corner(c2, halfWidthF, halfHeightF);
    corner(c3, -halfWidthF, halfHeightF);
}

// --- SpriteMeshPool -----------------------------------------------------------------------------

// MA 0x00047690
void SpriteMeshPool::fill() {
    for (std::int32_t i = 0; i < m_count; ++i)
        m_ready.push_back(m_create != nullptr ? m_create() : nullptr);
}

// MA 0x000476e0
mgMesh* SpriteMeshPool::acquire() {
    if (m_ready.empty()) // OpenMA: the original reads the empty deque's front
        return nullptr;
    mgMesh* mesh = m_ready.front();
    m_ready.pop_front();
    m_inUse.push_back(mesh);
    if (static_cast<std::int32_t>(m_ready.size()) < m_count) {
        if (m_ready.size() + m_inUse.size() < 500) {
            m_ready.push_back(m_create != nullptr ? m_create() : nullptr);
        } else {
            mgMesh* oldest = m_inUse.front(); // the deque's pop_front, MA 0x00045f10
            m_inUse.pop_front();
            m_ready.push_back(oldest);
        }
    }
    return mesh;
}

// MA 0x00047890
void SpriteMeshPool::recycleAll() {
    for (std::size_t n = m_inUse.size(); n > 0; --n) {
        mgMesh* mesh = m_inUse.front();
        m_inUse.pop_front();
        m_ready.push_back(mesh);
    }
}

// MA 0x00047970
void SpriteMeshPool::releaseAll() {
    recycleAll(); // MA 0x00047890
    for (std::size_t n = m_ready.size(); n > 0; --n) {
        mgMesh* mesh = m_ready.front();
        m_ready.pop_front();
        if (mesh != nullptr) // OpenMA: the original releases it unchecked
            mesh->release(); // slot 29
    }
}

} // namespace ma::engine
