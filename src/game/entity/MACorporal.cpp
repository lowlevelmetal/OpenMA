// MACorporal: construction, properties, templates, validation, the model and
// activation (unit G04). The frame's work (update, collisions, damage,
// effects, weapons) is in MACorporalFrame.cpp.
#include "game/entity/MACorporal.h"

#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundVoice.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "fmt/IniFile.h"
#include "game/entity/G04Pending.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/mission/ResourceCache.h"
#include "game/player/MAPlayer.h"
#include "game/subobj/MAModSubObject.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"

#include <cstring>
#include <format>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;
namespace pending = g04_pending;
namespace cf = corporal_flag;

namespace {

// MA 0x00024920 File::Exists on the game's file manager (the original's
// FileManager singleton, MA 0x00026790; OpenMA: the World's default one,
// which the application sets). Nothing exists without one.
bool fileExists(const std::string& path) {
    const vfs::FileManager* files = World::defaultFileManager();
    return files != nullptr && files->exists(path);
}

// MA 0x002ea128: degrees to radians as the float the code multiplies by.
constexpr float kDegToRad = 0.017453292f;

// MA 0x00387df8: the modifier FindTargetNodeCallback found.
MoeEntity* s_targetModifier = nullptr;
// MA 0x00387e00, 0x00387e04: the disabled marker's meshes, built on demand
// and handed to the marker node that takes them.
mgMesh* s_markerCone = nullptr;
mgMesh* s_markerSphere = nullptr;

// The flag bit `mask` of `flags` set to `on`.
std::uint32_t withFlag(std::uint32_t flags, std::uint32_t mask, bool on) {
    return on ? (flags | mask) : (flags & ~mask);
}

// The string a Variant holds, up to its first NUL (the original assigns
// strlen() characters of AsString's buffer).
std::string cString(const Variant& v) {
    const std::string s = v.asString();
    return std::string(s.c_str());
}

} // namespace

// --- lifetime ----------------------------------------------------------------------------

// MA 0x000eb280 MACorporal::MACorporal
MACorporal::MACorporal() {
    m_byte80 = 1;
    // Flag 0x100 cleared, 0x400 and 0x8 (MoeEntity's group flag, which
    // MoeEntity's constructor clears) set: OR 0x408 in the original.
    m_flags = (m_flags & ~ma_flag::NoDamage) | ma_flag::Flag400 | engine::moe_flag::Group;
    // MA 0x000e5880 MACorporal::AllocPhysicsInfo: the record comes from the
    // "Moe\PhysicsInfo" MemPool (0x2c bytes, 0x100 per block) in the
    // original and is zeroed; the port allocates it.
    m_physicsInfo = std::make_unique<CorporalPhysicsInfo>();
}

// MA 0x000eb4c0: the body deleted (its slot 0), the physics info freed, then
// the strings, the road nodes and MAEntity's members.
MACorporal::~MACorporal() {
    if (m_body) {
        delete m_body; // its slot 0, MA 0x000f10d0
        m_body = nullptr;
    }
    m_physicsInfo.reset();
}

// MA 0x000eb5c0 MACorporal::Create
std::unique_ptr<MoeEntity> MACorporal::create() {
    return std::make_unique<MACorporal>();
}

// MA 0x000e5950 MACorporal::GetClassInfo
const moe::ClassInfo* MACorporal::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACorporal");
    return info;
}

// MA 0x000e5fb0
const char* MACorporal::typeName() const {
    return "Generic 3D Object";
}

// MA 0x000cec20 (unit G02's body)
void MACorporal::setCollidable(bool collidable) {
    MoeEntity::setCollidable(collidable);
    if (m_node)
        m_node->setCollidable(collidable, 1);
}

// MA 0x000cfb70 (unit G21's body)
bool MACorporal::isCollidable() const {
    return m_collidable;
}

// --- properties --------------------------------------------------------------------------

