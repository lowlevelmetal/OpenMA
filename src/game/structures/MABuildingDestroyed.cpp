#include "game/structures/MABuildingDestroyed.h"

#include "core/Crc32.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/frontend/PlayerProfile.h"
#include "game/mech/MAMech.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;
namespace {

// MA 0x001271d0's constants.
constexpr std::int32_t kShakeMinHitPoints = 200;       // shaking only above
constexpr std::int32_t kShakeHitPointsPerUnit = 1500;  // amplitude = max hp / 1500 (integer)
constexpr double kShakeMaxAmplitude = 0.25;            // 0x304738 (double), compared
constexpr float kShakeMaxAmplitudeF = 0.25f;           // 0x2eba2c, loaded instead
constexpr float kShakeBaseAmplitude = 0.1f;            // 0x2e8678
constexpr float kRumbleFadePerMs = 0.002f;             // 0x304734
constexpr float kRumbleRange = 300.0f;                 // 0x304730
constexpr float kRumbleInverseRange = 0.0033333334f;   // 0x300020
constexpr float kRumbleMaxStrength = 0.9f;             // 0x2fc334
constexpr float kHeavyRumbleRange = 180.0f;            // 0x2fd4dc
constexpr std::int32_t kHeavyRumbleMinHitPoints = 500; // the second motor only above
constexpr std::uint32_t kRemoveDelayMs = 20000;        // after the damage ends

// The strength rule both rumbles share: a draw below 0 gives 0, one above
// 0.9 gives 0.9 (the first test on the unrounded draw, the second on the
// float stored).
float clampStrength(X87 draw) {
    float strength = static_cast<float>(draw);
    if (draw < 0.0)
        strength = 0.0f;
    else if (strength > kRumbleMaxStrength)
        strength = kRumbleMaxStrength;
    return strength;
}

void startRumble(std::int32_t port, int motor, float strength, std::uint32_t durationMs) {
    if (input::InputLayer* input = World::inputLayer()) // OpenMA: no input layer in tests
        input->rumble().start(port, motor, strength, durationMs, false, engine::gameTimer().gameTimeMs());
}

} // namespace

// MA 0x00126fd0 MABuildingDestroyed::MABuildingDestroyed
MABuildingDestroyed::MABuildingDestroyed() {
    m_corporalFlags &= ~cf::Flag4;
    m_indestructible = false;
}

// MA 0x00127690 MABuildingDestroyed::Create
std::unique_ptr<MoeEntity> MABuildingDestroyed::create() {
    return std::make_unique<MABuildingDestroyed>();
}

// MA 0x00127050 (scalar deleting), MA 0x00126e40 (the destructor); the
// observer's thunk MA 0x00126fc0.
MABuildingDestroyed::~MABuildingDestroyed() = default;

// MA 0x00126f00
const char* MABuildingDestroyed::typeName() const {
    return "Building (Destroyed)";
}

