#include "game/gui/MAComponentDirecticator.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/gui/MAComponentLink.h"
#include "game/gui/MAComponentRadar.h"
#include "game/mission/MissionState.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace {

// 128 (0x002eb7c0), 1 and -1 (0x002e8dc0, 0x002e8dc4).
constexpr float kAlphaScale = 128.0f;
constexpr std::int32_t kMaxAlpha = 0x80;

// The current objective's record, or none (OpenMA: the original indexes the
// records with the current objective, which AdvanceCurrent can leave at 10,
// one past them).
const MissionObjective* currentObjective() {
    const MissionState& state = MissionState::get();
    const std::int32_t index = state.currentObjective(); // 0x00387ec8
    if (index < 0 || index >= MissionState::kObjectiveCount)
        return nullptr;
    return &state.objective(index);
}

} // namespace

// MA 0x000bce40 MAComponentDirecticator::ctor
MAComponentDirecticator::MAComponentDirecticator() = default;

// MA 0x000bcec0 MAComponentDirecticator::dtor, MA 0x000bcff0 MAComponentDirecticator::ScalarDeletingDtor
MAComponentDirecticator::~MAComponentDirecticator() = default;

// MA 0x000bcf90 MAComponentDirecticator::Create
std::unique_ptr<engine::RuntimeObj> MAComponentDirecticator::create() {
    return std::make_unique<MAComponentDirecticator>();
}

std::uint32_t MAComponentDirecticator::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentDirecticator");
    return id;
}

// MA 0x000bce30 MAComponentDirecticator::GetRuntimeClass
const moe::ClassInfo& MAComponentDirecticator::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentDirecticator");
    return info;
}

// MA 0x000bdc00 MAComponentDirecticator::LoadProperties
bool MAComponentDirecticator::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_linkedId = bag.get("LinkedID", Variant::makeUInt32(m_linkedId)).asUInt32();
    m_minAlpha = bag.get("MinimumAlpha", Variant::makeFloat(m_minAlpha)).asFloat();
    m_maxAlpha = bag.get("MaximumAlpha", Variant::makeFloat(m_maxAlpha)).asFloat();
    m_minTimeAtExtreme = bag.get("MinTimeAtExtreme", Variant::makeFloat(m_minTimeAtExtreme)).asFloat();
    m_maxTimeAtExtreme = bag.get("MaxTimeAtExtreme", Variant::makeFloat(m_maxTimeAtExtreme)).asFloat();
    m_timeChanging = bag.get("TimeChanging", Variant::makeFloat(m_timeChanging)).asFloat();
    m_maxDistanceFactor = bag.get("MaxDistanceFactor", Variant::makeFloat(m_maxDistanceFactor)).asFloat();
    return MAComponentCompass::loadProperties(bag);
}

// MA 0x000bd780 MAComponentDirecticator::WriteAttributes
bool MAComponentDirecticator::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("LinkedID", Variant::makeUInt32(m_linkedId));
    bag.set("MinimumAlpha", Variant::makeFloat(m_minAlpha));
    bag.set("MaximumAlpha", Variant::makeFloat(m_maxAlpha));
    bag.set("MinTimeAtExtreme", Variant::makeFloat(m_minTimeAtExtreme));
    bag.set("MaxTimeAtExtreme", Variant::makeFloat(m_maxTimeAtExtreme));
    bag.set("TimeChanging", Variant::makeFloat(m_timeChanging));
    bag.set("MaxDistanceFactor", Variant::makeFloat(m_maxDistanceFactor));
    return MAComponentCompass::saveProperties(bag);
}

// MA 0x000bcee0 MAComponentDirecticator::Initialize (assembly)
bool MAComponentDirecticator::initialize() {
    if (!MAComponentCompass::initialize())
        return false;
    MAComponentLink::setLinkClassFilter(MAComponentRadar::staticClassId()); // MA 0x000c32f0 (0x00384928)
    m_radar = MAComponentLink::findLinked(m_form, m_linkedId);              // MA 0x000c3380
    if (const MAComponentRadar* radar = MAComponentRadar::from(m_radar)) {
        const float distance = radar->radarDistance(); // +0x178
        // `test ah, 0x41`: 1.0 replaces a distance below it (a NaN stays).
        m_radarDistance = (1.0f > distance) ? 1.0f : distance;
    }
    return true;
}