// MA 0x000eb690 MACorporal::SaveProperties: the keys in the original's order,
// the physics values from the body once it exists, then MAEntity's.
bool MACorporal::saveProperties(moe::PropertyBag& bag) {
    bag.set("CorporalDecalMaterial", Variant::makeString(m_decalMaterial));
    if (!m_body)
        bag.set("CorporalPos", Variant::makeVec3(m_physicsInfo->position));
    else
        bag.set("CorporalPos", Variant::makeVec3(m_body->state().position));
    bag.set("Corporal3DObj", Variant::makeString(m_modelPath));
    bag.set("CorporalMTB", Variant::makeString(m_mtbPath));
    bag.set("CorporalForceLandHeight", Variant::makeInt32((m_corporalFlags & cf::ForceLandHeight) ? 1 : 0));
    bag.set("CorporalGameCritical", Variant::makeInt32((m_corporalFlags & cf::GameCritical) ? 1 : 0));
    bag.set("CorporalShadowType", Variant::makeInt32(m_shadowType));
    bag.set("CorporalCastShadows", Variant::makeInt32((m_corporalFlags & cf::CastShadows) ? 1 : 0));
    if (!m_body) {
        const CorporalPhysicsInfo& p = *m_physicsInfo;
        bag.set("CorporalMass", Variant::makeFloat(p.mass));
        bag.set("CorporalMaxSpeed", Variant::makeFloat(p.maxSpeed));
        bag.set("CorporalMaxAccel", Variant::makeFloat(p.maxAccel));
        bag.set("CorporalMaxAngularSpeed", Variant::makeFloat(p.maxAngularSpeed));
        bag.set("CorporalMaxAngularAccel", Variant::makeFloat(p.maxAngularAccel));
        bag.set("CorporalGravity", Variant::makeFloat(p.gravity));
        bag.set("CorporalCollision", Variant::makeFloat(p.collision));
        bag.set("CorporalHeading", Variant::makeFloat(p.heading));
    } else {
        bag.set("CorporalMass", Variant::makeFloat(m_body->mass()));
        bag.set("CorporalMaxSpeed", Variant::makeFloat(m_body->maxSpeed()));
        bag.set("CorporalMaxAccel", Variant::makeFloat(m_body->maxAccel()));
        bag.set("CorporalMaxAngularSpeed", Variant::makeFloat(m_body->maxRotationSpeed()));
        bag.set("CorporalMaxAngularAccel", Variant::makeFloat(m_body->maxRotationAccel()));
        bag.set("CorporalGravity", Variant::makeFloat(m_body->gravity().y));
        bag.set("CorporalCollision", Variant::makeFloat(m_body->collisionCoeff()));
        bag.set("CorporalHeading", Variant::makeFloat(m_body->state().angles().x));
    }
    bag.set("WeaponLoadout", Variant::makeUInt32(m_weaponLoadoutUid));
    bag.set("CorporalDestroyed", Variant::makeUInt32(m_destroyedTemplate));
    bag.set("HitEffect", Variant::makeUInt32(m_hitEffect));
    bag.set("DestroyedEffect", Variant::makeUInt32(m_destroyedEffect));
    bag.set("ModelSwapDelay", Variant::makeFloat(m_modelSwapDelay));
    const auto flag = [&](std::uint32_t mask) {
        return Variant::makeInt32((m_corporalFlags & mask) ? 1 : 0);
    };
    bag.set("ForcesCameraUp", flag(cf::ForcesCameraUp));
    bag.set("TransparentBlockingCamera", flag(cf::TransparentBlockingCamera));
    bag.set("MechStepDestroy", flag(cf::MechCrush));
    bag.set("TreeGroup", flag(cf::TreeGroup));
    bag.set("MechTopples", flag(cf::MechTopples));
    bag.set("IsFlammable", flag(cf::IsFlammable));
    bag.set("IsCombustible", flag(cf::IsCombustible));
    bag.set("LightsDisabled", flag(cf::LightsDisabled));
    bag.set("LightsOn", flag(cf::LightsOn));
    bag.set("DontExecuteOrPoseExecute", flag(cf::Removed));
    bag.set("SoundEvent", Variant::makeString(m_soundEvent));
    return MAEntity::saveProperties(bag);
}

