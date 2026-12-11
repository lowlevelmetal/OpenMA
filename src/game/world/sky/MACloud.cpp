#include "game/world/sky/MACloud.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/MACamera.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameRandom.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

namespace {
// MACorporal's flag 0x4000, cleared with CastShadows by the constructor
// (meaning not known).
constexpr std::uint32_t kCorporalFlag4000 = 0x4000;
} // namespace

// MA 0x0011c870 MACloud::MACloud
MACloud::MACloud() {
    m_corporalFlags &= ~cf::ForceLandHeight;
    m_indestructible = true;         // +0x94
    MoeEntity::setCollidable(false); // MA 0x0006d820, called directly
    if (m_node != nullptr)
        m_node->setCollidable(false, 1);
    m_corporalFlags &= ~(cf::CastShadows | kCorporalFlag4000);
    if (m_node != nullptr)
        m_node->setCastShadow(false);
    m_corporalFlags &= ~cf::StaticModel;
}

// MA 0x0011cd20 MACloud::Create
std::unique_ptr<MoeEntity> MACloud::create() {
    return std::make_unique<MACloud>();
}

// MA 0x0011c970 (scalar deleting), MA 0x0011c740
MACloud::~MACloud() = default;

// MA 0x0011c800
const char* MACloud::typeName() const {
    return "Cloud";
}

// MA 0x0011cb20 MACloud::Update. Flag 0x1000 is cleared first. The
// reference is player 0's vehicle: the offset from the cloud to it, each
// component stored as a float. Without a vehicle the original takes the raw
// position (+0xa0) of the entity the player's +0xac names (its camera),
// without subtracting the cloud's position; without that entity the offset
// is zero. Its length (the sum z, y, x of the squares rounded to a float,
// Math::SqrtClamped) decides: 700 or more (or NaN) returns at once, without
// the model sync; 500 or more moves the cloud 950 against the wind's x and
// z; closer, the cloud drifts by speed * direction * the frame time (the
// double 0x00364600 stored as a float), x and y from unrounded products, z
// from a product stored first. Then the position and the model sync (slot
// 21); MACorporal's Update (physics, collisions) is not called.
void MACloud::update(std::uint32_t dtMs) {
    m_corporalFlags &= ~cf::StaticModel;
    Vec3 pos = position(); // MA 0x000e7700
    MoeEntity* player = nullptr;
    MoeEntity* vehicle = nullptr;
    if (m_library != nullptr) {                                        // OpenMA: checked
        player = m_library->findByUid(PlayerList::playerUid(0), true); // MA 0x000d2740, 0x0006bf50
        if (const MAPlayer* p = asMAPlayer(player))
            vehicle = m_library->findByUid(p->vehicleUid(), true); // MA 0x000d2840
    }
    Vec3 offset;
    if (vehicle != nullptr) {
        const MACorporal* corporal = asCorporal(vehicle);
        const Vec3 target = corporal != nullptr ? corporal->position() : Vec3{}; // MA 0x000e7700
        offset = {static_cast<float>(static_cast<X87>(target.x) - pos.x),
                  static_cast<float>(static_cast<X87>(target.y) - pos.y),
                  static_cast<float>(static_cast<X87>(target.z) - pos.z)};
    } else if (const MAPlayer* p = asMAPlayer(player)) { // OpenMA: no player, a zero offset
        if (MoeEntity* camera = m_library->findByUid(p->cameraUid(), true))
            offset = static_cast<const MACamera*>(camera)->position(); // +0xa0, not made relative
    }
    const X87 distance = math::sqrtClamped(
        static_cast<float>((static_cast<X87>(offset.z) * offset.z + static_cast<X87>(offset.y) * offset.y) +
                           static_cast<X87>(offset.x) * offset.x));
    if (!(distance < kFreezeRange))
        return;
    if (!(distance < kDriftRange)) {
        pos.x = static_cast<float>(static_cast<X87>(pos.x) - static_cast<X87>(m_windDirection.x) * kJump);
        pos.z = static_cast<float>(static_cast<X87>(pos.z) - static_cast<X87>(m_windDirection.z) * kJump);
    } else {
        const X87 speedX = static_cast<X87>(m_windSpeed) * m_windDirection.x;
        const auto speedY = static_cast<float>(static_cast<X87>(m_windSpeed) * m_windDirection.y);
        const auto speedZ = static_cast<float>(static_cast<X87>(m_windSpeed) * m_windDirection.z);
        const auto dt = static_cast<float>(engine::gameTimer().frameDt()); // the double 0x00364600
        const X87 stepX = speedX * dt;
        const X87 stepY = static_cast<X87>(speedY) * dt;
        const auto stepZ = static_cast<float>(static_cast<X87>(speedZ) * dt);
        pos.x = static_cast<float>(stepX + pos.x);
        pos.y = static_cast<float>(stepY + pos.y);
        pos.z = static_cast<float>(static_cast<X87>(stepZ) + pos.z);
    }
    setPosition(pos);      // MA 0x000e76b0
    syncModelToBody(dtMs); // slot 21
}

// MA 0x0011c990 MACloud::Activate
bool MACloud::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    GameRandom& random = GameRandom::get();                                      // MA 0x000c74a0
    Vec3 pos = position();                                                       // MA 0x000e7700
    pos.y = static_cast<float>(random.randFloatRange(m_layerMinY, m_layerMaxY)); // MA 0x001f7110
    setPosition(pos);                                                            // MA 0x000e76b0
    MoeEntity* root = m_library != nullptr ? m_library->root() : nullptr;        // MA 0x00071640
    if (root != nullptr) {
        for (MoeEntity* e = root->child(); e != nullptr; e = e->sibling()) {
            if (e->isKindOf(classId("MAEnvironment")))
                static_cast<MAEnvironment*>(e)->getWind(&m_windDirection, &m_windSpeed); // MA 0x000d4eb0
        }
    }
    return true;
}

// MA 0x0011c810 MACloud::CopyFrom. The original asks IsKindOf(MACloud) of
// the source and ignores the answer. OpenMA: copied only from an MACloud.
void MACloud::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MACloud"))) {
        const auto& s = static_cast<const MACloud&>(src);
        m_layerMinY = s.m_layerMinY;
        m_layerMaxY = s.m_layerMaxY;
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x0011c730 MACloud::GetClassInfo
const moe::ClassInfo* MACloud::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACloud");
    return info;
}

// MA 0x0011cdd0 MACloud::SaveProperties
bool MACloud::saveProperties(moe::PropertyBag& bag) {
    bag.set("CloudLayerMinY", Variant::makeFloat(m_layerMinY));
    bag.set("CloudLayerMaxY", Variant::makeFloat(m_layerMaxY));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x0011cf50 MACloud::LoadProperties: AsFloat's x87 results stored as
// floats.
bool MACloud::loadProperties(const moe::PropertyBag& bag) {
    m_layerMinY = bag.get("CloudLayerMinY", Variant::makeFloat(m_layerMinY)).asFloat();
    m_layerMaxY = bag.get("CloudLayerMaxY", Variant::makeFloat(m_layerMaxY)).asFloat();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

} // namespace ma::game
