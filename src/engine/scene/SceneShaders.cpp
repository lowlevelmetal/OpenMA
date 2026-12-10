#include "engine/scene/SceneShaders.h"

#include "core/X87.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"

namespace ma::engine {

namespace {

// MA 0x002eca54, 0x002eca50, 0x002eca4c, 0x002eca48, 0x002eca44, 0x002eca40:
// the shadow shader's constants.
constexpr float kInverseReach = 0.00013333333f;
constexpr float kDarkeningPerRadius = 0.00059999997f;
constexpr float kDarkeningBase = 0.97f;
constexpr float kDarkeningMax = 0.999f;
constexpr float kDarkeningMin = 0.99f;
constexpr float kReach = 7500.0f;

// MA 0x003683e0, 0x003683dc: the terrain's size the lightmap pass divides
// the world position by.
float g_worldSizeX = LightmapPassShader::kDefaultWorldSize;
float g_worldSizeZ = LightmapPassShader::kDefaultWorldSize;

// The program for `fvf` (renderer slot 59), held by `shader`, its creation
// reference dropped (MA 0x00035990, then the shader's Release).
void holdProgram(VertexShaderRef& shader, std::uint32_t fvf, std::uint32_t program) {
    mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620 Renderer::Get
    if (renderer == nullptr)                        // OpenMA: no renderer (tests)
        return;
    mgVertexShader* made = renderer->createVertexShaderFromFvf(fvf, embeddedVertexProgram(program));
    shader.setShader(made);
    if (made != nullptr)
        made->release();
}

} // namespace

// --- ShadowVolumeShader ------------------------------------------------------------------

// MA 0x000592b0 (named ShadowVolumeShader::ShadowVolumeShader)
ShadowVolumeShader::ShadowVolumeShader(std::uint32_t fvf) {
    m_fvf = fvf;
    holdProgram(*this, fvf, kProgram);
}

// MA 0x00059200
ShadowVolumeShader::ShadowVolumeShader() : m_alpha(kDefaultAlpha) {
    m_fvf = kCopyFvf;
    holdProgram(*this, kCopyFvf, kProgram);
}

// MA 0x000591a0, MA 0x00059290 (slot 0)
ShadowVolumeShader::~ShadowVolumeShader() = default;

// MA 0x00059330
bool ShadowVolumeShader::clone(VertexShaderRef** out) {
    auto* copy = new ShadowVolumeShader();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x000591b0. Called only with shadow shaders (Clone).
bool ShadowVolumeShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& shadow = static_cast<const ShadowVolumeShader&>(other);
    m_lightDirection = shadow.m_lightDirection;
    m_extrusion = shadow.m_extrusion;
    m_radius = shadow.m_radius;
    m_alpha = shadow.m_alpha;
    return true;
}

// MA 0x000593f0
void ShadowVolumeShader::setLightDirection(const Vec3& direction) {
    m_lightDirection = direction;
    m_lightDirection.normalize(); // MA 0x00037c50
}

// MA 0x00059420
bool ShadowVolumeShader::apply() {
    VertexShaderRef::apply(); // MA 0x00035980
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: no renderer (tests)
        return true;
    const float extrusion[4] = {0.0f, static_cast<float>(static_cast<X87>(m_extrusion) * kInverseReach), 1.0f,
                                -1.0f};
    renderer->setVertexShaderConstant(9, extrusion, 1);

    // The darkening: 0.97 + 0.0006 per unit of radius, kept within [0.99,
    // 0.999] (a NaN at the top), subtracted from 1.
    X87 keep = static_cast<X87>(m_radius) * kDarkeningPerRadius + kDarkeningBase;
    if (keep < kDarkeningMax) {
        if (!(kDarkeningMin <= keep))
            keep = kDarkeningMin;
    } else {
        keep = kDarkeningMax;
    }
    const float shade = static_cast<float>(1.0 - keep);
    const float darkening[4] = {shade, shade, shade, 1.0f};
    renderer->setVertexShaderConstant(80, darkening, 1);

    const float alpha[4] = {0.1f, 0.01f, 0.1f, m_alpha};
    renderer->setVertexShaderConstant(12, alpha, 1);

    // The light direction in the object's space, times the reach.
    Mat44 inverseWorld;
    renderer->getWorldMatrix(&inverseWorld); // slot 30
    inverseWorld.invert();                   // MA 0x001f6870
    Vec3 direction = m_lightDirection;
    direction.normalize();                 // MA 0x00037c50
    inverseWorld.rotateInPlace(direction); // MA 0x001f6770
    const float reach[4] = {static_cast<float>(static_cast<X87>(direction.x) * kReach),
                            static_cast<float>(static_cast<X87>(direction.y) * kReach),
                            static_cast<float>(static_cast<X87>(direction.z) * kReach), 0.0f};
    renderer->setVertexShaderConstant(8, reach, 1);
    return true;
}

// --- LightmapPassShader ------------------------------------------------------------------

// MA 0x00058f40 LightmapPassShader::LightmapPassShader
LightmapPassShader::LightmapPassShader() {
    addRef(); // MA 0x0002d770, on itself
    g_worldSizeX = kDefaultWorldSize;
    g_worldSizeZ = kDefaultWorldSize;
}

// MA 0x00058fa0, MA 0x00059010 (slot 0)
LightmapPassShader::~LightmapPassShader() = default;

// MA 0x00058fb0 LightmapPassShader::SetFVF
bool LightmapPassShader::setFvf(std::uint32_t fvf) {
    if (m_fvf == fvf)
        return true;
    m_fvf = fvf;
    holdProgram(*this, fvf, kProgram);
    return true;
}

// MA 0x00058ff0 LightmapPassShader::SetWorldSize
void LightmapPassShader::setWorldSize(float x, float z) {
    g_worldSizeX = x;
    g_worldSizeZ = z;
}

float LightmapPassShader::worldSizeX() {
    return g_worldSizeX;
}

float LightmapPassShader::worldSizeZ() {
    return g_worldSizeZ;
}

// MA 0x00059030
bool LightmapPassShader::apply() {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: no renderer (tests)
        return true;
    mgD3DCamera* camera = renderer->activeCamera(); // slot 37
    Mat44 world;
    renderer->getWorldMatrix(&world); // slot 30
    Mat44 worldViewProjection = world;
    if (camera != nullptr) // OpenMA: the original draws with a camera
        worldViewProjection = world * *camera->viewProjectionMatrix(); // MA 0x001f6830
    worldViewProjection.transpose();                                   // MA 0x001f6520
    world.transpose();
    renderer->setVertexShaderConstant(0, &worldViewProjection, 4); // slot 60
    renderer->setVertexShaderConstant(4, &world, 4);
    const float scale[4] = {static_cast<float>(1.0 / static_cast<X87>(g_worldSizeX)), 0.0f,
                            static_cast<float>(1.0 / static_cast<X87>(g_worldSizeZ)), 1.0f};
    renderer->setVertexShaderConstant(8, scale, 1);
    const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    renderer->setVertexShaderConstant(16, white, 1);
    return true;
}

} // namespace ma::engine
