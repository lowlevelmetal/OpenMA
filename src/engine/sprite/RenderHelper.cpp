#include "engine/sprite/RenderHelper.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/sprite/ProcShape.h"

#include <bit>
#include <cstring>

namespace ma::engine {

namespace {

RenderHelper* g_instance = nullptr; // 0x00352488

constexpr std::uint32_t kShapeFvf = 0x1003;
constexpr float kInverse255 = std::bit_cast<float>(0x3b808081u);      // 0x002e97f4
constexpr float kMinSphereRadius = std::bit_cast<float>(0x3951b717u); // 0x002eba28, 0.0002f
constexpr float kShaftShare = std::bit_cast<float>(0x3f333333u);      // 0x002eba1c, 0.7f
constexpr float kHeadShare = std::bit_cast<float>(0x3e99999au);       // 0x002eba20, 0.3f
constexpr float kHeadWidth = std::bit_cast<float>(0x3fa00000u);       // 0x002eba24, 1.25f

// The flat, point-filtered state the fixed meshes' materials get: shading 1,
// the point filter bit, the mask's bits 0x01 and 0x10 (MA 0x00049670 and
// the point and line builders).
void setFlatPointFiltered(MaterialRenderState& state) {
    state.bits = (state.bits & ~0x2u) | 0x1u | 0x100u;
    state.mask |= 0x1u | 0x10u;
}

// A new material of `type` with the state the builders give it, or null.
mgMaterialBase* newMaterial(mgD3DRenderer* renderer, std::int32_t type,
                            void (*setState)(MaterialRenderState&)) {
    mgMaterialBase* material = nullptr;
    if (renderer != nullptr)
        renderer->createMaterial(type, &material);
    MaterialRenderState state;
    state.construct();   // MA 0x0003d530
    state.setDefaults(); // MA 0x0003d550
    setState(state);
    if (material != nullptr)
        material->setRenderState(state);
    return material;
}

// The tail every fixed-mesh builder shares: the mesh of `type`, the vertex
// group and index list released, the material released; null on failure.
mgMesh* finishMesh(mgD3DRenderer* renderer, std::int32_t type, VertexGroup* vertices, IndexList* indices,
                   mgMaterialBase* material) {
    mgMesh* mesh = nullptr;
    // Renderer slot 8, MA 0x00039d10 (OpenMA: no renderer, no mesh).
    if (renderer == nullptr || !renderer->createMesh(type, vertices, indices, material, &mesh))
        mesh = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (indices != nullptr)
        if (indices != nullptr)
            indices->release(); // slot 7
    if (material != nullptr)
        material->release();
    return mesh;
}

} // namespace

// MA 0x00048fa0
RenderHelper::RenderHelper() {
    g_instance = this;
}

// OpenMA: the original's helper lives until the process ends.
RenderHelper::~RenderHelper() {
    if (g_instance == this)
        g_instance = nullptr;
}

RenderHelper* RenderHelper::current() {
    return g_instance;
}

// MA 0x00011900 RenderHelper::Get
RenderHelper* RenderHelper::get() {
    if (g_instance == nullptr)
        new RenderHelper(); // MA 0x00048fa0; the constructor sets g_instance
    return g_instance;
}

// MA 0x0004ae80
bool RenderHelper::attach(mgD3DRenderer* renderer) {
    const std::int32_t count = ++m_attachCount;
    if (count < 2) {
        m_renderer = renderer;
        return makeFixedMeshes();
    }
    return true;
}

// OpenMA (see the header): the last detach releases what attach made.
bool RenderHelper::detach() {
    if (--m_attachCount > 0)
        return false;
    releaseFixedMeshes();
    m_renderer = nullptr;
    if (g_instance != nullptr)
        delete g_instance; // normally this one
    return true;
}

void RenderHelper::releaseFixedMeshes() {
    for (mgMesh** mesh : {&m_quad, &m_colorQuad, &m_box, &m_wireCube, &m_point, &m_line, &m_lines}) {
        if (*mesh != nullptr)
            (*mesh)->release(); // slot 29
        *mesh = nullptr;
    }
}

// MA 0x0004aa60
bool RenderHelper::makeFixedMeshes() {
    m_quad = makeQuad();
    m_colorQuad = makeColorQuad();
    m_box = makeBoxMesh();
    makeWireCube(1.0f, 0, &m_wireCube);
    m_point = makePoint();
    m_line = makeLine();
    m_lines = makeLines(0x28);
    return true;
}

// MA 0x00048ec0
mgMesh* RenderHelper::createMesh(std::int32_t vertexCount, std::int32_t indexCount,
                                 mgMaterialBase* material) {
    VertexGroup* vertices = nullptr;
    IndexList* indices = nullptr;
    if (m_renderer != nullptr) {
        m_renderer->createVertexGroup(kShapeFvf, vertexCount, 0, &vertices);
        m_renderer->createIndexList(indexCount, nullptr, &indices);
    }
    mgMesh* mesh = nullptr;
    const bool made =
        m_renderer != nullptr && m_renderer->createMesh(0, vertices, indices, material, &mesh); // slot 8
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (indices != nullptr)
        indices->release(); // slot 7
    return made ? mesh : nullptr;
}

// MA 0x00048fd0
bool RenderHelper::makeWireCube(float size, std::int32_t /*unused*/, mgMesh** out) {
    const std::array<float, 48> data = wireCubeVertices(size);
    mgMaterialBase* material = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createMaterial(0, &material);
    MaterialRenderState state;
    state.construct();   // MA 0x0003d530
    state.setDefaults(); // MA 0x0003d550
    state.bits |= 0x3;
    state.mask |= 0x1;
    if (material != nullptr)
        material->setRenderState(state);
    IndexList* indices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createIndexList(0x1e, wireCubeIndices().data(), &indices);
    VertexGroup* vertices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createVertexGroup(3, 8, data.data(), &vertices); // slot 11, MA 0x000398f0
    const bool made =
        m_renderer != nullptr && m_renderer->createMesh(2, vertices, indices, material, out); // slot 8
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (indices != nullptr)
        indices->release(); // slot 7
    if (material != nullptr)
        material->release();
    return made;
}

// MA 0x00049670
mgMesh* RenderHelper::makeQuad() {
    VertexGroup* vertices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createVertexGroup(9, 4, 0, &vertices);
    if (void* locked = (vertices != nullptr ? vertices->lock(2) : nullptr))
        std::memset(locked, 0, 0x10 * 4);
    m_quadVertices = nullptr;
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    mgMaterialBase* material = newMaterial(m_renderer, 0, &setFlatPointFiltered);
    static constexpr std::uint16_t kIndices[6] = {0, 1, 2, 3, 2, 1};
    IndexList* indices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createIndexList(6, kIndices, &indices);
    return finishMesh(m_renderer, 0, vertices, indices, material);
}

// MA 0x00049790
mgMesh* RenderHelper::makeColorQuad() {
    VertexGroup* vertices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createVertexGroup(0x1009, 4, 0, &vertices);
    m_colorQuadVertices = (vertices != nullptr ? vertices->lock(2) : nullptr);
    if (m_colorQuadVertices != nullptr) {
        std::memset(m_colorQuadVertices, 0, 0x18 * 4);
        const std::uint32_t color = 0x0fffffff;
        std::memcpy(static_cast<std::byte*>(m_colorQuadVertices) + 0xc, &color, 4);
    }
    m_colorQuadVertices = nullptr;
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    mgMaterialBase* material = newMaterial(m_renderer, 1, [](MaterialRenderState& state) {
        state.bits = (state.bits & ~0x2u) | 0x1u;
        state.mask |= 0x1u;
    });
    static constexpr std::uint16_t kIndices[6] = {0, 1, 2, 3, 2, 1};
    IndexList* indices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createIndexList(6, kIndices, &indices);
    return finishMesh(m_renderer, 0, vertices, indices, material);
}

// MA 0x000498b0
mgMesh* RenderHelper::makePoint() {
    VertexGroup* vertices = nullptr;
    static constexpr std::uint16_t kIndices[1] = {0};
    IndexList* indices = nullptr;
    if (m_renderer != nullptr) {
        m_renderer->createVertexGroup(9, 1, 0, &vertices);
        m_renderer->createIndexList(1, kIndices, &indices);
    }
    mgMaterialBase* material = newMaterial(m_renderer, 0, &setFlatPointFiltered);
    return finishMesh(m_renderer, 3, vertices, indices, material);
}

// MA 0x00049990
mgMesh* RenderHelper::makeLine() {
    VertexGroup* vertices = nullptr;
    static constexpr std::uint16_t kIndices[2] = {0, 1};
    IndexList* indices = nullptr;
    if (m_renderer != nullptr) {
        m_renderer->createVertexGroup(9, 2, 0, &vertices);
        m_renderer->createIndexList(2, kIndices, &indices);
    }
    mgMaterialBase* material = newMaterial(m_renderer, 0, &setFlatPointFiltered);
    return finishMesh(m_renderer, 2, vertices, indices, material);
}

// MA 0x00049a70
mgMesh* RenderHelper::makeLines(std::int32_t count) {
    VertexGroup* vertices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createVertexGroup(9, count, 0, &vertices);
    mgMaterialBase* material = newMaterial(m_renderer, 0, &setFlatPointFiltered);
    return finishMesh(m_renderer, 2, vertices, nullptr, material);
}

// MA 0x00049b20
void RenderHelper::fillShapeGrid(const ProcShape& shape, std::int32_t cols, std::int32_t rows, mgMesh* mesh,
                                 std::int32_t firstVertex, bool flip) {
    VertexGroup* vertices = nullptr;
    if (mesh != nullptr)
        mesh->vertexData((&vertices));             // slot 8
    (vertices != nullptr ? vertices->count() : 0); // slot +0x14, not used
    auto* locked = static_cast<ShapeVertex*>((vertices != nullptr ? vertices->lock(2) : nullptr));
    if (locked != nullptr) {
        const std::vector<ShapeVertex> grid = shapeGridVertices(shape, cols, rows, flip);
        std::memcpy(locked + firstVertex, grid.data(), grid.size() * sizeof(ShapeVertex));
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    if (vertices != nullptr)
        vertices->release(); // slot 9
}

// MA 0x00049c60
void RenderHelper::fillShapeIndices(std::int32_t cols, std::int32_t rows, mgMesh* mesh,
                                    std::int32_t baseVertex, std::int32_t firstIndex, bool flip) {
    IndexList* indices = nullptr;
    if (mesh != nullptr)
        mesh->indexData((&indices)); // slot 9
    std::uint16_t* locked = (indices != nullptr ? indices->lock() : nullptr);
    if (locked != nullptr) {
        const std::vector<std::uint16_t> grid = shapeGridIndices(cols, rows, baseVertex, flip);
        std::memcpy(locked + firstIndex, grid.data(), grid.size() * sizeof(std::uint16_t));
    }
    if (indices != nullptr)
        indices->unlock(); // slot 4
    if (indices != nullptr)
        indices->release(); // slot 7
}

// MA 0x0004a350
void RenderHelper::fillShape(const ProcShape& shape, std::int32_t cols, std::int32_t rows, mgMesh* mesh,
                             bool flip, std::int32_t* vertexCursor, std::int32_t* indexCursor) {
    fillShapeGrid(shape, cols, rows, mesh, *vertexCursor, flip);
    fillShapeIndices(cols, rows, mesh, *vertexCursor, *indexCursor, flip);
    *vertexCursor += (cols + 1) * (rows + 1);
    *indexCursor += cols * rows * 6;
}

// MA 0x00049e60
bool RenderHelper::fillBox(const Obb& box, mgMesh** mesh) {
    Vec3 corners[8];
    box.corners(corners); // MA 0x001f71e0
    VertexGroup* vertices = nullptr;
    if ((*mesh) != nullptr)
        (*mesh)->vertexData((&vertices)); // slot 8
    auto* locked = static_cast<ShapeVertex*>((vertices != nullptr ? vertices->lock(2) : nullptr));
    if (locked != nullptr) {
        const std::array<ShapeVertex, 24> v = boxVertices(corners, box);
        std::memcpy(locked, v.data(), sizeof(v));
    }
    if (vertices != nullptr)
        vertices->unlock();                    // slot 3
    const bool unlocked = vertices != nullptr; // OpenMA: Unlock's answer while it is pending
    if (vertices != nullptr)
        vertices->release(); // slot 9
    return unlocked;
}

// MA 0x00049d60
bool RenderHelper::drawMeshAt(mgMesh* mesh, const Vec3& position, Transform& transform, const Vec3& scale) {
    Mat44 world = transform.matrix(); // UpdateMatrix when dirty, then +0x20
    world.scaleRows(scale);
    world.m[3][0] = position.x;
    world.m[3][1] = position.y;
    world.m[3][2] = position.z;
    world.m[3][3] = 1.0f;
    if (m_renderer == nullptr)
        return false;
    m_renderer->setWorldMatrix(world);
    const bool drawn = m_renderer->drawMesh(mesh);
    m_renderer->setWorldMatrix(Mat44::identity());
    return drawn;
}

// MA 0x0004a250
mgMaterialBase* RenderHelper::createColorMaterial(const ColorBytes& color) {
    mgMaterialBase* material = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createMaterial(0, &material);
    if (material == nullptr)
        return nullptr;
    material->setDiffuse(color.data());
    material->setRenderState(colorMaterialState(*material->renderState(), color[3]));
    return material;
}

// MA 0x0004a3d0
void RenderHelper::setWorldFromObb(const Obb& box) {
    if (m_renderer != nullptr)
        m_renderer->setWorldMatrix(obbWorldMatrix(box));
}

// MA 0x0004a490
bool RenderHelper::drawObb(const Obb& box, const ColorBytes& color) {
    setWorldFromObb(box);
    mgMaterialBase* material = nullptr;
    if (m_wireCube != nullptr)
        m_wireCube->material((&material)); // slot 10
    if (material != nullptr) {
        material->setDiffuse(color.data());
        material->release();
    }
    if (m_renderer != nullptr) {
        m_renderer->drawMesh(m_wireCube);
        m_renderer->setWorldMatrix(Mat44::identity());
    }
    return true;
}

// MA 0x0004a520
bool RenderHelper::buildArrowMesh(float shaftLength, float shaftRadius, float headLength, float headRadius,
                                  std::int32_t sides, mgMaterialBase* material, mgMesh** out) {
    const std::int32_t vertexCount = (sides + 1) * (sides + 1) + sides * 6 + 6;
    const std::int32_t indexCount = sides * (sides + 3) * 6;
    *out = createMesh(vertexCount, indexCount, material);
    std::int32_t vertexCursor = 0;
    std::int32_t indexCursor = 0;
    ProcShapeCylinder shaft;
    shaft.setScale(shaftRadius, shaftRadius, shaftLength);
    fillShape(shaft, sides, 1, *out, false, &vertexCursor, &indexCursor);
    ProcShapeDisc disc;
    disc.setRadii(shaftRadius, shaftRadius);
    fillShape(disc, sides, 1, *out, false, &vertexCursor, &indexCursor);
    ProcShapeCone head;
    head.setScale(headRadius, headRadius, headLength);
    head.setCenter({0.0f, 0.0f, shaftLength});
    fillShape(head, sides, sides, *out, false, &vertexCursor, &indexCursor);
    disc.setRadii(headRadius, headRadius);
    disc.setCenter({0.0f, 0.0f, shaftLength});
    fillShape(disc, sides, 1, *out, false, &vertexCursor, &indexCursor);
    return *out != nullptr;
}

// MA 0x0004a720
bool RenderHelper::buildColoredArrowMesh(float length, float radius, const ColorBytes& color, mgMesh** out) {
    mgMaterialBase* material = createColorMaterial(color);
    const float headRadius = static_cast<float>(static_cast<X87>(radius) * kHeadWidth);
    const float headLength = static_cast<float>(static_cast<X87>(length) * kHeadShare);
    const float shaftLength = static_cast<float>(static_cast<X87>(length) * kShaftShare);
    const bool built = buildArrowMesh(shaftLength, radius, headLength, headRadius, 0x28, material, out);
    if (material != nullptr)
        material->release();
    return built;
}

// MA 0x0004a790
mgMesh* RenderHelper::makeBoxMesh() {
    VertexGroup* vertices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createVertexGroup(kShapeFvf, 0x18, 0, &vertices);
    if (void* locked = (vertices != nullptr ? vertices->lock(2) : nullptr))
        std::memset(locked, 0, 0x90 * 4);
    m_boxVertices = nullptr;
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    IndexList* indices = nullptr;
    if (m_renderer != nullptr)
        m_renderer->createIndexList(0x24, boxIndices().data(), &indices);
    mgMesh* mesh = nullptr;
    if (m_renderer == nullptr || !m_renderer->createMesh(0, vertices, indices, nullptr, &mesh)) // slot 8
        mesh = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (indices != nullptr)
        indices->release(); // slot 7
    Obb unit;
    unit.setFromAxes({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f});
    if (mesh != nullptr)
        fillBox(unit, &mesh);
    return mesh;
}

// MA 0x0004a9f0
mgMesh* RenderHelper::buildShapeMesh(const ProcShape& shape, std::int32_t cols, std::int32_t rows,
                                     mgMaterialBase* material) {
    std::int32_t vertexCursor = 0;
    std::int32_t indexCursor = 0;
    mgMesh* mesh = createMesh((cols + 1) * (rows + 1), cols * rows * 6, material);
    fillShape(shape, cols, rows, mesh, false, &vertexCursor, &indexCursor);
    return mesh;
}

// MA 0x0004aac0
bool RenderHelper::drawArrow(const Vec3& position, Transform& transform, float length, float radius,
                             const ColorBytes& color) {
    mgMesh* mesh = nullptr;
    const bool built = buildColoredArrowMesh(length, radius, color, &mesh);
    // OpenMA: no draw of a mesh that was not made (the original draws it).
    const bool drawn = mesh != nullptr && drawMeshAt(mesh, position, transform, {1.0f, 1.0f, 1.0f});
    if (mesh != nullptr)
        if (mesh != nullptr)
            mesh->release(); // slot 29
    return built || drawn;
}

// MA 0x0004ab30
bool RenderHelper::buildBoxMesh(float size, mgMaterialBase* material, mgMesh** out) {
    const float half = static_cast<float>(static_cast<X87>(size) * 0.5);
    Obb box;
    box.setAxisAligned({0.0f, 0.0f, 0.0f}, half, half, half);
    *out = makeBoxMesh();
    if (*out == nullptr) // OpenMA: the original goes on with the null mesh
        return false;
    const bool filled = fillBox(box, out);
    const bool set = (*out)->setMaterial(material); // slot 6
    return set || filled;
}

// MA 0x0004abb0
bool RenderHelper::buildColoredBoxMesh(float size, const ColorBytes& color, mgMesh** out) {
    mgMaterialBase* material = createColorMaterial(color);
    const bool built = buildBoxMesh(size, material, out);
    if (material != nullptr)
        material->release();
    return built;
}

// MA 0x0004abf0
bool RenderHelper::buildSphereMesh(float radius, std::int32_t segments, mgMaterialBase* material,
                                   mgMesh** out) {
    ProcShapeSphere sphere;
    // Made unless the radius is at or below 0 (a NaN passes).
    if (static_cast<X87>(radius) <= 0.0)
        return false;
    sphere.setScale({radius, radius, radius});
    *out = buildShapeMesh(sphere, segments, segments, material);
    return *out != nullptr;
}

// MA 0x0004acc0
bool RenderHelper::buildCylinderMesh(float radius, float height, std::int32_t sides, mgMaterialBase* material,
                                     bool capped, mgMesh** out) {
    ProcShapeCylinder cylinder;
    cylinder.setScale(radius, radius, height);
    if (!capped) {
        *out = buildShapeMesh(cylinder, sides, 1, material);
        return *out != nullptr;
    }
    std::int32_t vertexCursor = 0;
    std::int32_t indexCursor = 0;
    *out = createMesh((sides * 3 + 3) * 2, sides * 0x12, material);
    fillShape(cylinder, sides, 1, *out, false, &vertexCursor, &indexCursor);
    ProcShapeDisc disc;
    disc.setRadii(radius, radius);
    fillShape(disc, sides, 1, *out, false, &vertexCursor, &indexCursor);
    disc.setCenter({0.0f, 0.0f, height});
    fillShape(disc, sides, 1, *out, true, &vertexCursor, &indexCursor);
    return *out != nullptr;
}

// MA 0x0004ae30
bool RenderHelper::buildColoredCylinderMesh(float radius, float height, std::int32_t sides,
                                            const ColorBytes& color, bool capped, mgMesh** out) {
    mgMaterialBase* material = createColorMaterial(color);
    const bool built = buildCylinderMesh(radius, height, sides, material, capped, out);
    if (material != nullptr)
        material->release();
    return built;
}

// MA 0x0004aea0
bool RenderHelper::drawSphere(const Vec3& center, float radius, std::int32_t segments,
                              const ColorBytes& color) {
    // FCOMP with 0.0002f: at or below it (not NaN) nothing is drawn.
    if (radius <= kMinSphereRadius)
        return true;
    mgMaterialBase* material = createColorMaterial(color);
    mgMesh* mesh = nullptr;
    const bool built = buildSphereMesh(radius, segments, material, &mesh);
    if (material != nullptr)
        material->release();
    if (!built)
        return false;
    Transform orientation;
    orientation.setIdentityEuler();
    const bool drawn = drawMeshAt(mesh, center, orientation, {1.0f, 1.0f, 1.0f});
    if (mesh != nullptr)
        if (mesh != nullptr)
            mesh->release(); // slot 29
    return drawn || built;
}

// The builders' data.

// MA 0x00048fd0
std::array<float, 48> wireCubeVertices(float size) {
    static constexpr float kSigns[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1},
                                           {-1, 1, -1},  {1, 1, -1},  {1, 1, 1},  {-1, 1, 1}};
    std::array<float, 48> v{};
    for (std::size_t i = 0; i < 8; ++i) {
        for (std::size_t k = 0; k < 3; ++k) {
            v[i * 6 + k] = static_cast<float>(static_cast<X87>(size) * kSigns[i][k]);
            v[i * 6 + 3 + k] = kSigns[i][k];
        }
    }
    return v;
}

const std::array<std::uint16_t, 30>& wireCubeIndices() {
    static constexpr std::array<std::uint16_t, 30> kIndices = {0, 1, 1, 2, 2, 3, 3, 0, 0, 4, 4, 5, 5, 1, 1,
                                                               5, 5, 6, 6, 2, 2, 6, 6, 7, 7, 3, 3, 7, 7, 4};
    return kIndices;
}

// MA 0x0004a790
const std::array<std::uint16_t, 36>& boxIndices() {
    static constexpr std::array<std::uint16_t, 36> kIndices = {
        3,  0,  1,  1,  2,  3,  5,  4,  7,  7,  6,  5,  13, 9,  8,  8,  12, 13,
        14, 15, 11, 11, 10, 14, 18, 17, 21, 21, 22, 18, 20, 16, 19, 19, 23, 20};
    return kIndices;
}

// MA 0x00049e60
std::array<ShapeVertex, 24> boxVertices(const Vec3 (&corners)[8], const Obb& box) {
    std::array<ShapeVertex, 24> v{};
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i].position = corners[i % 8];
    const Vec3 a0 = box.axis[0];
    const Vec3 a1 = box.axis[1];
    const Vec3 a2 = box.axis[2];
    for (const std::size_t i : {0u, 1u, 2u, 3u})
        v[i].normal = a0;
    for (const std::size_t i : {4u, 5u, 6u, 7u})
        v[i].normal = -a0;
    for (const std::size_t i : {8u, 9u, 12u, 13u})
        v[i].normal = a1;
    for (const std::size_t i : {10u, 11u, 14u, 15u})
        v[i].normal = -a1;
    for (const std::size_t i : {16u, 19u, 20u, 23u})
        v[i].normal = -a2;
    for (const std::size_t i : {17u, 18u, 21u, 22u})
        v[i].normal = a2;
    const auto uv = [&v](std::initializer_list<std::size_t> which, float u, float t) {
        for (const std::size_t i : which) {
            v[i].u = u;
            v[i].v = t;
        }
    };
    uv({20, 17, 15, 13, 5, 0}, 0.0f, 0.0f);
    uv({23, 18, 14, 12, 6, 3}, 0.0f, 1.0f);
    uv({16, 21, 11, 9, 4, 1}, 1.0f, 0.0f);
    uv({19, 22, 10, 8, 7, 2}, 1.0f, 1.0f);
    return v;
}