// MA 0x000ecee0 MACorporal::LoadProperties: each key with the current value
// as its default except where noted; the physics values go to the physics
// info while it exists (always, before Activate), else to the body.
bool MACorporal::loadProperties(const moe::PropertyBag& bag) {
    const auto readFlag = [&](std::string_view key, std::uint32_t mask, bool fallback) {
        const bool on = bag.get(key, Variant::makeInt32(fallback ? 1 : 0)).asInt32() != 0;
        m_corporalFlags = withFlag(m_corporalFlags, mask, on);
    };
    const auto readBoolFlag = [&](std::string_view key, std::uint32_t mask) {
        // Read through Variant::AsBool (the slot's byte), the default int32.
        const bool fallback = (m_corporalFlags & mask) != 0;
        const bool on = bag.get(key, Variant::makeInt32(fallback ? 1 : 0)).asBool();
        m_corporalFlags = withFlag(m_corporalFlags, mask, on);
    };
    const auto has = [&](std::uint32_t mask) { return (m_corporalFlags & mask) != 0; };

    readFlag("LightsDisabled", cf::LightsDisabled, has(cf::LightsDisabled));
    readFlag("LightsOn", cf::LightsOn, has(cf::LightsOn));
    m_decalMaterial = cString(bag.get("CorporalDecalMaterial", Variant::makeString(m_decalMaterial)));
    m_modelPath = cString(bag.get("Corporal3DObj", Variant::makeString("")));
    m_mtbPath = cString(bag.get("CorporalMTB", Variant::makeString("")));
    readFlag("CorporalForceLandHeight", cf::ForceLandHeight, false);
    readFlag("CorporalGameCritical", cf::GameCritical, false);
    readFlag("CorporalCastShadows", cf::CastShadows, has(cf::CastShadows));
    m_shadowType = bag.get("CorporalShadowType", Variant::makeInt32(m_shadowType)).asInt32();
    if (m_shadowType == 0)
        m_corporalFlags &= ~cf::CastShadows;
    m_weaponLoadoutUid = bag.get("WeaponLoadout", Variant::makeUInt32(m_weaponLoadoutUid)).asUInt32();

    const Vec3 pos = bag.get("CorporalPos", Variant::makeVec3(Vec3{})).asVec3();
    if (!m_physicsInfo) {
        if (m_body)
            m_body->state().position = pos;
    } else {
        m_physicsInfo->position = pos;
    }
    const float heading = bag.get("CorporalHeading", Variant::makeFloat(0.0f)).asFloat();
    if (!m_physicsInfo) {
        if (m_body) {
            Vec3 a = m_body->state().angles();
            a.x = heading;
            m_body->state().setAngles(a);
        }
    } else {
        m_physicsInfo->heading = heading;
    }
    m_forceLandHeight = has(cf::ForceLandHeight);
    m_initialHeight = position().y;

    // MA 0xc1200000: the gravity's default, -10.
    if (!m_physicsInfo) {
        m_body->setMass(bag.get("CorporalMass", Variant::makeFloat(0.0f)).asFloat());
        m_body->setMaxSpeed(bag.get("CorporalMaxSpeed", Variant::makeFloat(0.0f)).asFloat());
        m_body->setMaxAccel(bag.get("CorporalMaxAccel", Variant::makeFloat(0.0f)).asFloat());
        m_body->setMaxRotationSpeed(bag.get("CorporalMaxAngularSpeed", Variant::makeFloat(0.0f)).asFloat());
        m_body->setMaxRotationAccel(bag.get("CorporalMaxAngularAccel", Variant::makeFloat(0.0f)).asFloat());
        const float gravity = bag.get("CorporalGravity", Variant::makeFloat(-10.0f)).asFloat();
        m_body->setGravity(Vec3{0.0f, gravity, 0.0f});
        m_body->setCollisionCoeff(bag.get("CorporalCollision", Variant::makeFloat(0.0f)).asFloat());
    } else {
        CorporalPhysicsInfo& p = *m_physicsInfo;
        p.mass = bag.get("CorporalMass", Variant::makeFloat(0.0f)).asFloat();
        p.maxSpeed = bag.get("CorporalMaxSpeed", Variant::makeFloat(0.0f)).asFloat();
        p.maxAccel = bag.get("CorporalMaxAccel", Variant::makeFloat(0.0f)).asFloat();
        p.maxAngularSpeed = bag.get("CorporalMaxAngularSpeed", Variant::makeFloat(0.0f)).asFloat();
        p.maxAngularAccel = bag.get("CorporalMaxAngularAccel", Variant::makeFloat(0.0f)).asFloat();
        p.gravity = bag.get("CorporalGravity", Variant::makeFloat(-10.0f)).asFloat();
        p.collision = bag.get("CorporalCollision", Variant::makeFloat(0.0f)).asFloat();
    }

    m_destroyedTemplate = bag.get("CorporalDestroyed", Variant::makeUInt32(m_destroyedTemplate)).asUInt32();
    m_hitEffect = bag.get("HitEffect", Variant::makeUInt32(m_hitEffect)).asUInt32();
    m_destroyedEffect = bag.get("DestroyedEffect", Variant::makeUInt32(m_destroyedEffect)).asUInt32();
    m_modelSwapDelay = bag.get("ModelSwapDelay", Variant::makeFloat(m_modelSwapDelay)).asFloat();
    readFlag("ForcesCameraUp", cf::ForcesCameraUp, has(cf::ForcesCameraUp));
    readFlag("TransparentBlockingCamera", cf::TransparentBlockingCamera, has(cf::TransparentBlockingCamera));
    readFlag("MechStepDestroy", cf::MechCrush, has(cf::MechCrush));
    readFlag("TreeGroup", cf::TreeGroup, has(cf::TreeGroup));
    readBoolFlag("MechTopples", cf::MechTopples);
    readFlag("IsFlammable", cf::IsFlammable, has(cf::IsFlammable));
    readBoolFlag("IsCombustible", cf::IsCombustible);
    readBoolFlag("DontExecuteOrPoseExecute", cf::Removed);
    m_soundEvent = cString(bag.get("SoundEvent", Variant::makeString(m_soundEvent)));
    return MAEntity::loadProperties(bag);
}

// --- templates and validation ------------------------------------------------------------

