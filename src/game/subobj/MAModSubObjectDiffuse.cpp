#include "game/subobj/MAModSubObjectDiffuse.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0014fd80 MAModSubObjectDiffuse::MAModSubObjectDiffuse
MAModSubObjectDiffuse::MAModSubObjectDiffuse() = default;

// MA 0x0014ff40 MAModSubObjectDiffuse::Create
std::unique_ptr<MoeEntity> MAModSubObjectDiffuse::create() {
    return std::make_unique<MAModSubObjectDiffuse>();
}

// MA 0x0014fff0 (scalar deleting), MA 0x0014fde0 (the destructor), the
// listener's MA 0x0014ff30
MAModSubObjectDiffuse::~MAModSubObjectDiffuse() = default;

// MA 0x0014fe10 (unnamed)
const char* MAModSubObjectDiffuse::typeName() const {
    return "MAModSubObjectDiffuse";
}

// MA 0x00150010 MAModSubObjectDiffuse::Reset. The game RNG is fetched (made
// on first use) before the offset is looked at.
bool MAModSubObjectDiffuse::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_resetTime = engine::gameTimer().gameTimeMs(); // 0x364608
    GameRandom& random = GameRandom::get();         // MA 0x000c74a0
    if (m_rndOffset == 0) {
        m_beginTime = m_startTime; // +0x74
        return true;
    }
    m_beginTime = m_startTime + random.randMod(m_rndOffset); // MA 0x001f70a0
    return true;
}

// MA 0x0014fed0 (unnamed). OpenMA: the fields are taken from a diffuse
// modifier only (the original asks, ignores the answer and reads src's
// fields whatever src is).
void MAModSubObjectDiffuse::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectDiffuse"))) {
        const auto& m = static_cast<const MAModSubObjectDiffuse&>(src);
        m_startColor = m.m_startColor;
        m_endColor = m.m_endColor;
        m_rndOffset = m.m_rndOffset;
        m_pingPong = m.m_pingPong;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0014fd70 MAModSubObjectDiffuse::GetClassInfo
const moe::ClassInfo* MAModSubObjectDiffuse::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectDiffuse");
    return info;
}

// MA 0x0014fec0 (unnamed)
const char* MAModSubObjectDiffuse::targetLabel() const {
    return "Diffuse - Node";
}

// MA 0x0014fdd0 (unnamed)
const char* MAModSubObjectDiffuse::helpText() const {
    return "Modifier not implemented (Yet)";
}

// MA 0x001501c0 MAModSubObjectDiffuse::Update
bool MAModSubObjectDiffuse::isActiveNow() {
    if (node())                        // slot 29
        MAModSubObject::isActiveNow(); // MA 0x00122590 (the answer dropped)
    return true;
}

// MA 0x001501e0 MAModSubObjectDiffuse::SaveProperties
bool MAModSubObjectDiffuse::saveProperties(moe::PropertyBag& bag) {
    bag.set("DiffuseStartColor", Variant::makeUInt32(m_startColor));
    bag.set("DiffuseEndColor", Variant::makeUInt32(m_endColor));
    bag.set("DiffuseRndOffset", Variant::makeUInt32(m_rndOffset));
    bag.set("DiffusePingPong", Variant::makeInt32(m_pingPong ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00150490 MAModSubObjectDiffuse::LoadProperties
bool MAModSubObjectDiffuse::loadProperties(const moe::PropertyBag& bag) {
    m_startColor = bag.get("DiffuseStartColor", Variant::makeUInt32(m_startColor)).asUInt32();
    m_endColor = bag.get("DiffuseEndColor", Variant::makeUInt32(m_endColor)).asUInt32();
    m_rndOffset = bag.get("DiffuseRndOffset", Variant::makeUInt32(m_rndOffset)).asUInt32();
    m_pingPong = bag.get("DiffusePingPong", Variant::makeInt32(m_pingPong ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