// MA 0x00049b20
std::vector<ShapeVertex> shapeGridVertices(const ProcShape& shape, std::int32_t cols, std::int32_t rows,
                                           bool flip) {
    std::vector<ShapeVertex> out;
    if (rows < 0 || cols < 0)
        return out;
    out.reserve(static_cast<std::size_t>(cols + 1) * static_cast<std::size_t>(rows + 1));
    for (std::int32_t row = 0; row <= rows; ++row) {
        const float colsF = static_cast<float>(cols);
        // FILD row, FIDIV rows: one division, rounded once.
        const float v = static_cast<float>(static_cast<X87>(row) / static_cast<X87>(rows));
        for (std::int32_t col = 0; col <= cols; ++col) {
            ShapeVertex vertex;
            const float u = static_cast<float>(static_cast<X87>(col) / static_cast<X87>(colsF));
            shape.samplePosition(u, v, &vertex.position);
            shape.sampleNormal(u, v, &vertex.normal);
            if (flip) {
                // Times -1.0f (0x002e8dc4), each stored.
                vertex.normal.x = static_cast<float>(static_cast<X87>(vertex.normal.x) * -1.0f);
                vertex.normal.y = static_cast<float>(static_cast<X87>(vertex.normal.y) * -1.0f);
                vertex.normal.z = static_cast<float>(static_cast<X87>(vertex.normal.z) * -1.0f);
            }
            vertex.v = v;
            vertex.u = u;
            out.push_back(vertex);
        }
    }
    return out;
}