// MA 0x000eab80 MACorporal::CopyFromTemplate
void MACorporal::copyFrom(const MoeEntity& srcEntity, bool keepIdentity) {
    // The original uses the source as an MACorporal unchecked. OpenMA: from
    // anything else (a stand-in for a class not ported yet) only MAEntity's
    // part is copied.
    if (!srcEntity.isKindOf(classId("MACorporal"))) {
        MAEntity::copyFrom(srcEntity, keepIdentity);
        return;
    }
    const auto& src = static_cast<const MACorporal&>(srcEntity);
    // The source's heading: its physics info's, else its body's, else 0
    // (MA 0x002e83ac).
    const auto srcHeading = [&]() -> float {
        if (src.m_physicsInfo)
            return src.m_physicsInfo->heading;
        if (src.m_body)
            return src.m_body->state().angles().x;
        return 0.0f;
    };
    if (!keepIdentity) {
        if (m_physicsInfo) {
            m_physicsInfo->position = src.position();
            m_physicsInfo->heading = srcHeading();
        } else {
            m_body->state().position = src.position();
            Vec3 a = m_body->state().angles();
            a.x = srcHeading();
            m_body->state().setAngles(a);
        }
        const std::uint32_t s = src.m_corporalFlags;
        m_corporalFlags = (m_corporalFlags & ~cf::LightsDisabled) | (s & cf::LightsDisabled);
        m_corporalFlags = (m_corporalFlags & ~cf::LightsOn) | (s & cf::LightsOn);
        if (engine::MoeEntityLibrary::editorMode())
            m_corporalFlags = (m_corporalFlags & ~cf::ForceLandHeight) | (s & cf::ForceLandHeight);
    }
    // Outside the editor, everything but an MAPerson copies the flag.
    if (!engine::MoeEntityLibrary::editorMode() && !isExactly(classId("MAPerson")))
        m_corporalFlags =
            (m_corporalFlags & ~cf::ForceLandHeight) | (src.m_corporalFlags & cf::ForceLandHeight);

    m_shadowType = src.m_shadowType;
    if (&src != this) {
        m_modelPath = src.m_modelPath;
        m_mtbPath = src.m_mtbPath;
        m_decalMaterial = src.m_decalMaterial;
    }
    const auto copyFlag = [&](std::uint32_t mask) {
        m_corporalFlags = (m_corporalFlags & ~mask) | (src.m_corporalFlags & mask);
    };
    copyFlag(cf::CastShadows);
    m_weaponLoadoutUid = src.m_weaponLoadoutUid;
    m_destroyedTemplate = src.m_destroyedTemplate;
    m_hitEffect = src.m_hitEffect;
    m_destroyedEffect = src.m_destroyedEffect;
    copyFlag(cf::ForcesCameraUp);
    copyFlag(cf::TransparentBlockingCamera);
    if (&src != this)
        m_soundEvent = src.m_soundEvent;
    m_modelSwapDelay = src.m_modelSwapDelay;
    copyFlag(cf::Flag4);
    copyFlag(cf::MechCrush);
    copyFlag(cf::MechTopples);
    copyFlag(cf::IsFlammable);
    copyFlag(cf::TreeGroup);
    copyFlag(cf::IsCombustible);
    copyFlag(cf::Removed);

    if (m_physicsInfo) {
        CorporalPhysicsInfo& p = *m_physicsInfo;
        if (src.m_physicsInfo) {
            const CorporalPhysicsInfo& s = *src.m_physicsInfo;
            p.mass = s.mass;
            p.maxSpeed = s.maxSpeed;
            p.maxAccel = s.maxAccel;
            p.maxAngularSpeed = s.maxAngularSpeed;
            p.maxAngularAccel = s.maxAngularAccel;
            p.gravity = s.gravity;
            p.collision = s.collision;
        } else {
            p.mass = src.m_body->mass();
            p.maxSpeed = src.m_body->maxSpeed();
            p.maxAccel = src.m_body->maxAccel();
            p.maxAngularSpeed = src.m_body->maxRotationSpeed();
            p.maxAngularAccel = src.m_body->maxRotationAccel();
            p.gravity = src.m_body->gravity().y;
            p.collision = src.m_body->collisionCoeff();
        }
    } else if (src.m_physicsInfo) {
        const CorporalPhysicsInfo& s = *src.m_physicsInfo;
        m_body->setMass(s.mass);
        m_body->setMaxSpeed(s.maxSpeed);
        m_body->setMaxAccel(s.maxAccel);
        m_body->setMaxRotationSpeed(s.maxAngularSpeed);
        m_body->setMaxRotationAccel(s.maxAngularAccel);
        m_body->setGravity(Vec3{0.0f, s.gravity, 0.0f});
        m_body->setCollisionCoeff(s.collision);
    } else {
        m_body->setMass(src.m_body->mass());
        m_body->setMaxSpeed(src.m_body->maxSpeed());
        m_body->setMaxAccel(src.m_body->maxAccel());
        m_body->setMaxRotationSpeed(src.m_body->maxRotationSpeed());
        m_body->setMaxRotationAccel(src.m_body->maxRotationAccel());
        m_body->setGravity(src.m_body->gravity());
        m_body->setCollisionCoeff(src.m_body->collisionCoeff());
    }
    MAEntity::copyFrom(srcEntity, keepIdentity);
}

// MA 0x000ea350 MACorporal::Validate
bool MACorporal::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error))
        return false;
    MoeEntity* p = parent();
    if (!p) {
        error = "MACorporal must have a parent";
        return false;
    }
    if (!p->isExactly(classId("MATerrain")) && !p->isExactly(classId("MAGroup")) &&
        !p->isExactly(classId("MAPlayer")) && !p->isExactly(classId("MASpawner")) &&
        !p->isExactly(classId("MABuilding"))) {
        error = "MACorporal parent must be MATerrain, MAGroup, MAPlayer, MASpawner, or MABuilding class";
        return false;
    }
    // The templates named must exist in the template library (when there is
    // one): FindByUID through the UID map.
    if (engine::MoeEntityLibrary* templates = m_library ? m_library->templateLibrary() : nullptr) {
        if (m_destroyedTemplate != 0 && !templates->findByUid(m_destroyedTemplate, true)) {
            error = std::format("MACorporal destroyed object template ({}) is missing",
                                static_cast<std::int32_t>(m_destroyedTemplate));
            return false;
        }
        if (m_destroyedEffect != 0 && !templates->findByUid(m_destroyedEffect, true)) {
            error = std::format("MACorporal destruction effect template ({}) is missing",
                                static_cast<std::int32_t>(m_destroyedEffect));
            return false;
        }
        if (m_hitEffect != 0 && !templates->findByUid(m_hitEffect, true)) {
            error = std::format("MACorporal hit effect template ({}) is missing",
                                static_cast<std::int32_t>(m_hitEffect));
            return false;
        }
    }
    if (!m_modelPath.empty() && !m_node) {
        if (!p->isExactly(classId("MASpawner"))) {
            error = "MACorporal object does not have a 3d object";
            return false;
        }
        if (!fileExists(m_modelPath)) {
            error = std::format("Spawner corporeal 3D Object file is not found '{}'", m_modelPath);
            return false;
        }
    }
    return true;
}

