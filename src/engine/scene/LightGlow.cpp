#include "engine/scene/LightGlow.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/IndexData.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/render/mgTexture.h"
#include "engine/render/mgVertexShader.h"
#include "fmt/IniFile.h"

#include <string>

namespace ma::engine {

namespace {

mgMesh* g_glowQuad = nullptr;            // 0x3683e4
LightGlowShader* g_glowShader = nullptr; // 0x3683e8
// MA 0x003683ec: compared with a glow's material to choose the draw; never
// written, so it stays null.
const mgMaterialBase* const g_noMaterial = nullptr;

// MA 0x002ecc68, 0x002ecc64, 0x002ecc60: the dynamic glow's roll range (in
// radii), roll rate and scale rate per unit of distance.
constexpr float kRollRangeRadii = 50.0f;
constexpr float kRollPerDistance = 0.025f;
constexpr float kScalePerDistance = 0.013333334f;
// MA 0x002e97f4 (1 / 255)
constexpr float kByteToUnit = 0.003921569f;

} // namespace

// --- LightGlowShader ----------------------------------------------------------------------

// MA 0x0005c810 LightGlowShader::LightGlowShader
LightGlowShader::LightGlowShader() {
    m_fvf = kFvf;
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    mgVertexShader* shader = nullptr;
    // OpenMA: no renderer (tests, or after shutdown) makes no program.
    if (renderer != nullptr)
        shader = renderer->createVertexShaderFromFvf(kFvf, embeddedVertexProgram(kProgram)); // slot 59
    setShader(shader);                                                                       // MA 0x00035990
    if (shader != nullptr)
        shader->release();
}

// MA 0x0005c700 (the body), MA 0x0005c780 (slot 0)
LightGlowShader::~LightGlowShader() = default;

// MA 0x0005c8b0
bool LightGlowShader::clone(VertexShaderRef** out) {
    auto* copy = new LightGlowShader();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x0005c710. Called only with glow shaders (Clone).
bool LightGlowShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& glow = static_cast<const LightGlowShader&>(other);
    m_matrix = glow.m_matrix;
    for (int i = 0; i < 4; ++i)
        m_color[i] = glow.m_color[i];
    return true;
}

// MA 0x0005c7a0
void LightGlowShader::setColor(std::uint32_t argb) {
    m_color[0] = static_cast<float>(static_cast<X87>((argb >> 16) & 0xffu) * kByteToUnit);
    m_color[1] = static_cast<float>(static_cast<X87>((argb >> 8) & 0xffu) * kByteToUnit);
    m_color[2] = static_cast<float>(static_cast<X87>(argb & 0xffu) * kByteToUnit);
    m_color[3] = static_cast<float>(static_cast<X87>(argb >> 24) * kByteToUnit);
}

// MA 0x0005c970
bool LightGlowShader::apply() {
    mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620 Renderer::Get
    if (renderer == nullptr)                        // OpenMA: see the constructor
        return true;
    mgD3DCamera* camera = renderer->activeCamera(); // slot 37
    if (camera == nullptr)                          // OpenMA: the original draws with a camera
        return true;
    Mat44 m = m_matrix * *camera->viewProjectionMatrix(); // camera slot 17, MA 0x001f6830
    m.transpose();                                        // MA 0x001f6520
    renderer->setVertexShaderConstant(0, &m, 4);          // slot 60
    renderer->setVertexShaderConstant(16, m_color, 1);
    return true;
}

// --- the shared quad -----------------------------------------------------------------------

// MA 0x0005bf30
mgMesh* glowQuadMesh(float width, float height, mgD3DRenderer* renderer) {
    if (g_glowQuad != nullptr) {
        g_glowQuad->addRef(); // mesh slot 28
        return g_glowQuad;
    }
    if (renderer == nullptr) // OpenMA: a glow without a renderer (tests)
        return nullptr;
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(0x1001, 4, 0, &vertices); // slot 11
    // Four points with one UV set (x, y, z, u, v), from (w, h) at UV (0, 1)
    // to (-w, -h) at UV (1, 0).
    // OpenMA: no group is made while the vertex buffer pool (unit E05) is
    // pending.
    float* v = vertices != nullptr ? static_cast<float*>(vertices->lock(2)) : nullptr; // slot 2
    if (v != nullptr) {
        const float minusW = -width;
        const float minusH = -height;
        const float quad[20] = {width, height, 0.0f, 0.0f, 1.0f, minusW, height, 0.0f, 1.0f, 1.0f,
                                width, minusH, 0.0f, 0.0f, 0.0f, minusW, minusH, 0.0f, 1.0f, 0.0f};
        for (int i = 0; i < 20; ++i)
            v[i] = quad[i];
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    const std::uint16_t indices[6] = {0, 1, 2, 3, 2, 1};
    IndexList* list = nullptr;
    renderer->createIndexList(6, indices, &list); // slot 12
    mgMesh* mesh = nullptr;
    renderer->createMesh(0, vertices, list, nullptr, &mesh); // slot 8
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (list != nullptr)
        list->release(); // slot 7
    g_glowQuad = mesh;
    if (mesh != nullptr) {                   // OpenMA: the original uses the mesh unchecked
        mesh->addRef();                      // mesh slot 28
        mesh->setVertexShader(g_glowShader); // mesh slot 7
    }
    return mesh;
}

mgMesh* LightGlow::sharedQuad() {
    return g_glowQuad;
}

LightGlowShader* LightGlow::sharedShader() {
    return g_glowShader;
}

// OpenMA (see the header).
void LightGlow::releaseSharedQuad() {
    mgMesh* quad = g_glowQuad;
    g_glowQuad = nullptr;
    if (quad != nullptr)
        quad->release(); // mesh slot 29
}

// OpenMA (see the header).
void LightGlow::forgetShared() {
    g_glowQuad = nullptr;
    g_glowShader = nullptr;
}

// --- LightGlow -------------------------------------------------------------------------------

// MA 0x0005c080 LightGlow::LightGlow
LightGlow::LightGlow() {
    if (g_glowShader == nullptr)
        g_glowShader = new LightGlowShader(); // a 0x60-byte block of the shader heap
    g_glowShader->addRef();                   // slot 2
}

// MA 0x0005c6e0 LightGlow::CopyConstruct, MA 0x0005c1a0
LightGlow::LightGlow(const LightGlow& other)
    : m_renderer(other.m_renderer), m_enabled(other.m_enabled), m_facing(other.m_facing),
      m_dynamic(other.m_dynamic), m_scale(other.m_scale), m_maxScale(other.m_maxScale),
      m_radius(other.m_radius) {
    m_color[2] = other.m_color[2];
    m_color[1] = other.m_color[1];
    m_color[0] = other.m_color[0];
    m_color[3] = other.m_color[3];
    m_quad = glowQuadMesh(2.0f, 2.0f, m_renderer);
    m_material = other.m_material;
    if (m_material != nullptr)
        m_material->addRef(); // slot 13
    g_glowShader->addRef();
}

// MA 0x0005bec0 LightGlow::~LightGlow
LightGlow::~LightGlow() {
    if (m_material != nullptr) {
        m_material->release(); // slot 14
        m_material = nullptr;
    }
    if (m_quad != nullptr) {
        m_quad->release(); // mesh slot 29
        m_quad = nullptr;
    }
    if (g_glowShader->release() == 0) // slot 3
        g_glowShader = nullptr;
}

// MA 0x0005bf10
X87 LightGlow::maxRadius() const {
    if (!m_dynamic)
        return m_radius;
    return static_cast<X87>(m_radius) * m_maxScale;
}

// MA 0x0005c160 LightGlow::GetColor
void LightGlow::color(std::uint8_t* bgra) const {
    bgra[2] = m_color[2];
    bgra[1] = m_color[1];
    bgra[0] = m_color[0];
    bgra[3] = m_color[3];
}

// MA 0x0005c180
bool LightGlow::makeQuad() {
    m_quad = glowQuadMesh(2.0f, 2.0f, m_renderer);
    return m_quad != nullptr;
}

// MA 0x0005c4f0 LightGlow::Load
bool LightGlow::load(fmt::IniFile& ini, float version, mgD3DRenderer* renderer) {
    (void)version;
    mgMaterialBase* material = nullptr;
    mgTexture* texture = nullptr;
    MaterialRenderState state;
    state.construct();              // MA 0x0003d530
    MaterialTextureBinding binding; // MA 0x00033720: no texture, the flag set
    m_renderer = renderer;
    ini.getBool("light_glow_facing", m_facing);
    ini.getBool("light_glow_dynamic", m_dynamic);
    ini.scan("light_glow_maxscale", " %f", &m_maxScale);
    std::string map;
    // A missing radius or map is reported (MA 0x00011a10, compiled out).
    if (ini.scan("light_glow_radius", " %f", &m_radius) != 0 &&
        ini.scan("light_glow_map", " \"%[^\"]", &map) != 0) {
        int red = 0;
        int green = 0;
        int blue = 0;
        if (ini.scan("light_glow_color", " %i, %i, %i", &red, &green, &blue) == 3) {
            m_color[2] = static_cast<std::uint8_t>(red);
            m_color[1] = static_cast<std::uint8_t>(green);
            m_color[0] = static_cast<std::uint8_t>(blue);
            m_color[3] = 0x80;
        }
        // OpenMA: no renderer (tests) loads no map.
        if (renderer != nullptr && renderer->findTexture(map.c_str(), &texture) && // slot 16
            renderer->createMaterial(1, &material)) {                              // slot 13, BASE
            binding.texture = texture;
            material->setTexture(binding); // slot 15
            state.setDefaults();           // MA 0x0003d550
            // Additive blending (bits 4:2 = 3), no z writes, the shading
            // field 1, two-sided; the mask gets those four fields.
            state.bits = ((((state.bits & ~0x10u) | 0xcu) & ~0x400u) & ~0x2u) | 0x1u | 0x200u;
            state.mask |= 0x2u | 0x100u | 0x1u | 0x20u;
            material->setRenderState(state); // slot 4
            if (makeQuad()) {
                texture->release(); // slot 10
                m_enabled = true;
                m_material = material;
                return true;
            }
        }
    }
    if (material != nullptr) {
        material->release(); // slot 14
        // OpenMA: the original keeps the released material at +0x18, which
        // the destructor releases again; OpenMA forgets it.
    }
    m_material = nullptr;
    return false;
}

// MA 0x0005c220 LightGlow::Render: the quad's matrix, its colour, then the
// quad drawn with the glow's material (mesh slot 6, set for the draw only).
bool LightGlow::render(const Vec3& position, const Mat44& world, mgD3DRenderer* renderer) {
    if (!m_enabled)
        return true;
    // OpenMA: a glow copied without a quad (no renderer, or no vertex group
    // made) draws nothing; the original's copy always had one.
    if (m_quad == nullptr)
        return true;
    m_quad->setMaterial(m_material); // mesh slot 6
    Mat44 m;
    if (!m_facing) {
        // The node's own matrix, its rows scaled by (radius, radius, scale).
        m = world;
        m.scaleRows(Vec3{m_radius, m_radius, m_scale}); // MA 0x001f8540
    } else {
        mgD3DCamera* camera = renderer->activeCamera(); // renderer slot +0x94
        Vec3 eye;
        if (camera != nullptr) // OpenMA: the original draws with a camera
            camera->position(&eye);
        const Vec3 toCamera{eye.x - position.x, eye.y - position.y, eye.z - position.z};
        Transform basis;
        basis.setDirectionUp(toCamera, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f56e0
        Vec3 scale;
        if (m_dynamic) {
            const float distance = static_cast<float>(math::fastLength3(toCamera.x, toCamera.y, toCamera.z));
            // Within 50 radii the glow rolls with the distance.
            if (static_cast<X87>(m_radius) * kRollRangeRadii > distance) {
                float yaw = 0.0f;
                float pitch = 0.0f;
                float roll = 0.0f;
                basis.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
                const float newRoll =
                    static_cast<float>((static_cast<X87>(distance) * kRollPerDistance + yaw) + pitch);
                basis.setEuler(yaw, pitch, newRoll); // MA 0x001f5580
            }
            // The scale grows with the distance, from 1 to the largest.
            X87 s = static_cast<X87>(distance) * kScalePerDistance;
            if (1.0 > s)
                s = 1.0;
            m_scale = static_cast<float>(s);
            if (!(s < m_maxScale))
                s = m_maxScale;
            m_scale = static_cast<float>(s);
            const X87 size = s * m_radius;
            scale = Vec3{static_cast<float>(size), static_cast<float>(size), static_cast<float>(s)};
        } else {
            scale = Vec3{m_radius, m_radius, m_scale};
        }
        m = basis.matrix();
        m.scaleRows(scale);
        m.setRow(3, position);
        m.m[3][3] = 1.0f;
    }
    g_glowShader->setMatrix(m); // MA 0x0005c760
    const std::uint32_t argb =
        static_cast<std::uint32_t>(m_color[0]) | (static_cast<std::uint32_t>(m_color[1]) << 8) |
        (static_cast<std::uint32_t>(m_color[2]) << 16) | (static_cast<std::uint32_t>(m_color[3]) << 24);
    g_glowShader->setColor(argb); // MA 0x0005c7a0
    if (m_material == g_noMaterial)
        renderer->drawMeshNoMaterial(m_quad); // slot 33
    else
        renderer->drawMesh(m_quad); // slot 32
    m_quad->setMaterial(nullptr);   // mesh slot 6
    return true;
}

} // namespace ma::engine