// MA 0x00049c60
std::vector<std::uint16_t> shapeGridIndices(std::int32_t cols, std::int32_t rows, std::int32_t baseVertex,
                                            bool flip) {
    std::vector<std::uint16_t> out;
    std::int32_t rowStart = 0;
    for (std::int32_t row = 0; row < rows; ++row) {
        const auto here = static_cast<std::uint16_t>(rowStart + baseVertex);
        const auto next = static_cast<std::uint16_t>(here + cols + 1);
        for (std::int32_t col = 0; col < cols; ++col) {
            const auto c = static_cast<std::uint16_t>(col);
            if (!flip) {
                for (const std::uint16_t i :
                     {std::uint16_t(here + c), std::uint16_t(here + c + 1), std::uint16_t(next + c),
                      std::uint16_t(next + c), std::uint16_t(here + c + 1), std::uint16_t(next + c + 1)})
                    out.push_back(i);
            } else {
                for (const std::uint16_t i :
                     {std::uint16_t(next + c), std::uint16_t(here + c + 1), std::uint16_t(here + c),
                      std::uint16_t(next + c + 1), std::uint16_t(here + c + 1), std::uint16_t(next + c)})
                    out.push_back(i);
            }
        }
        rowStart += cols + 1;
    }
    return out;
}