// MA 0x000e6750 MACorporal::IsValidParent (and its copy MA 0x00126cd0)
bool MACorporal::isValidParent(MoeEntity* p) {
    if (!p)
        return false;
    if (!p->isKindOf(classId("MATerrain")) && !p->isKindOf(classId("MAGroup")) &&
        !p->isKindOf(classId("MAPlayer")) && !p->isKindOf(classId("MASpawner")))
        return false;
    if (p->isKindOf(classId("MAPlayer"))) {
        for (MoeEntity* c = p->child(); c; c = c->sibling()) {
            if (c->isKindOf(classId("MACorporal")))
                return false;
        }
    }
    return true; // MA 0x00070d30, the "true" stub
}

// --- the physics body ----------------------------------------------------------------------

// MA 0x000e6350 MACorporal::CreatePhysicsBody: once, an MAPhysicsBody (from
// the "Moe\Physics" heap) owned by this corporal, given the physics info's
// values; the info is then freed.
void MACorporal::createPhysicsBody() {
    if (m_body)
        return;
    auto* body = new MAPhysicsBody(nullptr); // MA 0x001871a0 (0x2a4 bytes from "Moe\Physics")
    m_body = body;
    body->setOwner(this); // MA 0x001870d0
    const CorporalPhysicsInfo& p = *m_physicsInfo;
    m_body->state().position = p.position;
    m_body->setMass(p.mass);
    m_body->setMaxSpeed(p.maxSpeed);
    m_body->setMaxAccel(p.maxAccel);
    m_body->setMaxRotationSpeed(p.maxAngularSpeed);
    m_body->setMaxRotationAccel(p.maxAngularAccel);
    m_body->setGravity(Vec3{0.0f, p.gravity, 0.0f});
    m_body->setCollisionCoeff(p.collision);
    Vec3 a = m_body->state().angles();
    a.x = p.heading;
    m_body->state().setAngles(a);
    m_physicsInfo.reset();
}

// MA 0x000e76b0
void MACorporal::setPosition(const Vec3& p) {
    if (m_physicsInfo) {
        m_physicsInfo->position = p;
        return;
    }
    if (m_body)
        m_body->state().position = p;
}

// MA 0x000e7700 MACorporal::GetPosition
Vec3 MACorporal::position() const {
    if (m_physicsInfo)
        return m_physicsInfo->position;
    if (!m_body)
        return Vec3{};
    return m_body->state().position;
}

// MA 0x000e7760 MACorporal::GetHeading
X87 MACorporal::heading() const {
    if (m_physicsInfo)
        return m_physicsInfo->heading;
    if (!m_body)
        return 0.0;
    return m_body->state().angles().x;
}

// OpenMA: the body's position (+0x48) and angles (+0x74), or, without a
// body (not activated yet), the corporal's own position and
// heading with no pitch nor roll.
Vec3 MACorporal::bodyPosition() const {
    return m_body ? m_body->state().position : position();
}

Vec3 MACorporal::bodyAngles() const {
    return m_body ? m_body->state().angles() : Vec3{static_cast<float>(heading()), 0.0f, 0.0f};
}

// MA 0x000e7790
void MACorporal::setHeading(float h) {
    if (m_physicsInfo) {
        m_physicsInfo->heading = h;
        return;
    }
    if (m_body) {
        Vec3 a = m_body->state().angles();
        a.x = h;
        m_body->state().setAngles(a);
    }
}

// --- activation ------------------------------------------------------------------------------

// MA 0x000eeb20 MACorporal::Activate
bool MACorporal::activate() {
    if (!MAEntity::activate())
        return false;
    createPhysicsBody();
    if (m_weaponLoadoutUid != 0) {
        // The first MAWeaponLoadout of the tree (post-order), else the first
        // child that is one.
        m_weaponLoadout = m_library->findFirstOfClass(*this, classId("MAWeaponLoadout"));
        while (m_weaponLoadout && m_weaponLoadout->parent() != this) {
            m_weaponLoadout = findChildExactly(classId("MAWeaponLoadout"));
        }
    }
    MoeEntity* p = parent();
    if (p && p->isExactly(classId("MASpawner")))
        return true;
    if (p && p->isExactly(classId("MAPlayer"))) {
        m_unknown11c = 0;
        m_nation = static_cast<MAEntity*>(p)->nation();
    }
    if ((m_corporalFlags & cf::AlignToTerrain) && m_body) { // OpenMA: a body (after activation)
        m_body->setAxisLocked(1, true);                     // +0x26c
        m_body->setAxisLocked(2, true);                     // +0x26d
    }
    if (!loadModel())
        return false;
    if (m_node && !findTargetNode())
        return false;
    loadRoadNodes();
    return true;
}

