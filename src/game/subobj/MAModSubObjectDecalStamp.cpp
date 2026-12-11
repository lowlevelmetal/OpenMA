#include "game/subobj/MAModSubObjectDecalStamp.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/SceneNode.h"
#include "game/gui/ComponentColor.h"
#include "game/subobj/G23Pending.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG23;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// A string property as the original copies it: up to its first NUL.
std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

// A colour channel to its byte: the low byte of ftol(value * scale).
std::uint8_t toByte(float value, float scale) {
    return static_cast<std::uint8_t>(ftol32(X87(value) * X87(scale)));
}

ColorF colorOf(const std::array<float, 4>& c) {
    return ColorF{{c[0], c[1], c[2], c[3]}};
}

} // namespace

// MA 0x00147d90 MAModSubObjectDecalStamp::MAModSubObjectDecalStamp
MAModSubObjectDecalStamp::MAModSubObjectDecalStamp() = default;

// MA 0x00147f40 MAModSubObjectDecalStamp::Create
std::unique_ptr<MoeEntity> MAModSubObjectDecalStamp::create() {
    return std::make_unique<MAModSubObjectDecalStamp>();
}

// MA 0x00147ff0 (scalar deleting), MA 0x00147ed0 (the destructor), the
// listener's MA 0x00147ec0. OpenMA: a material or decal OnRemove did not
// release is released here (the original leaves them).
MAModSubObjectDecalStamp::~MAModSubObjectDecalStamp() {
    if (m_material)
        m_material->release();
    if (m_decal)
        pending::ConformingTerrainDecal_destroy(m_decal);
}

// MA 0x00147350 (unnamed)
const char* MAModSubObjectDecalStamp::typeName() const {
    return "MAModSubObjectDecalStamp";
}

// MA 0x00147580 MAModSubObjectDecalStamp::Reset. OpenMA: a material kept
// already (the preload's) is released before the copy replaces it (the
// original drops the reference); without a renderer no material is found.
bool MAModSubObjectDecalStamp::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_stampPending = true;
    m_rayDirection = Vec3{0.0f, -1.0f, 0.0f};
    engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000cb000, MA 0x000c6eb0
    engine::mgMaterialBase* found = nullptr;
    if (renderer == nullptr || !renderer->findMaterial(m_materialName.c_str(), &found)) // slot 14
        return false;
    if (m_material) {
        m_material->release();
        m_material = nullptr;
    }
    if (!found->clone(&m_material)) // slot 2
        return false;
    found->release(); // slot 14 (+0x38)
    if (m_colorTransition > 0.0f) {
        m_colorRates[0] = static_cast<float>(rate(m_colorStart[1], m_colorFinal[1], m_colorTransition));
        m_colorRates[1] = static_cast<float>(rate(m_colorStart[2], m_colorFinal[2], m_colorTransition));
        m_colorRates[2] = static_cast<float>(rate(m_colorStart[3], m_colorFinal[3], m_colorTransition));
    }
    return true;
}

