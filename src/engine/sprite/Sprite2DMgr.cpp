#include "engine/sprite/Sprite2DMgr.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/render/mgTexture.h"

#include <cstring>

namespace ma::engine {

namespace {

Sprite2DMgr* g_instance = nullptr; // 0x0035128c

// The vertex lock of every 2D call: Lock(2).
constexpr std::uint32_t kLockFlags = 2;

// The fields the 2D calls write into a locked vertex: rhw only where the
// original writes it (the one-pixel lines and the polylines write 0, the
// others leave the mesh's value).
void writeVertex(void* base, std::size_t index, const SpriteVertex& v, bool writeRhw) {
    auto* dst = static_cast<std::byte*>(base) + index * sizeof(SpriteVertex);
    std::memcpy(dst + 0x00, &v.x, 4);
    std::memcpy(dst + 0x04, &v.y, 4);
    std::memcpy(dst + 0x08, &v.z, 4);
    if (writeRhw)
        std::memcpy(dst + 0x0c, &v.rhw, 4);
    std::memcpy(dst + 0x10, &v.color, 4);
}

void writeTexVertex(void* base, std::size_t index, const SpriteTexVertex& v) {
    auto* dst = static_cast<std::byte*>(base) + index * sizeof(SpriteTexVertex);
    std::memcpy(dst + 0x00, &v.x, 4);
    std::memcpy(dst + 0x04, &v.y, 4);
    std::memcpy(dst + 0x08, &v.z, 4);
    std::memcpy(dst + 0x10, &v.color, 4);
    std::memcpy(dst + 0x14, &v.u, 4);
    std::memcpy(dst + 0x18, &v.v, 4);
}

// (float)int: FILD, then the store rounds.
float intToFloat(std::int32_t v) {
    return static_cast<float>(static_cast<X87>(v));
}

// The pixel-centre move of the quads (0x002e9e64, 0.5f).
constexpr float kHalf = 0.5f;

} // namespace

// MA 0x00048a20 Sprite2DMgr::Sprite2DMgr
Sprite2DMgr::Sprite2DMgr()
    : m_layers{Sprite2DLayer(0x10, &createSolidQuadForPool), // MA 0x00047470
               Sprite2DLayer(500, &createSpriteQuadForPool), // MA 0x00047480
               Sprite2DLayer(0x10, &createLineLoopForPool),  // MA 0x00047490
               Sprite2DLayer(0x10, &createLineForPool)} {    // MA 0x000474a0
    g_instance = this;
}

// MA 0x00048ae0
Sprite2DMgr::~Sprite2DMgr() {
    if (m_attachCount > 0)
        releaseMeshes();
    if (g_instance == this)
        g_instance = nullptr;
}

Sprite2DMgr* Sprite2DMgr::current() {
    return g_instance;
}

// MA 0x000111d0 SpriteBatch::Get
Sprite2DMgr* Sprite2DMgr::get() {
    if (g_instance == nullptr)
        new Sprite2DMgr(); // the constructor sets g_instance
    return g_instance;
}

void Sprite2DMgr::releaseMeshes() {
    m_layers[0].releaseAll(); // MA 0x00047970
    m_layers[1].releaseAll(); // MA 0x00047970
    if (m_lineMesh != nullptr) {
        if (m_lineMesh != nullptr)
            m_lineMesh->release(); // slot 29
        m_lineMesh = nullptr;
    }
    m_layers[2].releaseAll(); // MA 0x00047970
    m_layers[3].releaseAll(); // MA 0x00047970
}

// MA 0x00048bf0
bool Sprite2DMgr::attach(mgD3DRenderer* renderer) {
    const std::int32_t count = m_attachCount++;
    if (count + 1 < 2) {
        m_renderer = renderer;
        m_layers[0].fill();                           // MA 0x00047690
        m_layers[1].fill();                           // MA 0x00047690
        m_lineMesh = makeSpritePointMesh(m_renderer); // MA 0x00047180
        m_layers[2].fill();                           // MA 0x00047690
        m_layers[3].fill();                           // MA 0x00047690
    }
    return true;
}

// MA 0x00048e50
bool Sprite2DMgr::detach() {
    const std::int32_t count = --m_attachCount;
    if (count > 0)
        return false;
    releaseMeshes();
    // The singleton is deleted (normally this one).
    if (g_instance != nullptr)
        delete g_instance;
    return true;
}

// MA 0x00048960 Sprite2DMgr::FlushAll
void Sprite2DMgr::flushAll() {
    for (Sprite2DLayer& layer : m_layers)
        layer.recycleAll(); // MA 0x00047890
}

void Sprite2DMgr::setColorBlend(MaterialRenderState& state, std::uint8_t alpha) {
    state.mask |= MaterialRenderState::kBlendSet;
    if (alpha == 0xff)
        state.bits = (state.bits & ~0x18u) | 0x4u | MaterialRenderState::kZWrite;
    else
        state.bits = ((state.bits & ~0x14u) | 0x8u) & ~MaterialRenderState::kZWrite;
    state.mask |= MaterialRenderState::kZWriteSet;
}

bool Sprite2DMgr::drawWithColorBlend(mgMesh* mesh, std::uint8_t alpha, bool releaseBeforeDraw) {
    mgMaterialBase* own = nullptr;
    if (mesh != nullptr)
        mesh->material((&own)); // slot 10
    if (own != nullptr) {
        MaterialRenderState state = *own->renderState();
        setColorBlend(state, alpha);
        own->setRenderState(state);
        if (releaseBeforeDraw) {
            own->release();
            own = nullptr;
        }
    }
    const bool drawn = m_renderer != nullptr && m_renderer->drawMesh(mesh);
    if (own != nullptr)
        own->release();
    return drawn;
}

// MA 0x00047a20 Sprite2DMgr::DrawRect
bool Sprite2DMgr::drawRect(const std::int32_t* rect, const ColorBytes& color, mgMaterialBase* material) {
    m_rectMesh = m_layers[0].acquire(); // MA 0x000476e0
    if (m_rectMesh == nullptr)          // OpenMA: the pools are pending
        return false;
    VertexGroup* vertices = nullptr;
    if (m_rectMesh != nullptr)
        m_rectMesh->vertexData((&vertices)); // slot 8
    m_rectVertices = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (m_rectVertices != nullptr) {
        const std::array<SpriteVertex, 4> v = rectVertices(rect, packColor(color), m_z);
        for (std::size_t i = 0; i < v.size(); ++i)
            writeVertex(m_rectVertices, i, v[i], false);
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    m_rectVertices = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9

    mgMaterialBase* own = nullptr;
    if (m_rectMesh != nullptr)
        m_rectMesh->material((&own)); // slot 10
    if (material != nullptr) {
        if (m_rectMesh != nullptr)
            m_rectMesh->setMaterial(material); // slot 6
    } else if (own != nullptr) {
        MaterialRenderState state = *own->renderState();
        setColorBlend(state, color[3]);
        own->setRenderState(state);
    }
    const bool drawn = m_renderer != nullptr && m_renderer->drawMesh(m_rectMesh);
    if (material != nullptr)
        if (m_rectMesh != nullptr)
            m_rectMesh->setMaterial(own); // slot 6
    if (own != nullptr)
        own->release();
    return drawn;
}

// MA 0x00047c00 Sprite2DMgr::DrawQuad
bool Sprite2DMgr::drawQuad(mgMaterialBase* material, float u0, float v0, float u1, float v1,
                           const Point2& topRight, const Point2& topLeft, const Point2& bottomRight,
                           const Point2& bottomLeft, std::uint32_t color) {
    m_quadMesh = m_layers[1].acquire(); // MA 0x000476e0
    if (m_quadMesh == nullptr)
        return false;
    VertexGroup* vertices = nullptr;
    if (m_quadMesh != nullptr)
        m_quadMesh->vertexData((&vertices)); // slot 8
    m_quadVertices = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (m_quadVertices != nullptr) {
        const std::array<SpriteTexVertex, 4> v =
            quadVertices(u0, v0, u1, v1, topRight, topLeft, bottomRight, bottomLeft, color, m_z);
        for (std::size_t i = 0; i < v.size(); ++i)
            writeTexVertex(m_quadVertices, i, v[i]);
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    m_quadVertices = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9

    mgMaterialBase* own = nullptr;
    if (m_quadMesh != nullptr)
        m_quadMesh->material((&own)); // slot 10
    if (m_quadMesh != nullptr)
        m_quadMesh->setMaterial(material); // slot 6
    const bool drawn = m_renderer != nullptr && m_renderer->drawMesh(m_quadMesh);
    if (m_quadMesh != nullptr)
        m_quadMesh->setMaterial(own); // slot 6
    if (own != nullptr)
        own->release();
    return drawn;
}

// MA 0x00047dc0
bool Sprite2DMgr::drawRotatedQuad(mgMaterialBase* material, float u0, float v0, float u1, float v1,
                                  const std::int32_t* rect, std::uint32_t color, float angle) {
    Vec3 topRight;
    Vec3 topLeft;
    Vec3 bottomRight;
    Vec3 bottomLeft;
    rotatedRectCorners(rect, angle, &topRight, &topLeft, &bottomRight, &bottomLeft); // MA 0x00046f60
    return drawQuad(material, u0, v0, u1, v1, {topRight.x, topRight.y}, {topLeft.x, topLeft.y},
                    {bottomRight.x, bottomRight.y}, {bottomLeft.x, bottomLeft.y}, color);
}

// MA 0x00047e40
bool Sprite2DMgr::drawThickLine(const Point2& p0, const Point2& p1, const ColorBytes& color,
                                std::int32_t width) {
    std::array<SpriteVertex, 4> v;
    if (!thickLineVertices(p0, p1, packColor(color), width, m_z, &v))
        return false;
    m_rectMesh = m_layers[0].acquire(); // MA 0x000476e0
    if (m_rectMesh == nullptr)
        return false;
    VertexGroup* vertices = nullptr;
    if (m_rectMesh != nullptr)
        m_rectMesh->vertexData((&vertices)); // slot 8
    m_rectVertices = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (m_rectVertices != nullptr) {
        for (std::size_t i = 0; i < v.size(); ++i)
            writeVertex(m_rectVertices, i, v[i], false);
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    m_rectVertices = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9
    return drawWithColorBlend(m_rectMesh, color[3], true);
}

// MA 0x000480a0
bool Sprite2DMgr::drawThickFrame(const std::int32_t* rect, const ColorBytes& color, std::int32_t width) {
    const auto f = [](X87 v) { return static_cast<float>(v); };
    // The width stays on the x87 stack as FILD loaded it (exact); its half,
    // the left, right, top and bottom edges are stored as floats, the right
    // and bottom ones as FILD of the size plus the stored left or top.
    const X87 widthF = static_cast<X87>(width);
    const float half = f(static_cast<X87>(kHalf) * widthF);
    const float left = intToFloat(rect[0]);
    const float right = f(static_cast<X87>(rect[2]) + left);
    const float top = intToFloat(rect[1]);
    const float bottom = f(static_cast<X87>(rect[3]) + top);
    // The left and right edges run from width below the top to width above
    // the bottom; the top and bottom ones across the whole width.
    drawThickLine({f(static_cast<X87>(left) + half), f(widthF + top)},
                  {f(static_cast<X87>(left) + half), f(static_cast<X87>(bottom) - widthF)}, color, width);
    drawThickLine({f(static_cast<X87>(right) - half), f(widthF + top)},
                  {f(static_cast<X87>(right) - half), f(static_cast<X87>(bottom) - widthF)}, color, width);
    drawThickLine({left, f(static_cast<X87>(top) + half)}, {right, f(static_cast<X87>(top) + half)}, color,
                  width);
    drawThickLine({left, f(static_cast<X87>(bottom) - half)}, {right, f(static_cast<X87>(bottom) - half)},
                  color, width);
    return true;
}

// MA 0x000481e0
bool Sprite2DMgr::drawTexturedRect(mgTexture* texture, float u0, float v0, float u1, float v1,
                                   const std::int32_t* rect, std::uint32_t color, std::int32_t blend) {
    m_quadMesh = m_layers[1].acquire(); // MA 0x000476e0
    if (m_quadMesh == nullptr)
        return false;
    VertexGroup* vertices = nullptr;
    if (m_quadMesh != nullptr)
        m_quadMesh->vertexData((&vertices)); // slot 8
    m_quadVertices = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (m_quadVertices != nullptr) {
        const std::array<SpriteTexVertex, 4> v = texturedRectVertices(u0, v0, u1, v1, rect, color, m_z);
        for (std::size_t i = 0; i < v.size(); ++i)
            writeTexVertex(m_quadVertices, i, v[i]);
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    m_quadVertices = nullptr;
    if (vertices != nullptr)
        vertices->release(); // slot 9

    mgMaterialBase* own = nullptr;
    if (m_quadMesh != nullptr)
        m_quadMesh->material((&own)); // slot 10
    MaterialTextureBinding binding;
    binding.texture = texture;
    binding.flag = true;
    bool drawn = false;
    if (own != nullptr) {
        own->setTexture(binding);
        own->setRenderState(texturedRectState(*own->renderState(), blend, color));
    }
    drawn = m_renderer != nullptr && m_renderer->drawMesh(m_quadMesh);
    if (own != nullptr) {
        binding.texture = nullptr;
        own->setTexture(binding);
        own->release();
    }
    return drawn;
}

// MA 0x00048470
bool Sprite2DMgr::drawLine(const Point2& p0, const Point2& p1, const ColorBytes& color) {
    m_thinLineMesh = m_layers[3].acquire(); // MA 0x000476e0
    if (m_thinLineMesh == nullptr)
        return false;
    VertexGroup* vertices = nullptr;
    if (m_thinLineMesh != nullptr)
        m_thinLineMesh->vertexData((&vertices)); // slot 8
    void* locked = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (locked != nullptr) {
        const std::uint32_t packed = packColor(color);
        writeVertex(locked, 0, {p0.x, p0.y, m_z, 0.0f, packed}, true);
        writeVertex(locked, 1, {p1.x, p1.y, m_z, 0.0f, packed}, true);
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    if (vertices != nullptr)
        vertices->release(); // slot 9
    return drawWithColorBlend(m_thinLineMesh, color[3], true);
}

// MA 0x000485b0
bool Sprite2DMgr::drawPolyline(const Point2* points, std::int32_t count, const ColorBytes& color) {
    if (count < 2)
        return false;
    m_polylineMesh = m_layers[2].acquire(); // MA 0x000476e0
    if (m_polylineMesh == nullptr)
        return false;
    VertexGroup* vertices = nullptr;
    if (m_polylineMesh != nullptr)
        m_polylineMesh->vertexData((&vertices)); // slot 8
    if (count > (vertices != nullptr ? vertices->count() : 0) + 1) {
        if (vertices != nullptr)
            vertices->release(); // slot 9
        vertices = nullptr;
        if (m_renderer != nullptr)
            m_renderer->createVertexGroup(0x29, count + 1, 0, &vertices);
        if (m_polylineMesh != nullptr)
            m_polylineMesh->setVertexData(vertices); // slot 4
    }
    void* locked = (vertices != nullptr ? vertices->lock(kLockFlags) : nullptr);
    if (locked != nullptr) {
        const std::uint32_t packed = packColor(color);
        for (std::int32_t i = 0; i < count; ++i)
            writeVertex(locked, static_cast<std::size_t>(i), {points[i].x, points[i].y, m_z, 0.0f, packed},
                        true);
        // The first vertex again, closing the line.
        std::memcpy(static_cast<std::byte*>(locked) + static_cast<std::size_t>(count) * sizeof(SpriteVertex),
                    locked, sizeof(SpriteVertex));
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (m_polylineMesh != nullptr)
        m_polylineMesh->setVertexRange(0, (count + 1)); // slot 18
    if (m_polylineMesh != nullptr)
        m_polylineMesh->setIndexRange(0, (count * 2)); // slot 22
    return drawWithColorBlend(m_polylineMesh, color[3], true);
}

// MA 0x00048780
bool Sprite2DMgr::drawFrame(const std::int32_t* rect, const ColorBytes& color) {
    const float left = intToFloat(rect[0]);
    const float top = intToFloat(rect[1]);
    const float right = intToFloat(rect[2] + rect[0]);
    const float bottom = intToFloat(rect[3] + rect[1]);
    const Point2 corners[5] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}, {left, top}};
    drawPolyline(corners, 5, color);
    return false;
}

// MA 0x00048810
bool Sprite2DMgr::drawCircleSegments(const Point2& center, std::int32_t radius, std::uint32_t segments,
                                     const ColorBytes& color) {
    if (segments < 3 || radius < 1)
        return false;
    const std::vector<Point2> points = circlePoints(center, radius, segments);
    return drawPolyline(points.data(), static_cast<std::int32_t>(segments + 1), color);
}

// MA 0x00048e00
bool Sprite2DMgr::drawCircle(const Point2& center, std::int32_t radius, const ColorBytes& color) {
    if (radius < 1)
        return false;
    return drawCircleSegments(center, radius, circleSegments(radius), color);
}

// MA 0x00048c40 Sprite2DMgr::DrawImage
bool Sprite2DMgr::drawImage(mgMaterialBase* material, float u0, float v0, float u1, float v1,
                            const std::int32_t* rect, std::uint32_t color) {
    // FILD of x and y stay on the stack: the far edges are the exact sums
    // (size + x) + 1.0f (0x002e8dc0), each stored once.
    const float left = intToFloat(rect[0]);
    const float top = intToFloat(rect[1]);
    const auto f = [](X87 v) { return static_cast<float>(v); };
    const float bottom = f(static_cast<X87>(rect[3]) + static_cast<X87>(rect[1]) + 1.0);
    const float right = f(static_cast<X87>(rect[2]) + static_cast<X87>(rect[0]) + 1.0);
    return drawQuad(material, u0, v0, u1, v1, {right, top}, {left, top}, {right, bottom}, {left, bottom},
                    color);
}

// MA 0x00048d00
bool Sprite2DMgr::drawTexture(mgTexture* texture, const std::int32_t* source, const std::int32_t* rect,
                              std::uint32_t color, std::int32_t blend) {
    std::int32_t width = 0;
    std::int32_t height = 0;
    texture->getSize(&width, &height);
    const bool linear = texture->isLinear();
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 0.0f;
    float v1 = 0.0f;
    if (linear) {
        u0 = intToFloat(source[0]);
        v0 = intToFloat(source[1]);
        u1 = intToFloat(source[2] + source[0]);
        v1 = intToFloat(source[3] + source[1]);
    } else {
        u0 = static_cast<float>(static_cast<X87>(source[0]) / static_cast<X87>(width));
        v0 = static_cast<float>(static_cast<X87>(source[1]) / static_cast<X87>(height));
        u1 = static_cast<float>(static_cast<X87>(source[2] + source[0]) / static_cast<X87>(width));
        v1 = static_cast<float>(static_cast<X87>(source[3] + source[1]) / static_cast<X87>(height));
    }
    return drawTexturedRect(texture, u0, v0, u1, v1, rect, color, blend);
}

// The vertex builders.

// MA 0x00047a20
std::array<SpriteVertex, 4> rectVertices(const std::int32_t* rect, std::uint32_t color, float z) {
    std::array<SpriteVertex, 4> v;
    v[0].x = intToFloat(rect[0]);
    v[0].y = intToFloat(rect[1]);
    v[0].z = z;
    v[0].color = color;
    v[1].x = intToFloat(rect[2] + rect[0]);
    v[1].y = v[0].y;
    v[1].z = z;
    v[1].color = v[0].color;
    v[2].x = v[0].x;
    v[2].y = intToFloat(rect[3] + rect[1]);
    v[2].z = z;
    v[2].color = v[0].color;
    v[3].x = v[1].x;
    v[3].y = v[2].y;
    v[3].z = z;
    v[3].color = v[0].color;
    return v;
}

// MA 0x00047c00
std::array<SpriteTexVertex, 4> quadVertices(float u0, float v0, float u1, float v1, const Point2& topRight,
                                            const Point2& topLeft, const Point2& bottomRight,
                                            const Point2& bottomLeft, std::uint32_t color, float z) {
    const auto moved = [](float c) { return static_cast<float>(static_cast<X87>(c) - kHalf); };
    std::array<SpriteTexVertex, 4> v;
    v[0] = {moved(topLeft.x), moved(topLeft.y), z, 0.0f, color, u0, v0};
    v[1] = {moved(topRight.x), moved(topRight.y), z, 0.0f, color, u1, v0};
    v[2] = {moved(bottomLeft.x), moved(bottomLeft.y), z, 0.0f, color, u0, v1};
    v[3] = {moved(bottomRight.x), moved(bottomRight.y), z, 0.0f, color, u1, v1};
    return v;
}

// MA 0x00047e40
bool thickLineVertices(const Point2& p0, const Point2& p1, std::uint32_t color, std::int32_t width, float z,
                       std::array<SpriteVertex, 4>* out) {
    const float half = static_cast<float>(static_cast<X87>(width) * static_cast<X87>(kHalf));
    if (width < 1)
        return false;
    const float dx = static_cast<float>(static_cast<X87>(p1.x) - p0.x);
    const X87 dyWide = static_cast<X87>(p1.y) - p0.y;
    const float dy = static_cast<float>(dyWide); // FST: the unrounded value stays in use
    const X87 lengthSquared = dyWide * dy + static_cast<X87>(dx) * dx;
    const X87 inverse = 1.0 / math::sqrtClamped(static_cast<float>(lengthSquared));
    // The offsets across the line: along x unrounded, along y stored.
    const X87 nx = static_cast<X87>(dy) * half * inverse;
    const float ny = static_cast<float>(static_cast<X87>(dx) * half * inverse);
    const auto f = [](X87 v) { return static_cast<float>(v); };
    (*out)[0] = {f(p0.x - nx), f(static_cast<X87>(ny) + p0.y), z, 0.0f, color};
    (*out)[1] = {f(nx + p0.x), f(static_cast<X87>(p0.y) - ny), z, 0.0f, color};
    (*out)[2] = {f(p1.x - nx), f(static_cast<X87>(ny) + p1.y), z, 0.0f, color};
    (*out)[3] = {f(nx + p1.x), f(static_cast<X87>(p1.y) - ny), z, 0.0f, color};
    return true;
}

// MA 0x000481e0
std::array<SpriteTexVertex, 4> texturedRectVertices(float u0, float v0, float u1, float v1,
                                                    const std::int32_t* rect, std::uint32_t color, float z) {
    const auto moved = [](std::int32_t c) { return static_cast<float>(static_cast<X87>(c) - kHalf); };
    std::array<SpriteTexVertex, 4> v;
    v[0] = {moved(rect[0]), moved(rect[1]), z, 0.0f, color, u0, v0};
    v[1] = {moved(rect[2] + rect[0]), v[0].y, z, 0.0f, color, u1, v0};
    v[2] = {v[0].x, moved(rect[3] + rect[1]), z, 0.0f, color, u0, v1};
    v[3] = {v[1].x, v[2].y, z, 0.0f, color, u1, v1};
    return v;
}

// MA 0x000481e0: the state switch.
MaterialRenderState texturedRectState(const MaterialRenderState& own, std::int32_t blend,
                                      std::uint32_t color) {
    MaterialRenderState state = own;
    std::int32_t mode = blend;
    if (blend == 1 || blend == 2) {
        state.bits |= 0x100;
        state.mask |= 0x10;
        state.bits &= ~MaterialRenderState::kZWrite;
        state.mask |= 0x100;
        if (blend == 2)
            mode = (color >> 24) == 0xff ? 1 : 2;
    }
    state.setBlend(mode);
    state.bits = (state.bits & ~0x2u) | 0x1u;
    state.mask |= 0x1;
    return state;
}

// MA 0x00048810
std::vector<Point2> circlePoints(const Point2& center, std::int32_t radius, std::uint32_t segments) {
    std::vector<Point2> points(static_cast<std::size_t>(segments) + 1);
    // FILD of the count read as signed, 2^32 (0x002e98bc) added when negative.
    const X87 count = static_cast<X87>(segments);
    const float step = static_cast<float>(static_cast<X87>(math::kTwoPiF) / count);
    float angle = math::kHalfPiF;
    const float radiusF = intToFloat(radius);
    for (std::uint32_t i = 0; i < segments; ++i) {
        points[i].x = static_cast<float>(math::cos(angle) * radiusF + center.x);
        points[i].y = static_cast<float>(math::sin(angle) * radiusF + center.y);
        angle = static_cast<float>(static_cast<X87>(angle) + step);
    }
    points[segments] = points[0];
    return points;
}

// MA 0x00048e00
std::uint32_t circleSegments(std::int32_t radius) {
    // ftol((radius - 20) * 0.1f (0x002e8678)), at least 0, plus 20.
    const std::int32_t extra = ftol32(static_cast<X87>(radius - 0x14) * static_cast<X87>(0.1f));
    return static_cast<std::uint32_t>((extra < 0 ? 0 : extra) + 0x14);
}

} // namespace ma::engine