// MA 0x000e9c20 MACorporal::Preload: the model's scene node and the .mtb
// cached (not for buildings and turrets), the templates of the destroyed
// object and the two effects made once and destroyed again so their
// resources are cached, the building fire's effect for a flammable one.
// Each failure is reported through the world and makes the answer false.
bool MACorporal::preActivate() {
    bool ok = true;
    if (!isExactly(classId("MABuilding")) && !isExactly(classId("MATurret")) && !m_modelPath.empty()) {
        if (!World::get().resourceCache()->preloadNodeByPath(m_modelPath)) {
            World::get().reportError(
                this, std::format("Precache error loading scene node  '{}'", m_modelPath).c_str());
            ok = false;
        } else {
            loadMtb(true, false);
        }
    }
    // MA 0x0006be30 MoeEntityLibrary::PreActivateTree over the spawned
    // template (OpenMA: E15's port drops its answer; the same walk is made
    // through traversePreOrder to keep it).
    const auto preActivateTree = [](MoeEntity& root) {
        return engine::traversePreOrder(root, [](MoeEntity& e) { return e.preActivate(); });
    };
    const auto precache = [&](std::uint32_t uid, std::uint32_t classIdWanted, bool kindOf, const char* what) {
        MoeEntity* e = World::get().spawnTemplate(m_library, uid, true, true, false);
        if (e && (kindOf ? e->isKindOf(classIdWanted) : e->isExactly(classIdWanted))) {
            ok = preActivateTree(*e) && ok;
            m_library->destroyEntityTree(*e);
            return;
        }
        World::get().reportError(this, std::format("Failed to create {} from template ID {} for precaching",
                                                   what, static_cast<std::int32_t>(uid))
                                           .c_str());
        ok = false;
    };
    if (m_destroyedTemplate != 0)
        precache(m_destroyedTemplate, classId("MACorporalDestroyed"), false, "destroyed object");
    if (m_corporalFlags & cf::IsFlammable) {
        if (!World::get().resourceCache()->preloadEffect(
                "\\SpecialEffects\\BD_BuildingFire_MD\\BD_BuildingFire_MD.cfx"))
            ok = false;
    }
    if (m_destroyedEffect != 0)
        precache(m_destroyedEffect, classId("MAEffect"), false, "destruction effect");
    if (m_hitEffect != 0)
        precache(m_hitEffect, classId("MAEffect"), true, "create hit effect");
    return MAEntity::preActivate() && ok; // MA 0x00011690 (true)
}

// MA 0x000e9b20 MACorporal::LoadMTB(cacheOnly, force): the .mtb read into the
// cache; unless cacheOnly, instantiated and attached (outside the editor, or
// when forced) when its root has children. Always answers true.
bool MACorporal::loadMtb(bool cacheOnly, bool force) {
    if (m_mtbPath.empty())
        return true;
    World::get().resourceCache()->loadMtb(m_mtbPath); // MA 0x000fd190
    if (cacheOnly)
        return true;
    MoeEntity* tree = World::get().resourceCache()->instantiateMtb(m_mtbPath, m_library); // MA 0x000fd290
    if (!tree || !tree->child())
        return true;
    if (!force && engine::MoeEntityLibrary::editorMode())
        return true;
    if (!World::attachModifierTree(this, tree, false)) // MA 0x000c7cb0
        World::get().reportError(
            this, std::format("Failed to init and attach mtb resource '{}'", m_mtbPath).c_str());
    return true;
}

// MA 0x000e8680 MACorporal::LoadModel
bool MACorporal::loadModel() {
    if (m_modelPath.empty())
        return true;
    engine::SceneMgr* sceneMgr = World::get().sceneMgr();
    m_node = World::get().resourceCache()->instantiateNode(m_modelPath); // MA 0x000fc7e0
    if (std::strstr(m_modelPath.c_str(), "bridge") || std::strstr(m_modelPath.c_str(), "Bridge"))
        m_isBridge = true;
    if (!m_node)
        return false;
    m_node->attachObserver(this);
    bool notMover = false;
    if (!engine::MoeEntityLibrary::editorMode()) {
        notMover = !isKindOf(classId("MAMover"));
        if (!m_visible)
            m_node->setVisible(false, 1);
        // MA 0x0006d830 MoeEntity::IsCollidable, called directly.
        m_node->setCollidable(MoeEntity::isCollidable(), 1);
    }
    // Bits 12 and 13: not a mover, or the complement.
    m_corporalFlags = (m_corporalFlags & ~(cf::StaticModel | cf::NotStaticModel)) |
                      (notMover ? cf::StaticModel : cf::NotStaticModel);
    if ((m_corporalFlags & cf::MechCrush) || (m_corporalFlags & cf::MechTopples))
        m_collisionType = 2;
    m_node->setPosition(position());
    const Vec3 a = bodyAngles();
    Transform rotation;
    rotation.setEuler(static_cast<float>(static_cast<X87>(a.x) * kDegToRad),
                      static_cast<float>(static_cast<X87>(a.y) * kDegToRad),
                      static_cast<float>(static_cast<X87>(a.z) * kDegToRad));
    m_node->setRotation(rotation);
    if (sceneMgr)
        sceneMgr->addToScene(m_node, notMover ? 1u : 0u, true); // the second argument is unused
    m_node->setOwner(static_cast<MoeEntity*>(this));
    applyShadowType();
    if (m_body) { // OpenMA: no body before activation
        m_body->setGravityDisabled((m_corporalFlags & cf::ForceLandHeight) == 0);
        m_body->setTerrainFollow((m_corporalFlags & cf::ForceLandHeight) != 0);
    }
    m_modelNode = m_node;
    if (m_modifierTree && engine::MoeEntitySubModifier::countRespond(*m_modifierTree, 1) != 0)
        m_corporalFlags |= cf::HasRespondStates;
    initLights();
    // The node's world box (an OBB: centre, axes, extents): its top above
    // the position, and half the larger horizontal extent (the z extent when
    // they are equal).
    const Obb box = m_node->computeWorldObb();
    m_modelTop = static_cast<float>((static_cast<X87>(box.extent.y) + box.center.y) - position().y);
    const float larger = box.extent.x > box.extent.z ? box.extent.x : box.extent.z;
    m_modelRadius = static_cast<float>(static_cast<X87>(larger) * 0.5f);
    return true;
}