// MA 0x00147310 (unnamed)
void MAModSubObjectDecalStamp::onRemove() {
    if (m_material) {
        m_material->release(); // slot 14 (+0x38)
        m_material = nullptr;
    }
    if (m_decal) {
        pending::ConformingTerrainDecal_destroy(m_decal); // slot 0, deleting
        m_decal = nullptr;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00147880 (unnamed). OpenMA: without a renderer the material is not
// found.
bool MAModSubObjectDecalStamp::preActivate() {
    bool ok = true;
    (void)World::get().renderer(); // MA 0x000cb000, MA 0x000c6eb0 (dropped)
    if (!m_materialName.empty()) {
        engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get(); // MA 0x00033620
        if (renderer == nullptr || !renderer->findMaterial(m_materialName.c_str(), &m_material)) // slot 14
            ok = false;
    }
    const bool parent = true; // MA 0x00011690, the parent's PreActivate
    return parent && ok;
}

// MA 0x00148290 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectDecalStamp only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectDecalStamp::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectDecalStamp"))) {
        const auto& m = static_cast<const MAModSubObjectDecalStamp&>(src);
        if (&m != this)
            m_materialName = m.m_materialName;
        m_scaleStart = m.m_scaleStart;
        m_scaleEnd = m.m_scaleEnd;
        m_scaleDelta = m.m_scaleDelta;
        m_blendStart = m.m_blendStart;
        m_blendEnd = m.m_blendEnd;
        m_blendDelta = m.m_blendDelta;
        m_colorTransition = m.m_colorTransition;
        m_colorStart = m.m_colorStart;
        m_colorFinal = m.m_colorFinal;
        m_translate = m.m_translate;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00147300 MAModSubObjectDecalStamp::GetClassInfo
const moe::ClassInfo* MAModSubObjectDecalStamp::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectDecalStamp");
    return info;
}

// MA 0x00147530 (unnamed)
const char* MAModSubObjectDecalStamp::targetLabel() const {
    return "Decal Stamp";
}

// MA 0x00147940 MAModSubObjectDecalStamp::Update. OpenMA: without a material
// (a material the renderer did not find) nothing is coloured (the original
// calls through it).
bool MAModSubObjectDecalStamp::isActiveNow() {
    if (!MAModSubObject::isActiveNow() || MoeEntityLibrary::editorMode()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (bound == nullptr)
        return true;
    if (m_stampPending) {
        void* decals = pending::DecalMgr_Get(); // MA 0x000cc060
        GameRandom& random = GameRandom::get(); // MA 0x000c74a0
        bound->updateTransforms(false);         // slot 29 (+0x74)
        const Vec3 at = bound->worldPosition(); // MA 0x0004c900
        m_stampPending = false;
        // The ray starts 10 above the node, or 1 above the terrain when that
        // is higher (the rounded lift compared with the unrounded height).
        const float lifted = static_cast<float>(X87(at.y) + X87(kRayLift));
        X87 y;
        if (pending::MATerrain_getHeightXZ(at.x, at.z) + X87(kTerrainLift) < X87(lifted))
            y = X87(at.y) + X87(kRayLift);
        else
            y = pending::MATerrain_getHeightXZ(at.x, at.z) + X87(kTerrainLift); // MA 0x000de970
        Ray ray;
        ray.set(Vec3{at.x, static_cast<float>(y), at.z}, m_rayDirection); // MA 0x001f7d20
        engine::MoeEntity* terrain = pending::MATerrain_instance();      // 0x00387d34
        const float angle = static_cast<float>(random.randFloatRange(0.0f, kMaxAngle)); // MA 0x001f7110
        m_decal = pending::DecalMgr_stampConforming(decals, ray, terrain, m_material, m_scaleStart,
                                                    angle); // MA 0x00182c10
        if (m_decal == nullptr || m_material == nullptr)
            return true;
        engine::MaterialRenderState state = *m_material->renderState(); // slot 5, copied
        state.setAlpha(m_blendStart);                                   // MA 0x0003c330
        const std::uint8_t colour[4] = {toByte(m_colorStart[3], kToByte), toByte(m_colorStart[2], kToByte),
                                        toByte(m_colorStart[1], kToByte), 0xff};
        m_material->setDiffuse(colour); // slot 6 (+0x18)
        m_material->setRenderState(state); // slot 4 (+0x10)
        if (m_decal != nullptr)
            pending::ConformingTerrainDecal_setSize(m_decal, m_scaleStart); // slot 3 (+0x0c)
        return true;
    }
    if (m_decal == nullptr)
        return true;
    if (m_translate) {
        // MA 0x0004c200 SceneNode::GetPosition without a parent, MA
        // 0x0004c900 SceneNode::GetWorldPosition with one.
        const Vec3 at = bound->parent() == nullptr ? bound->position() : bound->worldPosition();
        pending::ConformingTerrainDecal_setPosition(m_decal, at); // slot 2 (+0x08)
    }
    if (m_colorTransition > 0.0f && m_material != nullptr) {
        std::uint8_t diffuse[4] = {0, 0, 0, 0};
        m_material->diffuse(diffuse); // slot 9 (+0x24)
        float red = static_cast<float>(X87(diffuse[2]) * X87(kFromByte));
        float green = static_cast<float>(X87(diffuse[1]) * X87(kFromByte));
        float blue = static_cast<float>(X87(diffuse[0]) * X87(kFromByte));
        const bool redDone = stepToward(red, m_colorStart[1], m_colorFinal[1], m_colorRates[0]);
        const bool greenDone = stepToward(green, m_colorStart[2], m_colorFinal[2], m_colorRates[1]);
        const bool blueDone = stepToward(blue, m_colorStart[3], m_colorFinal[3], m_colorRates[2]);
        const std::uint8_t colour[4] = {toByte(blue, kToByteStep), toByte(green, kToByteStep),
                                        toByte(red, kToByteStep), 0xff};
        m_material->setDiffuse(colour); // slot 6 (+0x18)
        if (redDone && greenDone && blueDone)
            m_colorTransition = 0.0f;
    }
    if (m_scaleDelta > 0.0f) {
        float size = static_cast<float>(pending::ConformingTerrainDecal_size(m_decal)); // slot 5 (+0x14)
        const bool done = stepToward(size, m_scaleStart, m_scaleEnd, m_scaleDelta);
        pending::ConformingTerrainDecal_setSize(m_decal, size); // slot 3 (+0x0c)
        if (done)
            m_scaleDelta = 0.0f;
    }
    if (m_blendDelta > 0.0f && m_material != nullptr) {
        // The original changes the material's own render state in place and
        // hands it back; the port sets a copy, which ends the same.
        engine::MaterialRenderState state = *m_material->renderState(); // slot 5
        float alpha = state.alpha;                                     // +0x8
        const bool done = stepToward(alpha, m_blendStart, m_blendEnd, m_blendDelta);
        state.setAlpha(alpha);             // MA 0x0003c330
        m_material->setRenderState(state); // slot 4 (+0x10)
        if (done)
            m_blendDelta = 0.0f;
    }
    return true;
}

// MA 0x00148380 MAModSubObjectDecalStamp::SaveProperties
bool MAModSubObjectDecalStamp::saveProperties(moe::PropertyBag& bag) {
    bag.set("Material", Variant::makeString(m_materialName));
    bag.set("ScaleStart", Variant::makeFloat(m_scaleStart));
    bag.set("ScaleEnd", Variant::makeFloat(m_scaleEnd));
    bag.set("ScaleDelta", Variant::makeFloat(m_scaleDelta));
    bag.set("BlendStart", Variant::makeFloat(m_blendStart));
    bag.set("BlendEnd", Variant::makeFloat(m_blendEnd));
    bag.set("BlendDelta", Variant::makeFloat(m_blendDelta));
    bag.set("ColorTransition", Variant::makeFloat(m_colorTransition));
    // The colours packed inline as ColorF::ToPackedARGB does (MA 0x000d4ef0).
    bag.set("ColorStart", Variant::makeUInt32(colorOf(m_colorStart).toPacked()));
    bag.set("ColorFinal", Variant::makeUInt32(colorOf(m_colorFinal).toPacked()));
    bag.set("Translate", Variant::makeInt32(m_translate ? 1 : 0));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00148b00 MAModSubObjectDecalStamp::LoadProperties
bool MAModSubObjectDecalStamp::loadProperties(const moe::PropertyBag& bag) {
    m_materialName = cString(bag.get("Material", Variant::makeString(m_materialName)).asString());
    m_scaleStart = bag.get("ScaleStart", Variant::makeFloat(m_scaleStart)).asFloat();
    m_scaleEnd = bag.get("ScaleEnd", Variant::makeFloat(m_scaleEnd)).asFloat();
    m_scaleDelta = bag.get("ScaleDelta", Variant::makeFloat(m_scaleDelta)).asFloat();
    m_blendStart = bag.get("BlendStart", Variant::makeFloat(m_blendStart)).asFloat();
    m_blendEnd = bag.get("BlendEnd", Variant::makeFloat(m_blendEnd)).asFloat();
    m_blendDelta = bag.get("BlendDelta", Variant::makeFloat(m_blendDelta)).asFloat();
    m_colorTransition = bag.get("ColorTransition", Variant::makeFloat(m_colorTransition)).asFloat();
    // The default is the colour packed inline (MA 0x000d4ef0's arithmetic);
    // the value is unpacked by MA 0x0008c8c0 ColorF::FromPackedRGBA.
    const ColorF start =
        ColorF::fromPacked(bag.get("ColorStart", Variant::makeUInt32(colorOf(m_colorStart).toPacked())).asUInt32());
    m_colorStart = {start.v[0], start.v[1], start.v[2], start.v[3]};
    const ColorF finalColor =
        ColorF::fromPacked(bag.get("ColorFinal", Variant::makeUInt32(colorOf(m_colorFinal).toPacked())).asUInt32());
    m_colorFinal = {finalColor.v[0], finalColor.v[1], finalColor.v[2], finalColor.v[3]};
    m_translate = bag.get("Translate", Variant::makeInt32(m_translate ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag);
}

// MA 0x001478d0 MAModSubObjectDecalStamp::StepToward
bool MAModSubObjectDecalStamp::stepToward(float& value, float start, float end, float rate) {
    const X87 dt = engine::gameTimer().frameDt(); // the double at 0x00364600
    if (start < end) {
        const X87 v = dt * X87(rate) + X87(value);
        value = static_cast<float>(v);
        if (v >= X87(end)) {
            value = end;
            return true;
        }
        return false;
    }
    if (start > end) {
        const X87 v = X87(value) - dt * X87(rate);
        value = static_cast<float>(v);
        if (v <= X87(end)) {
            value = end;
            return true;
        }
    }
    return false;
}

// MA 0x00147540 (unnamed)
X87 MAModSubObjectDecalStamp::rate(float a, float b, float time) {
    if (time == 0.0f)
        return 0.0;
    return math::abs(static_cast<float>(X87(b) - X87(a))) / X87(time); // MA 0x001f5870 Math::Abs
}

} // namespace ma::game
