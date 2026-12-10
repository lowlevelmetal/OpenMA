#include "engine/render/materials/AnimatedMaterial.h"

#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "fmt/Material.h"

#include <bit>
#include <optional>
#include <string>

namespace ma::engine {

namespace {

namespace x = xgfx;

// The game clock (0x364610), in seconds.
X87 gameTime() {
    return gameTimer().gameTime();
}

std::optional<double> g_drawnGameTime; // OpenMA

} // namespace

void AnimatedMaterial::setDrawnGameTime(std::optional<double> seconds) {
    g_drawnGameTime = seconds;
}

// MA 0x00042e60 AnimatedMaterial::AnimatedMaterial
AnimatedMaterial::AnimatedMaterial(MaterialManager* owner) : mgMaterial(owner) {}

// MA 0x00042f20
AnimatedMaterial::~AnimatedMaterial() {
    for (mgTexture* frame : m_frames)
        frame->release(); // slot 10
}

// MA 0x00042bc0
bool AnimatedMaterial::copyFrom(const mgMaterialBase& other) {
    if (!mgMaterial::copyFrom(other))
        return false;
    const auto& from = static_cast<const AnimatedMaterial&>(other);
    // MA 0x00042ab0 (the vector's assignment): the frames this one had are
    // not released.
    m_frames = from.m_frames;
    for (mgTexture* frame : m_frames)
        frame->addRef(); // slot 9
    m_mipmapping = from.m_mipmapping;
    m_mipmapBias = from.m_mipmapBias;
    m_loops = from.m_loops;
    m_blendFrames = from.m_blendFrames;
    m_frameCount = from.m_frameCount;
    m_playing = from.m_playing;
    m_randomStart = from.m_randomStart;
    m_rateMin = from.m_rateMin;
    m_rateMax = from.m_rateMax;
    m_position = 0.0f;
    MTRandom& random = statics::randomA();
    m_startTime = gameTime() + random.randFloat(m_randomStart);
    const float spread = static_cast<float>(static_cast<X87>(m_rateMax) - static_cast<X87>(m_rateMin));
    m_period = static_cast<float>(random.randFloat(spread) + static_cast<X87>(m_rateMin));
    return true;
}

// MA 0x00042480
std::int32_t AnimatedMaterial::textureCount() const {
    return static_cast<std::int32_t>(m_frames.size());
}

// MA 0x00042490
bool AnimatedMaterial::texture(std::int32_t index, mgTexture** out) {
    if (index >= textureCount()) // slot 10
        return false;
    mgTexture* frame = m_frames[static_cast<std::size_t>(index)];
    *out = frame;
    frame->addRef();
    return true;
}

// MA 0x000424c0
bool AnimatedMaterial::setParams(const void* params) {
    const auto& p = *static_cast<const Params*>(params);
    m_position = p.position;
    m_loops = p.loops;
    m_playing = p.playing;
    if (m_playing)
        m_period = p.period;
    if (p.restart)
        m_startTime = gameTime() + static_cast<X87>(p.startOffset);
    return true;
}

// MA 0x00042980 AnimatedMaterial::EndPass
bool AnimatedMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage);
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_WRAP);
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_WRAP);
    if (m_blendFrames) {
        cache.setTextureStageState(s + 1, x::D3DTSS_TEXCOORDINDEX, s + 1);
        cache.setTexture(s, nullptr);
        cache.setTexture(s + 1, nullptr);
    }
    cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, 0);
    if (stage != 0)
        cache.setTexture(s, nullptr);
    return true;
}

// MA 0x00043050 (the frame names through fmt::MaterialDesc::animFrame,
// "%s %02d%s" of the base's name and extension, MA 0x000285f0 Path::Split)
bool AnimatedMaterial::parseParams(fmt::IniFile& ini) {
    std::string base;
    if (ini.scan("base", " \"%[^\"]", &base) == 0)
        return false;
    std::int32_t maxFrame = 64;
    ini.scan("animMaxFrameNum", "%d", &maxFrame);
    ini.scan("animLoops", "%d", &m_loops);
    ini.getBool("animBlendFrames", m_blendFrames);
    ini.getBool("animPlaying", m_playing);
    MTRandom& random = statics::randomA();
    if (ini.scan("animRate", " %f - %f", &m_rateMin, &m_rateMax) != 0) {
        const float spread = static_cast<float>(static_cast<X87>(m_rateMax) - static_cast<X87>(m_rateMin));
        m_period = static_cast<float>(random.randFloat(spread) + static_cast<X87>(m_rateMin));
    }
    if (ini.scan("animRandomStart", " %f", &m_randomStart) != 0) {
        const X87 offset = random.randFloat(m_randomStart);
        m_startTime = gameTime() + offset;
    }
    parseTiling(ini, &m_addressU, &m_addressV); // MA 0x00042370
    std::string word;
    if (ini.scan("base_mipmapping", " %s", &word) != 0 && word.starts_with("no"))
        m_mipmapping = false;
    ini.scan("base_mipmap_bias", " %f", &m_mipmapBias);
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    fmt::MaterialDesc names;
    names.type = fmt::MaterialType::Animated;
    names.base = base;
    for (std::int32_t i = 1; i <= maxFrame; ++i) {
        mgTexture* frame = nullptr;
        if (renderer->findTexture(names.animFrame(i).c_str(), &frame)) // slot 16
            m_frames.push_back(frame);
    }
    m_frameCount = static_cast<std::int32_t>(m_frames.size());
    return true;
}