// MA 0x000e5dc0: the shadow type's scene mode (MA 0x00103350: 0 -> 1, 1 ->
// 2, 2 -> 3, anything else 0); modes 2 and 3 cast shadows (flag 0x8000 and
// the node's), then the node's slot 27 takes the mode.
void MACorporal::applyShadowType() {
    if (!m_node)
        return;
    std::int32_t mode = 0;
    if (m_shadowType == 0)
        mode = 1;
    else if (m_shadowType == 1)
        mode = 2;
    else if (m_shadowType == 2)
        mode = 3;
    const bool casts = mode > 1 && mode < 4;
    m_corporalFlags = withFlag(m_corporalFlags, cf::CastShadows, casts);
    m_node->setCastShadow(casts);
    m_node->setShadowType(mode);
}

// MA 0x000ee980 MACorporal::LoadRoadNodes: whether the model has a .road
// file next to it (the same path with the extension replaced). Only the
// tools build (MA 0x005254b4, never set in retail) reads the roads, places
// them by the body's heading and position (MA 0x0011faa0, 0x0011d280).
bool MACorporal::loadRoadNodes() {
    m_hasRoads = false;
    if (!m_modelPath.empty()) {
        // _splitpath and _makepath: drive, directory and name kept.
        std::string road = m_modelPath;
        const std::size_t slash = road.find_last_of("\\/:");
        const std::size_t dot = road.find_last_of('.');
        if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
            road.resize(dot);
        road += ".road";
        if (fileExists(road)) {
            m_hasRoads = true;
            constexpr bool kToolsBuild = false; // MA 0x005254b4
            fmt::IniFile ini;
            if (kToolsBuild && loadIniFile(ini, road)) { // MA 0x001ff510
                m_roadNodes.clear();
                parseRoadNodes(ini, m_roadNodes, m_uid); // MA 0x0011faa0
                Transform rotation;
                rotation.setEuler(static_cast<float>(static_cast<X87>(bodyAngles().x) * kDegToRad), 0.0f,
                                  0.0f); // MA 0x001f56c0
                const Vec3 position = bodyPosition();
                for (RoadNode& node : m_roadNodes)
                    node.ray.transform(position, rotation); // MA 0x0011d280
            }
        }
    }
    return m_hasRoads;
}

// MA 0x000e5960 MACorporal::FindTargetNodeCallback: stops at the first
// MAModSubObjectState with flag 0x200000 (+0xe0).
bool MACorporal::findTargetNodeCallback(MoeEntity& e) {
    if (!e.isExactly(classId("MAModSubObjectState")) ||
        (pending::MAModSubObjectState_flags(&e) & 0x200000) == 0)
        return true;
    s_targetModifier = &e;
    return false;
}

// MA 0x000e6520 MACorporal::FindTargetNode: with a modifier tree, the node of
// the state modifier that marks the target (its slot 29).
bool MACorporal::findTargetNode() {
    if (!m_modifierTree)
        return true;
    s_targetModifier = nullptr;
    engine::traversePostOrder(*this, &MACorporal::findTargetNodeCallback);
    if (!s_targetModifier)
        return true;
    // Its slot 29 (MA 0x00122b30 MAModSubObject::GetNode). OpenMA: a stand-in
    // of a modifier class not ported yet has no node.
    m_targetNode = s_targetModifier->isKindOf(classId("MAModSubObject"))
                       ? static_cast<MAModSubObject*>(s_targetModifier)->node()
                       : nullptr;
    return m_targetNode != nullptr;
}

// --- visibility, lights, removal ---------------------------------------------------------

// MA 0x000e7680
void MACorporal::setVisible(bool visible) {
    m_visible = visible;
    if (!engine::MoeEntityLibrary::editorMode() && m_node)
        m_node->setVisible(visible, 1);
}

// MA 0x000e65e0: a building's "LIGHTS" node (slot 21 Find, exact, children
// mode 1), shown when the lights are on and not disabled.
void MACorporal::initLights() {
    if (!m_node) {
        m_lightsNode = nullptr;
        return;
    }
    if (isExactly(classId("MABuilding")))
        m_lightsNode = m_node->find("LIGHTS", engine::FindMode::Exact, 1);
    const bool on = (m_corporalFlags & cf::LightsOn) != 0;
    if (!m_lightsNode)
        return;
    m_lightsNode->setVisible((m_corporalFlags & cf::LightsDisabled) ? false : on, 1);
}

// MA 0x000e6300
void MACorporal::setLightsOn(bool on) {
    m_corporalFlags = withFlag(m_corporalFlags, cf::LightsOn, on);
    if (!m_lightsNode)
        return;
    m_lightsNode->setVisible((m_corporalFlags & cf::LightsDisabled) ? false : on, 1);
}

// MA 0x000e7de0
void MACorporal::setLightsDisabled(bool disabled) {
    m_corporalFlags = withFlag(m_corporalFlags, cf::LightsDisabled, disabled);
    const bool on = (m_corporalFlags & cf::LightsOn) != 0;
    if (!m_lightsNode)
        return;
    m_lightsNode->setVisible((m_corporalFlags & cf::LightsDisabled) ? false : on, 1);
}

