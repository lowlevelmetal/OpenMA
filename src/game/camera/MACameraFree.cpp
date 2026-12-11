#include "game/camera/MACameraFree.h"

#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/G15Pending.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MADummyObj.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

namespace pending = g15_pending;

// MA 0x0013eb40 MACameraFree::MACameraFree
MACameraFree::MACameraFree() = default;

// MA 0x0013ebd0 MACameraFree::Create
std::unique_ptr<MoeEntity> MACameraFree::create() {
    return std::make_unique<MACameraFree>();
}

// MA 0x0013eb60 MACameraFree::~MACameraFree, MA 0x0013eca0 (scalar deleting)
MACameraFree::~MACameraFree() = default;

// MA 0x0013eb30 MACameraFree::GetClassInfo
const moe::ClassInfo* MACameraFree::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACameraFree");
    return info;
}

// MA 0x0013efc0 MACameraFree::Validate
bool MACameraFree::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (m_parent == nullptr) {
        error = "MACameraFree must have a parent";
        return false;
    }
    if (m_parent->isKindOf(classId("MAPlayer")))
        return true;
    error = "MACameraFree parent must be an MAPlayer class";
    return false;
}

// MA 0x0013eb80 MACameraFree::IsValidParent
bool MACameraFree::isValidParent(MoeEntity* parent) {
    return parent != nullptr && parent->isKindOf(classId("MAPlayer")); // then MA 0x00070d30
}

// MA 0x0013ebc0
const char* MACameraFree::typeName() const {
    return "Camera - Free";
}

// MA 0x0013ecc0 MACameraFree::Activate
bool MACameraFree::activate() {
    MoeEntity* parent = m_parent;
    if (parent == nullptr || !parent->isKindOf(classId("MAPlayer")))
        return false;
    const bool activated = MACamera::activate(); // MA 0x00140120
    // The player's slot 24 (MADummyObj's position, MA 0x000d3cb0).
    const Vec3 at = static_cast<MADummyObj*>(parent)->position();
    const Vec3 above{at.x, static_cast<float>(static_cast<X87>(at.y) + 10.0f), at.z};
    if (m_node != nullptr)          // OpenMA: the original moves the node it may not have made
        m_node->setPosition(above); // slot 12 (+0x30)
    return activated;
}

// MA 0x0013ed40 MACameraFree::Move. The sums round as the original's
// registers do: x after the up step, y once at the end, z after the forward
// step; the right step's x uses the unrounded speed, y and z the rounded.
void MACameraFree::move(float forward, float lateral, float up, float yaw, float pitch, float roll) {
    if (m_node == nullptr)
        return;
    Transform rotation = m_node->rotation(); // MA 0x0004c210 (a copy)
    Vec3 f;
    Vec3 u;
    rotation.getDirectionUp(&f, &u); // MA 0x001f57d0
    // right = up x forward, unrounded.
    const X87 ry = static_cast<X87>(u.z) * f.x - static_cast<X87>(f.z) * u.x;
    const X87 rz = static_cast<X87>(f.y) * u.x - static_cast<X87>(u.y) * f.x;
    const X87 rx = static_cast<X87>(u.y) * f.z - static_cast<X87>(u.z) * f.y;
    const X87 speed = engine::gameTimer().frameDt() * kMoveSpeed;
    const X87 along = static_cast<X87>(forward) * speed;
    f.x = static_cast<float>(f.x * along);
    f.y = static_cast<float>(f.y * along);
    f.z = static_cast<float>(f.z * along);
    const X87 rise = static_cast<X87>(up) * speed;
    u.x = static_cast<float>(u.x * rise);
    u.y = static_cast<float>(u.y * rise);
    u.z = static_cast<float>(u.z * rise);
    const X87 across = speed * lateral;
    const float acrossStored = static_cast<float>(across);
    const Vec3 right{static_cast<float>(across * rx), static_cast<float>(static_cast<X87>(acrossStored) * ry),
                     static_cast<float>(static_cast<X87>(acrossStored) * rz)};
    const Vec3& at = m_node->position(); // MA 0x0004c200
    const X87 sx = static_cast<X87>(f.x) + at.x;
    const X87 sy = static_cast<X87>(f.y) + at.y;
    const float sz = static_cast<float>(static_cast<X87>(f.z) + at.z);
    const float x2 = static_cast<float>(sx + u.x);
    const X87 y2 = sy + u.y;
    const X87 z2 = static_cast<X87>(sz) + u.z;
    Vec3 next{static_cast<float>(static_cast<X87>(x2) + right.x), static_cast<float>(y2 + right.y),
              static_cast<float>(z2 + right.z)};
    if (pending::MATerrain_heightXZ(next.x, next.z) + kMinClearance > next.y) // MA 0x000de970
        next.y = static_cast<float>(pending::MATerrain_heightXZ(next.x, next.z) + kMinClearance);
    m_node->setPositionChecked(next); // slot 30 (+0x78)
    float y = 0.0f;
    float p = 0.0f;
    float r = 0.0f;
    rotation.getEuler(&y, &p, &r); // MA 0x001f5750
    const X87 turn = engine::gameTimer().frameDt() * kTurnRate;
    y = static_cast<float>(static_cast<X87>(yaw) * turn + y);
    p = static_cast<float>(static_cast<X87>(pitch) * turn + p);
    r = static_cast<float>(r - turn * roll);
    rotation.setEuler(y, p, r);           // MA 0x001f5580
    m_node->setRotationChecked(rotation); // slot 31 (+0x7c)
}

} // namespace ma::game