// MA 0x0004a250
MaterialRenderState colorMaterialState(const MaterialRenderState& own, std::uint8_t alpha) {
    MaterialRenderState state = own;
    state.bits |= 0x3u | 0x100u;
    state.mask |= 0x1u | 0x10u | 0x4u | 0x2u;
    state.bits &= ~0x40u;
    state.bits |= 0x20u;
    if (alpha == 0xff) {
        state.bits = (state.bits & ~0x18u) | 0x4u | MaterialRenderState::kZWrite;
        state.mask |= MaterialRenderState::kZWriteSet;
    } else {
        state.bits = ((state.bits & ~0x14u) | 0x8u) & ~MaterialRenderState::kZWrite;
        state.mask |= MaterialRenderState::kZWriteSet;
        // An inlined SetAlpha: alpha/255 when in [0, 1].
        const X87 a = static_cast<X87>(alpha) * kInverse255;
        if (!(a < 0.0) && !(a > 1.0)) {
            state.mask |= MaterialRenderState::kAlphaSet;
            state.alpha = static_cast<float>(a);
        }
    }
    return state;
}

// MA 0x0004a3d0
Mat44 obbWorldMatrix(const Obb& box) {
    Mat44 m;
    for (auto& row : m.m)
        for (float& c : row)
            c = 0.0f;
    for (int r = 0; r < 3; ++r) {
        m.m[r][0] = box.axis[r].x;
        m.m[r][1] = box.axis[r].y;
        m.m[r][2] = box.axis[r].z;
    }
    m.scaleRows(box.extent);
    m.m[3][0] = box.center.x;
    m.m[3][1] = box.center.y;
    m.m[3][2] = box.center.z;
    m.m[3][3] = 1.0f;
    return m;
}

} // namespace ma::engine