// MA 0x000e5990: MoeEntity's (MA 0x00070d20, a no-op); the voice released;
// the node let go (detached as observer, its tree destroyed with flag
// 0x80000); the object at +0x184 deleted.
void MACorporal::onRemove() {
    MAEntity::onRemove();
    if (m_voice) {
        m_voice->release(0); // MA 0x00030340
        m_voice = nullptr;
    }
    if (m_node) {
        m_node->detachObserver(this);
        (void)World::get().sceneMgr();
        if (m_corporalFlags & cf::Flag80000)
            m_node->destroyTree();
        m_node = nullptr;
        m_modelNode = nullptr;
    }
    // The blob shadow's decal at +0x184 (stamped by unit G30's
    // BlobShadowHandler::handleShadow) is deleted (its slot 0) and cleared.
    // Its class is unit G09's; until G09 lands no decal is made
    // (DecalMgr::StampConforming is pending in G30), so there is none to
    // delete.
    m_shadowDecal = nullptr;
}

// MA 0x000e7e40: the scene node's observer.
bool MACorporal::notify(engine::Subject* /*subject*/, std::int32_t event) {
    if (event == static_cast<std::int32_t>(engine::SceneEvent::Destroyed)) {
        m_node = nullptr;
        m_modelNode = nullptr;
        setPendingDelete(true);
    }
    return true;
}

// MA 0x000e77c0
bool MACorporal::isOwned() const {
    if (m_spawnerUid != 0)
        return true;
    return m_parent && m_parent->isKindOf(classId("MAPlayer"));
}

// MA 0x000e78e0
void MACorporal::remove() {
    m_corporalFlags |= cf::Removed;
    if (m_parent && m_parent->isKindOf(classId("MAPlayer"))) {
        if (m_node)
            m_node->detach();
        m_corporalFlags &= ~cf::Flag80000000;
        return;
    }
    setPendingDelete(true);
}

// --- the disabled marker -------------------------------------------------------------------

// MA 0x000e6680: a four-sided cylinder (radius 0.5, height 40) and a box
// (10 wide), both of colour 0xfffe6be8, through the render helper (MA
// 0x00011900); both or neither.
bool MACorporal::buildDisabledMarker() {
    // 0xfffe6be8, handed over as its bytes in memory.
    constexpr engine::ColorBytes kColour = {0xe8, 0x6b, 0xfe, 0xff};
    engine::RenderHelper* helper = engine::RenderHelper::get();
    // MA 0x0004ae30 (a cylinder, without its end discs) and MA 0x0004abb0 (a
    // box) of the render helper. OpenMA: nothing without a helper.
    const bool cone =
        helper != nullptr && helper->buildColoredCylinderMesh(0.5f, 40.0f, 4, kColour, false, &s_markerCone);
    if (!cone)
        s_markerCone = nullptr;
    const bool sphere = helper != nullptr && helper->buildColoredBoxMesh(10.0f, kColour, &s_markerSphere);
    if (!sphere)
        s_markerSphere = nullptr;
    else if (cone)
        return true;
    if (s_markerCone) {
        s_markerCone->release(); // slot 29
        s_markerCone = nullptr;
    }
    if (s_markerSphere) {
        s_markerSphere->release(); // slot 29
        s_markerSphere = nullptr;
    }
    return false;
}

// MA 0x000e8920
void MACorporal::setExecuteEnabled(bool enabled) {
    m_flags = withFlag(m_flags, engine::moe_flag::ExecuteEnabled, enabled);
    if (enabled)
        return;
    if (!s_markerCone && !buildDisabledMarker())
        return;
    engine::SceneMgr* sceneMgr = World::get().sceneMgr();
    SceneNode* marker = nullptr;
    if (!sceneMgr || !sceneMgr->createObject3D(&marker, nullptr))
        marker = nullptr;
    s_markerCone->updateBounds(); // slot 15
    if (marker)                   // OpenMA: the original adds to a null node
        static_cast<engine::Object3D*>(marker)->addMesh(s_markerCone, true); // MA 0x00055450
    s_markerCone->release();                                                 // slot 29
    s_markerCone = nullptr;
    s_markerSphere->updateBounds(); // slot 15
    if (marker)
        static_cast<engine::Object3D*>(marker)->addMesh(s_markerSphere, true);
    s_markerSphere->release(); // slot 29
    s_markerSphere = nullptr;
    if (!marker)
        return; // OpenMA: the original goes on with a null node
    const Vec3 p = position();
    marker->setPosition(Vec3{p.x, static_cast<float>(static_cast<X87>(p.y) + 40.0f), p.z}); // MA 0x002fc344
    Transform rotation;
    rotation.setEuler(0.0f, std::bit_cast<float>(0x3fc90fdbu), 0.0f); // pi / 2
    marker->setRotation(rotation);
    marker->setScale(Vec3{1.0f, 1.0f, 1.0f});
    marker->setCastShadow(false);
    m_node = marker;
    sceneMgr->addToScene(marker, 1, true);
    marker->setVisible(true, 1);
    marker->setOwner(static_cast<MoeEntity*>(this));
    m_corporalFlags |= cf::DisabledMarker;
}

} // namespace ma::game