// MA 0x001271d0 MABuildingDestroyed::Update. While the damage lasts and the
// building had more than 200 hit points, every active camera's node is moved
// by a random offset of up to a (z, y, x drawn in that order from the game
// RNG) and, for each local player in a vehicle (inside the camera loop, as
// the original has it), the pads rumble: a player more than 300 away ends
// the whole Update for this frame.
void MABuildingDestroyed::update(std::uint32_t /*dtMs*/) {
    const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
    if (m_damageEnd < now)
        setCollidable(false); // slot 5
    if (!m_ambientPlayed) {
        playAmbientEvent(); // MA 0x000e83c0
        m_ambientPlayed = true;
    }
    if (m_sourceMaxHitPoints > kShakeMinHitPoints && now < m_damageEnd) {
        GameRandom& rng = GameRandom::get();                                    // MA 0x000c74a0
        const std::vector<MACamera*>& cameras = CameraManager::get().cameras(); // MA 0x00011820
        X87 amplitude = static_cast<X87>(m_sourceMaxHitPoints / kShakeHitPointsPerUnit);
        if (amplitude > kShakeMaxAmplitude)
            amplitude = kShakeMaxAmplitudeF;
        const float a = static_cast<float>(amplitude + static_cast<X87>(kShakeBaseAmplitude));
        for (MACamera* camera : cameras) {
            if (camera == nullptr || !camera->viewEnabled()) // +0xba
                continue;
            engine::SceneNode* node = camera->renderNode(); // +0x9c
            if (node == nullptr)                            // OpenMA
                continue;
            const Vec3& position = node->position(); // MA 0x0004c200
            const float lo = -a;
            const float z = static_cast<float>(rng.randFloatRange(lo, a) + static_cast<X87>(position.z));
            const float y = static_cast<float>(rng.randFloatRange(lo, a) + static_cast<X87>(position.y));
            const float x = static_cast<float>(rng.randFloatRange(lo, a) + static_cast<X87>(position.x));
            node->setPosition(Vec3{x, y, z}); // slot 12
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(PlayerList::players().size()); ++i) {
                MoeEntity* player = PlayerList::getPlayer(i, nullptr); // MA 0x000d2770
                if (!player_access::isLocal(player))                   // +0xc2
                    continue;
                MoeEntity* vehicle = player_access::vehicle(player); // MA 0x000d2880
                if (vehicle == nullptr)
                    continue;
                const std::int32_t port = player_access::port(player); // MA 0x000d2390
                bool vibration = profiles::slot(0).vibration();        // 0x0038637d
                if (player_access::localIndex(player) > 0)             // MA 0x000d2700
                    vibration = profiles::slot(1).vibration();         // 0x00384b0d
                std::uint32_t left = m_damageEnd - now;
                if (left < 1)
                    left = 1;
                const X87 fadeX = static_cast<X87>(left) * static_cast<X87>(kRumbleFadePerMs);
                float fade = static_cast<float>(fadeX);
                if (fadeX > 1.0)
                    fade = 1.0f;
                const MACorporal* vehicleCorporal = asCorporal(vehicle);
                const engine::MoePhysicsBody* vehicleBody =
                    vehicleCorporal != nullptr ? vehicleCorporal->physicsBody() : nullptr; // MA 0x000e5e30
                const engine::MoePhysicsBody* body = physicsBody();
                if (vehicleBody == nullptr || body == nullptr) // OpenMA: the original reads them unchecked
                    continue;
                const Vec3 from = vehicleBody->state().position; // +0x48
                const Vec3& to = body->state().position;
                const X87 dx = static_cast<X87>(to.x) - from.x;
                const X87 dy = static_cast<X87>(to.y) - from.y;
                const X87 dz = static_cast<X87>(to.z) - from.z;
                const X87 distance = math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx));
                const float distanceF = static_cast<float>(distance);
                if (distance > kRumbleRange)
                    return;
                const X87 nearnessX = static_cast<X87>(kRumbleRange) - distanceF;
                float nearness = static_cast<float>(nearnessX);
                if (nearnessX > kRumbleRange)
                    nearness = kRumbleRange;
                else if (nearness < 1.0f)
                    nearness = 1.0f;
                if (port <= -1 || !asMech(vehicle)->playerRumbleOn() || !vibration) // MA 0x000ef5c0
                    continue;
                const float hi = static_cast<float>(static_cast<X87>(nearness) * kRumbleInverseRange *
                                                        static_cast<X87>(kRumbleMaxStrength) +
                                                    static_cast<X87>(a));
                const float strength = clampStrength(rng.randFloatRange(0.0f, hi));
                std::int32_t ms = rng.randRange(100, 500);
                if (ms < 100)
                    ms = 100;
                else if (ms > 500)
                    ms = 500;
                const std::uint32_t durationMs = ftolU32(static_cast<X87>(ms) * static_cast<X87>(fade));
                startRumble(port, input::Rumble::kRight,
                            static_cast<float>(static_cast<X87>(strength) * static_cast<X87>(fade)),
                            durationMs); // MA 0x0001c7e0
                if (m_sourceMaxHitPoints > kHeavyRumbleMinHitPoints && distanceF < kHeavyRumbleRange) {
                    const float heavyHi = static_cast<float>(static_cast<X87>(a) + kRumbleMaxStrength);
                    const float heavy = clampStrength(rng.randFloatRange(0.0f, heavyHi));
                    std::int32_t heavyMs = rng.randRange(150, 1000);
                    if (heavyMs < 150)
                        heavyMs = 150;
                    else if (heavyMs > 1000)
                        heavyMs = 1000;
                    startRumble(port, input::Rumble::kLeft, heavy, static_cast<std::uint32_t>(heavyMs));
                }
            }
        }
    }
    if (m_damageEnd + kRemoveDelayMs < now) {
        if (m_node != nullptr) {
            m_corporalFlags &= ~cf::Flag80000;
            m_node->setOwner(nullptr); // MA 0x0004c160
        }
        setPendingDelete(true); // MA 0x0006d6a0
    }
}