// MA 0x000bd010 MAComponentDirecticator::Update (assembly)
bool MAComponentDirecticator::update() {
    if (!GoGuiComponent::update()) // MA 0x0008b690
        return false;
    if (m_radar == nullptr || !m_radar->isKindOf(MAComponentRadar::staticClassId())) {
        m_componentFlags &= ~kVisible;
        prepareDraw(); // OpenMA: the frame-rate split of Render
        return true;
    }
    m_componentFlags |= kVisible;
    const X87 range = static_cast<X87>(m_maxAlpha) - static_cast<X87>(m_minAlpha);
    X87 alpha;
    if (m_direction > 0.0f)
        alpha = static_cast<X87>(m_timer) / static_cast<X87>(m_timeChanging) * range +
                static_cast<X87>(m_minAlpha);
    else if (m_direction < 0.0f)
        alpha = static_cast<X87>(m_maxAlpha) -
                static_cast<X87>(m_timer) / static_cast<X87>(m_timeChanging) * range;
    else // holding (or NaN): the extreme the last ramp reached
        alpha = (m_previousDirection > 0.0f) ? m_maxAlpha : m_minAlpha;
    std::int32_t textureAlpha = ftol32(alpha * static_cast<X87>(kAlphaScale)); // MA 0x001d0a50
    if (textureAlpha < 0)
        textureAlpha = 0;
    else if (textureAlpha > kMaxAlpha)
        textureAlpha = kMaxAlpha;
    m_textureAlpha = textureAlpha;
    // The frame time (the double 0x00364600) plus the timer, stored as a
    // float; the unrounded sum is what the ends are tested with.
    const X87 timer = engine::gameTimer().frameDt() + static_cast<X87>(m_timer);
    m_timer = static_cast<float>(timer);
    bool turn;
    if (m_direction == 0.0f) {
        X87 t = static_cast<X87>(m_targetDistance) /
                (static_cast<X87>(m_radarDistance) * static_cast<X87>(m_maxDistanceFactor));
        if (m_previousDirection > 0.0f)
            t = static_cast<X87>(1.0f) - t;
        X87 hold = (static_cast<X87>(m_maxTimeAtExtreme) - static_cast<X87>(m_minTimeAtExtreme)) * t +
                   static_cast<X87>(m_minTimeAtExtreme);
        // The upper clamp is MaxDistanceFactor in the original, not
        // MaxTimeAtExtreme (kept).
        if (hold < static_cast<X87>(m_minTimeAtExtreme))
            hold = m_minTimeAtExtreme;
        else if (hold > static_cast<X87>(m_maxDistanceFactor))
            hold = m_maxDistanceFactor;
        turn = timer > hold;
    } else {
        turn = timer > static_cast<X87>(m_timeChanging);
    }
    if (turn) {
        const float previous = m_direction;
        m_timer = 0.0f;
        m_direction = static_cast<float>(static_cast<X87>(m_previousDirection) * static_cast<X87>(-1.0f));
        m_previousDirection = previous;
    }
    prepareDraw(); // OpenMA: the frame-rate split of Render
    return true;
}

// MA 0x000bd3d0 (assembly)
X87 MAComponentDirecticator::headingAngle() {
    m_draw = true;
    const auto angle = static_cast<float>(MAComponentCompass::headingAngle() + static_cast<X87>(kHalfPi));
    if (m_vehicle != nullptr) {
        // MA 0x000e5e30 MACorporal::GetPhysicsBody (its answer unused), then
        // the vehicle's scene node (+0xa8).
        const MACorporal* corporal = asCorporal(m_vehicle);
        engine::SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr;
        if (node != nullptr) {
            const Vec3 position = node->worldPosition(); // MA 0x0004c900
            const Vec3 target = findObjectiveTarget(position);
            const Vec3 direction{
                static_cast<float>(static_cast<X87>(target.x) - position.x),
                static_cast<float>(static_cast<X87>(target.y) - position.y),
                static_cast<float>(static_cast<X87>(target.z) - position.z),
            };
            Transform transform;
            transform.setDirectionUp(direction, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f56e0
            float yaw = 0.0f;
            float pitch = 0.0f;
            float roll = 0.0f;
            transform.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
            return static_cast<X87>(yaw) + static_cast<X87>(angle);
        }
    }
    m_draw = false;
    return angle;
}

// MA 0x000bd1e0 (assembly)
Vec3 MAComponentDirecticator::findObjectiveTarget(const Vec3& from) {
    Vec3 result{0.0f, 0.0f, 0.0f};
    bool found = false;
    float bestDistance = kFarAway;
    const MissionObjective* objective = m_vehicle != nullptr ? currentObjective() : nullptr;
    if (objective != nullptr && objective->enabled && !objective->complete && !objective->objects.empty()) {
        float bestSquared = kFarAway;
        engine::MoeEntityLibrary* library = m_vehicle->library(); // +0x68
        for (const std::uint32_t uid : objective->objects) {
            // OpenMA: no entity without a library (the original reads
            // through it).
            engine::MoeEntity* entity =
                library != nullptr ? library->findInUidMap(uid) : nullptr; // MA 0x0006bf10
            if (entity == nullptr || !entity->isKindOf(class_ids::MACorporal()))
                continue;
            if (entity->uid() == m_vehicle->uid()) // +0x28
                continue;
            const MACorporal* corporal = asCorporal(entity);
            engine::SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr; // +0xa8
            if (node == nullptr)
                continue;
            const Vec3 position = node->worldPosition(); // MA 0x0004c900
            const Vec3 offset{
                static_cast<float>(static_cast<X87>(position.x) - from.x),
                static_cast<float>(static_cast<X87>(position.y) - from.y),
                static_cast<float>(static_cast<X87>(position.z) - from.z),
            };
            const X87 squared = offset.lengthSquared(); // MA 0x00053e50
            // `test ah, 5 / jp`: strictly less, ordered.
            if (squared < static_cast<X87>(bestSquared)) {
                bestSquared = static_cast<float>(squared);
                bestDistance =
                    static_cast<float>(math::fastLength3(offset.x, offset.y, offset.z)); // MA 0x00030110
                found = true;
                result = position;
            }
        }
        if (found) {
            m_targetDistance = bestDistance;
            return result;
        }
    }
    m_draw = false;
    return result;
}

} // namespace ma::game