// MA 0x00042510 AnimatedMaterial::SetupStage
bool AnimatedMaterial::setupStage(mgTexture* frame, std::int32_t stage) {
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage);
    if (cache.setTexture(s, d3dTextureOf(frame)) < 0)
        return false;
    if (stage == 0) {
        cache.setTexture(1, nullptr);
        cache.setTexture(2, nullptr);
        cache.setTexture(3, nullptr);
    }
    cache.setTextureStageState(s, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(s, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
    if (m_mipmapping) {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
        cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, std::bit_cast<std::uint32_t>(m_mipmapBias));
    } else {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_NONE);
    }
    if (!frame->isLinear()) { // slot 4
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, m_addressU);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, m_addressV);
        return true;
    }
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_CLAMP);
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_CLAMP);
    return true;
}

// MA 0x00042630 AnimatedMaterial::SetupCrossfade (the scale 255.0f at
// 0x002e8518)
bool AnimatedMaterial::setupCrossfade(float frame, std::int32_t stage) {
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage);
    if (stage == 0) {
        cache.setTexture(2, nullptr);
        cache.setTexture(3, nullptr);
    }
    const std::int32_t count = m_frameCount;
    const std::int32_t index = ftol32(frame) % count;
    mgTexture* current = m_frames[static_cast<std::size_t>(index)];
    mgTexture* next = m_frames[static_cast<std::size_t>((index + 1) % count)];
    cache.setTexture(s, d3dTextureOf(current));
    cache.setTexture(s + 1, d3dTextureOf(next));
    const std::uint32_t blend = ftolU32(math::fmod(frame, 1.0f) * static_cast<X87>(255.0f)) & 0xff;
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, ((blend << 8 | blend) << 8 | blend) << 8 | blend);
    cache.setTextureStageState(s + 1, x::D3DTSS_TEXCOORDINDEX, s);
    cache.setTextureStageState(s, x::D3DTSS_COLOROP, x::D3DTOP_SELECTARG1);
    cache.setTextureStageState(s, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s + 1, x::D3DTSS_COLOROP, x::D3DTOP_BLENDFACTORALPHA);
    cache.setTextureStageState(s + 1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s + 1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    cache.setTextureStageState(s + 2, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(s + 2, x::D3DTSS_COLORARG1, x::D3DTA_CURRENT);
    cache.setTextureStageState(s + 2, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s + 1, x::D3DTSS_ALPHAOP, x::D3DTOP_BLENDFACTORALPHA);
    cache.setTextureStageState(s + 1, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s + 1, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
    cache.setTextureStageState(s + 2, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(s + 2, x::D3DTSS_ALPHAARG1, x::D3DTA_CURRENT);
    cache.setTextureStageState(s + 2, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(s + 3, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(s + 3, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    if (m_mipmapping) {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
        cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, std::bit_cast<std::uint32_t>(m_mipmapBias));
    } else {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_NONE);
    }
    if (!current->isLinear()) { // slot 4
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, m_addressU);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, m_addressV);
        return true;
    }
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_CLAMP);
    cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_CLAMP);
    return true;
}

// MA 0x00042860
bool AnimatedMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)pass;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    if (m_frames.empty())
        return false;
    // OpenMA (PLAN 4.11): a drawn frame shows the blended game time when the
    // frame driver gives one; otherwise the game time, as the original.
    const X87 now = g_drawnGameTime ? *g_drawnGameTime : gameTime();
    if (now < m_startTime)
        return false;
    if (m_playing)
        m_position = static_cast<float>((now - m_startTime) / static_cast<X87>(m_period));
    const std::int32_t count = m_frameCount;
    const float frame = static_cast<float>(static_cast<X87>(count) * static_cast<X87>(m_position));
    if (m_loops != -1) {
        const auto last = static_cast<std::int32_t>(static_cast<std::uint32_t>(m_loops) *
                                                    static_cast<std::uint32_t>(count));
        if (static_cast<X87>(last) < static_cast<X87>(frame))
            return false;
    }
    if (m_blendFrames && stage <= 0) {
        setupCrossfade(frame, stage);
        return true;
    }
    const std::int32_t index = ftol32(frame) % count;
    // OpenMA: a negative frame (a negative period) would index before the
    // frames in the original.
    if (index < 0)
        return false;
    if (!setupStage(m_frames[static_cast<std::size_t>(index)], stage))
        return false;
    cache.setTexture(static_cast<std::uint32_t>(stage + 1), nullptr);
    return true;
}

} // namespace ma::engine
