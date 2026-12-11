#include "game/subobj/MAModSubObjectBlend.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneNode.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MaterialRenderState;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

namespace {

// The constants the update reads (0x002e83ac and 0x002e8dc4).
constexpr float kZero = 0.0f;
constexpr float kMinusOne = -1.0f;

} // namespace

// MA 0x0015bb90 MAModSubObjectBlend::MAModSubObjectBlend
MAModSubObjectBlend::MAModSubObjectBlend() = default;

// MA 0x0015bea0 MAModSubObjectBlend::Create
std::unique_ptr<MoeEntity> MAModSubObjectBlend::create() {
    return std::make_unique<MAModSubObjectBlend>();
}

// MA 0x0015bf50 (scalar deleting), MA 0x0015bc20 (the destructor), the
// listener's MA 0x0015be90
MAModSubObjectBlend::~MAModSubObjectBlend() = default;

// MA 0x0015c250 MAModSubObjectBlend::Reset. The node's render state is read
// for a fade in and dropped (MA 0x0004c290); only the bind it causes stays.
bool MAModSubObjectBlend::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_resetPending = true;
    m_curSign = 1.0f;
    if (m_alphaDelta > kZero) { // ordered: a NaN speed keeps the node's alpha
        m_origAlpha = 0.0f;
        m_getOrigAlpha = false;
        node(); // slot 29
    }
    return true;
}

// MA 0x0015bdc0 MAModSubObjectBlend::CopyFrom. OpenMA: the fields are taken
// from a MAModSubObjectBlend only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectBlend::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectBlend"))) {
        const auto& m = static_cast<const MAModSubObjectBlend&>(src);
        m_maxAlpha = m.m_maxAlpha;
        m_minAlpha = m.m_minAlpha;
        m_alphaDelta = m.m_alphaDelta;
        m_curAlpha = m.m_curAlpha;
        m_pingPong = m.m_pingPong;
        m_loop = m.m_loop;
        m_curSign = m.m_curSign;
        m_randomModifier = m.m_randomModifier;
        m_useRandom = m.m_useRandom;
        m_getOrigAlpha = m.m_getOrigAlpha;
        m_origAlpha = m.m_origAlpha;
        m_additive = m.m_additive;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015bb80 MAModSubObjectBlend::GetClassInfo
const moe::ClassInfo* MAModSubObjectBlend::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectBlend");
    return info;
}

// MA 0x0015bdb0 (unnamed)
const char* MAModSubObjectBlend::targetLabel() const {
    return "AlphaBlend - Node";
}

// MA 0x0015c2b0 MAModSubObjectBlend::Update
bool MAModSubObjectBlend::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    MaterialRenderState state = bound->renderState(); // MA 0x0004c290, copied
    if (m_getOrigAlpha) {
        const std::uint32_t blend = state.blend();
        m_getOrigAlpha = false;
        // Alpha (2) or additive (3) blending: the node's own alpha.
        m_origAlpha = (blend == 3 || blend == 2) ? state.alpha : 1.0f;
    }
    if (m_resetPending) {
        m_resetPending = false;
        m_curAlpha = m_origAlpha;
    }
    if (stepClamp(m_curAlpha, m_alphaDelta, m_curSign, m_minAlpha, m_maxAlpha)) { // MA 0x0015e750
        if (m_pingPong)
            m_curSign = static_cast<float>(X87(m_curSign) * X87(kMinusOne));
        else if (m_loop)
            m_curAlpha = m_origAlpha;
    }
    // Blend mode 3 (additive) or 2 (alpha) in bits 4:2, z writes off; the
    // mask claims the blend and the z write.
    state.mask |= MaterialRenderState::kBlendSet;
    if (m_additive)
        state.bits = (state.bits & ~0x10u) | 0xcu;
    else
        state.bits = (state.bits & ~0x14u) | 0x8u;
    state.bits &= ~MaterialRenderState::kZWrite;
    state.mask |= MaterialRenderState::kZWriteSet;
    float alpha = m_curAlpha;
    if (m_useRandom)
        alpha = static_cast<float>(GameRandom::get().randFloat(m_randomModifier) +
                                   X87(m_curAlpha)); // MA 0x001f70e0
    state.setAlpha(alpha);                           // MA 0x0003c330
    bound->setRenderState(state);                    // slot 15 (+0x3c)
    return true;
}

// MA 0x0015c430 MAModSubObjectBlend::SaveProperties
bool MAModSubObjectBlend::saveProperties(moe::PropertyBag& bag) {
    bag.set("MaxAlphaLevel", Variant::makeFloat(m_maxAlpha));
    bag.set("MinAlphaLevel", Variant::makeFloat(m_minAlpha));
    bag.set("AlphaLevelDelta", Variant::makeFloat(m_alphaDelta));
    bag.set("StartDelay", Variant::makeUInt32(m_startTime)); // the schedule's StartTime (+0x74)
    bag.set("CurAlphaLevel", Variant::makeFloat(m_curAlpha));
    bag.set("PingPong", Variant::makeInt32(m_pingPong ? 1 : 0));
    bag.set("Loop", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("CurSign", Variant::makeFloat(m_curSign));
    bag.set("RandomModifier", Variant::makeFloat(m_randomModifier));
    bag.set("UseRandomModifier", Variant::makeInt32(m_useRandom ? 1 : 0));
    bag.set("GetOrigAlpha", Variant::makeInt32(m_getOrigAlpha ? 1 : 0));
    bag.set("OrigAlpha", Variant::makeFloat(m_origAlpha));
    bag.set("Additive", Variant::makeInt32(m_additive ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x0015cc40 MAModSubObjectBlend::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectBlend::loadProperties(const moe::PropertyBag& bag) {
    const auto flag = [&bag](const char* key, bool value) {
        return bag.get(key, Variant::makeInt32(value ? 1 : 0)).asInt32() != 0;
    };
    m_maxAlpha = bag.get("MaxAlphaLevel", Variant::makeFloat(m_maxAlpha)).asFloat();
    m_minAlpha = bag.get("MinAlphaLevel", Variant::makeFloat(m_minAlpha)).asFloat();
    m_alphaDelta = bag.get("AlphaLevelDelta", Variant::makeFloat(m_alphaDelta)).asFloat();
    m_startDelay = bag.get("StartDelay", Variant::makeUInt32(m_startDelay)).asUInt32();
    m_curAlpha = bag.get("CurAlphaLevel", Variant::makeFloat(m_curAlpha)).asFloat();
    m_origAlpha = bag.get("OrigAlpha", Variant::makeFloat(m_origAlpha)).asFloat();
    m_pingPong = flag("PingPong", m_pingPong);
    m_loop = flag("Loop", m_loop);
    m_getOrigAlpha = flag("GetOrigAlpha", m_getOrigAlpha);
    m_curSign = bag.get("CurSign", Variant::makeFloat(m_curSign)).asFloat();
    m_randomModifier = bag.get("RandomModifier", Variant::makeFloat(m_randomModifier)).asFloat();
    m_additive = flag("Additive", m_additive);
    m_useRandom = flag("UseRandomModifier", m_useRandom);
    const bool loaded = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_startDelay != 0) {
        m_startTime = m_startDelay;
        m_timingFlags |= kUseStartTime;
    }
    return loaded;
}

} // namespace ma::game