// MA 0x00127070 MABuildingDestroyed::Activate
bool MABuildingDestroyed::activate() {
    if (!MACorporal::activate())
        return false;
    m_damageEnd = m_damageDuration + engine::gameTimer().gameTimeMs();
    m_corporalFlags &= ~cf::StaticModel;
    setCollidable(true); // slot 5
    m_indestructible = false;
    m_unknown11c = 0;
    m_collisionType = 2;
    if (m_node != nullptr)
        m_interiorNode = m_node->findByHash(crc32::hashStringNoCase("INTERIOR"), 1); // slot 22
    return true;
}

// MA 0x00126e70 MABuildingDestroyed::OnRemove
void MABuildingDestroyed::onRemove() {
    MACorporal::onRemove();
}

// MA 0x00126f70 MABuildingDestroyed::CopyFrom
void MABuildingDestroyed::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (const MABuildingDestroyed* other = asBuildingDestroyed(&src)) {
        m_damageRate = other->m_damageRate;
        m_damageDuration = other->m_damageDuration;
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x00126e30 MABuildingDestroyed::GetClassInfo
const moe::ClassInfo* MABuildingDestroyed::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MABuildingDestroyed");
    return info;
}

// MA 0x00126f10 MABuildingDestroyed::OnMessage
void MABuildingDestroyed::handleMessage(engine::MoeMsg& msg) {
    MACorporal::handleMessage(msg); // MA 0x000e8c40
    if (msg.type() == 0x65)
        onDamageMessage(msg); // MA 0x000e5e40
}

// MA 0x00127740 MABuildingDestroyed::SaveProperties
bool MABuildingDestroyed::saveProperties(moe::PropertyBag& bag) {
    bag.set("DamageRate", Variant::makeFloat(m_damageRate));
    bag.set("DamageDuration", Variant::makeUInt32(m_damageDuration));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x001278c0 MABuildingDestroyed::LoadProperties
bool MABuildingDestroyed::loadProperties(const moe::PropertyBag& bag) {
    m_damageRate = bag.get("DamageRate", Variant::makeFloat(m_damageRate)).asFloat();
    m_damageDuration = bag.get("DamageDuration", Variant::makeUInt32(m_damageDuration)).asUInt32();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

MABuildingDestroyed* asBuildingDestroyed(MoeEntity* entity) {
    return entity && entity->isKindOf(engine::classId("MABuildingDestroyed"))
               ? static_cast<MABuildingDestroyed*>(entity)
               : nullptr;
}

const MABuildingDestroyed* asBuildingDestroyed(const MoeEntity* entity) {
    return asBuildingDestroyed(const_cast<MoeEntity*>(entity));
}

} // namespace ma::game
