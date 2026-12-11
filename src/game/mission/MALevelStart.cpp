#include "game/mission/MALevelStart.h"

#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/sprite/RenderHelper.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

const MALevelStart* asLevelStart(const MoeEntity* e) {
    if (e == nullptr || !e->isKindOf(classId("MALevelStart")))
        return nullptr;
    return static_cast<const MALevelStart*>(e);
}

} // namespace

// MA 0x0017a480 MALevelStart::MALevelStart
MALevelStart::MALevelStart() {
    m_byte80 = 0;
    m_flags = (m_flags & ~engine::moe_flag::Templated) | 0x508u;
}

// MA 0x0017a6b0 MALevelStart::Create
std::unique_ptr<MoeEntity> MALevelStart::create() {
    return std::make_unique<MALevelStart>();
}

// MA 0x0017a4d0 MALevelStart::ScalarDeletingDtor, MA 0x0017a360
MALevelStart::~MALevelStart() = default;

std::vector<std::uint32_t>& MALevelStart::spawnPoints() {
    static std::vector<std::uint32_t> points; // 0x00389270, StaticInit 0x00236430
    return points;
}

float MALevelStart::orientationOf(const MoeEntity* spawn) {
    const MALevelStart* s = asLevelStart(spawn);
    return s != nullptr ? s->m_startOrientation : 0.0f;
}

float MALevelStart::randomDistanceOf(const MoeEntity* spawn) {
    const MALevelStart* s = asLevelStart(spawn);
    return s != nullptr ? s->m_randomDistance : 0.0f;
}

std::int32_t MALevelStart::teamIndexOf(const MoeEntity* spawn) {
    const MALevelStart* s = asLevelStart(spawn);
    return s != nullptr ? s->m_teamIndex : 0;
}

// MA 0x0017a380
const char* MALevelStart::typeName() const {
    return "Level Start Point (Multiplayer)";
}

// MA 0x0017a7c0 MALevelStart::Activate
bool MALevelStart::activate() {
    if (!MADummyObj::activate()) // MA 0x00122280
        return false;
    spawnPoints().push_back(m_uid);
    return true;
}

// MA 0x0017a760 MALevelStart::OnRemove
void MALevelStart::onRemove() {
    auto& points = spawnPoints();
    const auto it = std::find(points.begin(), points.end(), m_uid);
    if (it != points.end())
        points.erase(it);
    MADummyObj::onRemove(); // MA 0x00124670
}

// MA 0x0017a420 MALevelStart::CopyFrom. The original asks
// IsKindOf(MALevelStart) and ignores the answer. OpenMA: copied only from an
// MALevelStart.
void MALevelStart::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MALevelStart"))) {
        const auto& s = static_cast<const MALevelStart&>(src);
        m_randomDistance = s.m_randomDistance;
        m_startOrientation = s.m_startOrientation;
        m_teamIndex = s.m_teamIndex;
    }
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x0017a620 (unnamed). The colours are the bytes the original stores
// (B, G, R, A in memory): 00 ff ff 40 and ff ff 00 ff.
void MALevelStart::drawHelper() {
    engine::RenderHelper* helper = engine::RenderHelper::get();                     // MA 0x00011900
    helper->drawSphere(m_position, m_randomDistance, 20, {0x00, 0xff, 0xff, 0x40}); // MA 0x0004aea0
    Transform rotation;
    rotation.setEuler(m_startOrientation, 0.0f, 0.0f);                              // MA 0x001f56c0
    helper->drawArrow(m_position, rotation, 10.0f, 1.0f, {0xff, 0xff, 0x00, 0xff}); // MA 0x0004aac0
}

// MA 0x0017a350 MALevelStart::GetClassInfo
const moe::ClassInfo* MALevelStart::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MALevelStart");
    return info;
}

// MA 0x0017a830 MALevelStart::SaveProperties
bool MALevelStart::saveProperties(moe::PropertyBag& bag) {
    bag.set("StartOrientation", Variant::makeFloat(m_startOrientation));
    bag.set("RandomDistance", Variant::makeFloat(m_randomDistance));
    bag.set("TeamIndex", Variant::makeInt32(m_teamIndex));
    return MADummyObj::saveProperties(bag); // MA 0x0017c4a0
}

// MA 0x0017aa50 MALevelStart::LoadProperties: AsFloat's x87 result stored as
// a float.
bool MALevelStart::loadProperties(const moe::PropertyBag& bag) {
    m_startOrientation = bag.get("StartOrientation", Variant::makeFloat(m_startOrientation)).asFloat();
    m_randomDistance = bag.get("RandomDistance", Variant::makeFloat(m_randomDistance)).asFloat();
    m_teamIndex = bag.get("TeamIndex", Variant::makeInt32(m_teamIndex)).asInt32();
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

} // namespace ma::game
