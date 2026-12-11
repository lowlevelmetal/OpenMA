#include "game/structures/MASpawner.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAWaypointGroup.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mission/MAObjectiveType.h"
#include "game/mission/MissionState.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/subobj/MAModSubObjectSpawn.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;
namespace {

constexpr float kRadiansToDegrees = 57.295776f;          // 0x2f6cc0
constexpr float kReleasedSpeedCap = 1000.0f;             // 0x447a0000 (UpdateDoors)
constexpr std::uint32_t kDefaultMaxSpawners = 10;        // Activate, without either limit
constexpr std::uint32_t kSpawnedCorporalFlags = 0x40100; // PlaceSpawnedUnit
constexpr std::int32_t kMaxObjectives = 10;

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x364610
}

// MA 0x00118d60 (unnamed; OpenMA: MACorporal::SetGameCritical): bit 8 of
// the corporal's flags (+0x9c, CorporalGameCritical) set to `on`.
void setGameCritical(MACorporal& corporal, bool on) {
    std::uint32_t flags = corporal.corporalFlags();
    flags ^= ((static_cast<std::uint32_t>(on) << 8) ^ flags) & corporal_flag::GameCritical;
    corporal.setCorporalFlags(flags);
}

// MA 0x00118d80 (unnamed; OpenMA: MAMover::SetOverrideEnable): bit 1 of the
// mover's flags (+0x188, OverrideEnable) set to `on`.
void setOverrideEnable(MAMover& mover, bool on) {
    std::uint32_t flags = mover.moverFlags();
    flags ^= ((static_cast<std::uint32_t>(on) << 1) ^ flags) & mover_flag::OverrideEnable;
    mover.setMoverFlags(flags);
}

engine::MoePhysicsBody* bodyOf(MoeEntity* entity) {
    MACorporal* corporal = asCorporal(entity);
    return corporal != nullptr ? corporal->physicsBody() : nullptr; // MA 0x000e5e30
}

// The clone of `src` attached as `parent`'s last child and activated
// (pre-order, MoeEntityLibrary::ActivateEntityCB), as MASpawner::Update does
// for the AI group, the powerup drops and the objective tags.
MoeEntity* cloneOnto(MoeEntityLibrary& library, const MoeEntity& src, MoeEntity* parent) {
    MoeEntity* clone = library.cloneTree(src); // MA 0x0006cd10
    if (clone == nullptr)
        return nullptr;
    clone->attachTo(parent, true);                                         // MA 0x00070bc0
    engine::traversePreOrder(*clone, &MoeEntityLibrary::activateEntityCB); // MA 0x0006d920
    return clone;
}

} // namespace

// MA 0x00119610 MASpawner::MASpawner
MASpawner::MASpawner() {
    m_updateChildren = false;
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001197b0 MASpawner::Create
std::unique_ptr<MoeEntity> MASpawner::create() {
    return std::make_unique<MASpawner>();
}

// MA 0x00119860 MASpawner::ScalarDeletingDtor, MA 0x001196e0 (the destructor)
MASpawner::~MASpawner() = default;

// MA 0x00118db0 MASpawner::IsValidParent, MA 0x00118dc0 (its tail)
bool MASpawner::isValidParent(MoeEntity* parent) {
    if (parent == nullptr || !parent->isKindOf(classId("MACorporal"))) // 0x387df4
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x00118f20
const char* MASpawner::typeName() const {
    return "Spawner";
}

// MA 0x00119fc0 MASpawner::Update
void MASpawner::update(std::uint32_t dtMs) {
    MAEntity::update(dtMs); // MA 0x00103310
    if (!m_enabled)
        return;
    updateDoors();
    if (m_doorsBusy)
        return;
    if (m_maxSpawners != 0 && m_spawnedCount >= m_maxSpawners)
        return;
    if (m_maxActiveSpawners != 0 && m_activeCount >= m_maxActiveSpawners)
        return;
    const double now = gameTime();
    if (!(now > static_cast<double>(m_nextSpawnTime)))
        return;
    if (m_library == nullptr) // OpenMA: the original calls the library unchecked
        return;
    if (m_lastSpawnedUid != 0) {
        // The last unit still passes through the parent (flag 0x20000).
        const MACorporal* last = asCorporal(m_library->findByUid(m_lastSpawnedUid, true));
        if (last != nullptr && (last->corporalFlags() & corporal_flag::IgnoreCollision) != 0)
            return;
    }
    m_nextSpawnTime = static_cast<float>(now + static_cast<X87>(m_spawnRate));
    ++m_spawnedCount;
    ++m_activeCount;
    if (m_unitCursor >= m_units.size())
        return;
    const std::uint32_t unitUid = m_units[m_unitCursor];
    if (++m_unitCursor == m_units.size())
        m_unitCursor = 0;

    MoeEntity* parent = m_parent;
    if (parent == nullptr || !parent->isKindOf(classId("MACorporal")))
        return;
    MoeEntity* unit = m_library->findByUid(unitUid, true);
    if (unit == nullptr || !unit->isKindOf(classId("MACorporal")))
        return;
    MoeEntity* spawned =
        World::get().spawnTemplate(m_library, unit->templateId(), true, true, false); // MA 0x000cb450
    if (spawned == nullptr)
        return;
    if (spawned->isExactly(classId("MAMech")))                                            // 0x387e8c
        static_cast<MAMech&>(*spawned).setSkin(static_cast<const MAMech&>(*unit).skin()); // MA 0x000140b0
    engine::traversePreOrder(*spawned, &MoeEntityLibrary::activateEntityCB);

    // The unit's sets (exactly MoeEntitySet) list the new one too.
    const std::vector<std::uint32_t> sets = unit->setMemberships(); // a copy (MA 0x000137b0)
    for (const std::uint32_t setUid : sets) {
        MoeEntity* set = m_library->findByUid(setUid, true);
        if (set != nullptr && set->isExactly(classId("MoeEntitySet")))          // 0x368788
            spawned->addSetMembership(static_cast<engine::MoeEntitySet*>(set)); // MA 0x0006e090
    }
    MAEntity* spawnedEntity = asMAEntity(spawned);
    if (spawnedEntity != nullptr)
        spawnedEntity->setNation(static_cast<MAEntity*>(unit)->nation()); // +0x90

    if (const MoeEntity* group = unit->findChildOfClass(classId("MAAIGroup"))) // 0x388d88
        cloneOnto(*m_library, *group, spawned);
    if (const MoeEntity* waypoints = unit->findChildOfClass(classId("MAWaypointGroup"))) { // 0x389224
        if (MoeEntity* clone = m_library->cloneTree(*waypoints)) {
            (void)static_cast<MAWaypointGroup&>(*clone).startRoute(); // MA 0x00177200
            clone->attachTo(spawned, true);
        }
    }
    for (MoeEntity* c = unit->child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(classId("MAPowerupDrop"))) // 0x389430
            cloneOnto(*m_library, *c, spawned);
    }
    for (MoeEntity* c = unit->child(); c != nullptr; c = c->sibling()) {
        if (!c->isKindOf(classId("MAObjectiveType"))) // 0x389230
            continue;
        MoeEntity* clone = m_library->cloneTree(*c);
        if (clone == nullptr)
            continue;
        if (clone->isKindOf(classId("MAObjectiveType"))) {
            const std::int32_t number = static_cast<MAObjectiveType*>(clone)->objectiveNumber(); // +0x98
            if (number > -1 && number < kMaxObjectives)
                MissionState::get().objective(number).objects.push_back(
                    spawned->uid()); // 0x3886ec + n * 0x68
        }
        clone->attachTo(spawned, true);
        engine::traversePreOrder(*clone, &MoeEntityLibrary::activateEntityCB);
    }

    // Under the terrain, else under the parent's parent (or the parent).
    MoeEntity* root = m_library->root(); // MA 0x00071640
    MoeEntity* terrain = root != nullptr ? root->findChildOfClass(classId("MATerrain")) : nullptr; // 0x387d30
    if (terrain != nullptr)
        spawned->attachTo(terrain, false);
    else
        spawned->attachTo(parent->parent() != nullptr ? parent->parent() : parent, false);
    placeSpawnedUnit(parent, spawned);

    MACorporal* corporal = asCorporal(spawned);
    if (corporal != nullptr) {
        corporal->setSpawnerUid(m_uid); // +0x148
        setGameCritical(*corporal, m_isGameCritical);
    }
    if (unit->isKindOf(classId("MAMover"))) { // 0x388b2c
        const std::uint32_t unitFlags = static_cast<MAMover*>(unit)->moverFlags();
        if (MAMover* mover = asMover(spawned)) {
            setOverrideEnable(*mover, ((unitFlags >> 1) & 1) != 0);
            mover->setMoverFlags((mover->moverFlags() & ~mover_flag::AiEnabled) |
                                 (unitFlags & mover_flag::AiEnabled));
            if (MAAIBrain* brain = mover->brain())                         // slot 42
                brain->m_awake = (unitFlags & mover_flag::AiEnabled) != 0; // +0x84
        }
    }
    m_lastSpawnedUid = spawned->uid();
    if (m_isAnimated)
        openDoors(parent, spawned);
}

// MA 0x001198e0 (named maybe_MASpawner::Activate)
bool MASpawner::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(classId("MACorporal")))
            m_units.push_back(c->uid());
    }
    m_unitCursor = 0;
    MoeEntity* parent = m_parent;
    if (parent != nullptr && parent->isKindOf(classId("MACorporal"))) {
        if (MoeEntity* tree = static_cast<MACorporal*>(parent)->modifierTree()) { // +0xc0
            engine::traversePostOrder(*tree, [this](MoeEntity& e) {
                return collectSpawnPointsCallback(e, *this); // MA 0x0006d900
            });
        }
        m_spawnPointCursor = 0;
    }
    m_nextSpawnTime = m_spawnDelay; // the delay itself, not a time
    if (m_triggerEnableId != 0 && m_library != nullptr) {
        MoeEntity* trigger = m_library->findByUid(m_triggerEnableId, true);
        if (trigger != nullptr && trigger->isKindOf(classId("MATrigger"))) { // 0x38920c
            static_cast<MATrigger*>(trigger)->addTarget(*this);              // MA 0x00175f90
            m_enabled = false;
        }
    }
    if (m_maxSpawners == 0 && m_maxActiveSpawners == 0)
        m_maxSpawners = kDefaultMaxSpawners;
    return true;
}

// MA 0x0011a440 (named maybe_MASpawner::OnRemove; the PreActivate slot)
bool MASpawner::preActivate() {
    World& world = World::get(); // MA 0x000cb000
    if (m_library == nullptr)
        return true;
    for (MoeEntity* unit = child(); unit != nullptr; unit = unit->sibling()) {
        MoeEntity* spawned = world.spawnTemplate(m_library, unit->templateId(), true, true, false);
        if (spawned != nullptr) {
            if (spawned->isExactly(classId("MAMech"))) // the skin assigned inline (+0x9ac)
                static_cast<MAMech&>(*spawned).setSkin(static_cast<const MAMech&>(*unit).skin());
            m_library->preActivateTree(*spawned);   // MA 0x0006be30
            m_library->destroyEntityTree(*spawned); // MA 0x0006c840
        }
        if (const MoeEntity* group = unit->findChildOfClass(classId("MAAIGroup"))) {
            if (MoeEntity* clone = m_library->cloneTree(*group))
                m_library->destroyEntityTree(*clone);
        }
        if (const MoeEntity* waypoints = unit->findChildOfClass(classId("MAWaypointGroup"))) {
            if (MoeEntity* clone = m_library->cloneTree(*waypoints))
                m_library->destroyEntityTree(*clone);
        }
        for (MoeEntity* c = unit->child(); c != nullptr; c = c->sibling()) {
            if (!c->isKindOf(classId("MAPowerupDrop")))
                continue;
            if (MoeEntity* clone = m_library->cloneTree(*c))
                m_library->destroyEntityTree(*clone);
        }
    }
    return true;
}

// MA 0x00118f30 MASpawner::CopyFrom
void MASpawner::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MASpawner"))) {
        const auto& other = static_cast<const MASpawner&>(src);
        m_maxSpawners = other.m_maxSpawners;
        m_spawnRate = other.m_spawnRate;
        m_spawnDelay = other.m_spawnDelay;
        m_heading = other.m_heading;
        m_isAnimated = other.m_isAnimated;
        m_animTime = other.m_animTime;
        m_triggerEnableId = other.m_triggerEnableId;
        m_maxActiveSpawners = other.m_maxActiveSpawners;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00118da0 MASpawner::GetClassInfo
const moe::ClassInfo* MASpawner::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASpawner");
    return info;
}

// MA 0x001195a0 (unnamed; OpenMA: MASpawner::OnMessage)
void MASpawner::handleMessage(engine::MoeMsg& msg) {
    MoeEntity::handleMessage(msg); // MA 0x00127bf0, a thunk to MoeEntity's (MA 0x0006d990)
    const std::int32_t type = msg.type();
    if (type == 0x66) {
        if (m_maxActiveSpawners != 0 && m_maxActiveSpawners <= m_activeCount)
            m_nextSpawnTime = static_cast<float>(gameTime() + static_cast<X87>(m_spawnRate));
        --m_activeCount;
    } else if (type == 0x6a && !m_enabled) {
        m_enabled = true;
        m_nextSpawnTime = static_cast<float>(gameTime() + static_cast<X87>(m_spawnDelay));
    }
}

// MA 0x00119a10 MASpawner::SaveProperties
bool MASpawner::saveProperties(moe::PropertyBag& bag) {
    bag.set("MaxSpawners", Variant::makeUInt32(m_maxSpawners));
    bag.set("SpawnRate", Variant::makeFloat(m_spawnRate));
    bag.set("SpawnDelay", Variant::makeFloat(m_spawnDelay));
    bag.set("Heading", Variant::makeFloat(m_heading));
    bag.set("IsAnimated", Variant::makeInt32(m_isAnimated ? 1 : 0));
    bag.set("IsGameCritical", Variant::makeInt32(m_isGameCritical ? 1 : 0));
    bag.set("AnimTime", Variant::makeFloat(m_animTime));
    bag.set("TriggerEnableID", Variant::makeUInt32(m_triggerEnableId));
    bag.set("MaxActiveSpawners", Variant::makeUInt32(m_maxActiveSpawners));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x0011a580 MASpawner::LoadProperties
bool MASpawner::loadProperties(const moe::PropertyBag& bag) {
    m_maxSpawners = bag.get("MaxSpawners", Variant::makeUInt32(m_maxSpawners)).asUInt32();
    m_spawnRate = bag.get("SpawnRate", Variant::makeFloat(m_spawnRate)).asFloat();
    m_spawnDelay = bag.get("SpawnDelay", Variant::makeFloat(m_spawnDelay)).asFloat();
    m_heading = bag.get("Heading", Variant::makeFloat(m_heading)).asFloat();
    m_isAnimated = bag.get("IsAnimated", Variant::makeInt32(0)).asInt32() != 0;
    m_isGameCritical = bag.get("IsGameCritical", Variant::makeInt32(0)).asInt32() != 0;
    m_animTime = bag.get("AnimTime", Variant::makeFloat(m_animTime)).asFloat();
    m_triggerEnableId = bag.get("TriggerEnableID", Variant::makeUInt32(m_triggerEnableId)).asUInt32();
    m_maxActiveSpawners = bag.get("MaxActiveSpawners", Variant::makeUInt32(m_maxActiveSpawners)).asUInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00119280 MASpawner::SetEnabled
void MASpawner::setEnabled(bool enabled) {
    if (!enabled) {
        m_enabled = false;
    } else if (!m_enabled) {
        m_enabled = true;
        m_nextSpawnTime = static_cast<float>(gameTime() + static_cast<X87>(m_spawnDelay));
    }
}

// MA 0x001192c0 MASpawner::PlaceSpawnedUnit
void MASpawner::placeSpawnedUnit(MoeEntity* parent, MoeEntity* unit) {
    MACorporal* corporal = asCorporal(unit);
    engine::MoePhysicsBody* body = bodyOf(unit);
    if (corporal == nullptr || body == nullptr) // OpenMA: the original reads them unchecked
        return;
    bool atSpawnPoint = false;
    if (m_spawnPointCursor < m_spawnPoints.size()) {
        const std::uint32_t pointUid = m_spawnPoints[m_spawnPointCursor];
        if (++m_spawnPointCursor == m_spawnPoints.size())
            m_spawnPointCursor = 0;
        MoeEntity* point = m_library != nullptr ? m_library->findByUid(pointUid, true) : nullptr;
        // OpenMA: an entity that is not a spawn point counts as one without a
        // node (the original reads its +0xb4 through a null pointer).
        if (point != nullptr && !point->isKindOf(classId("MAModSubObjectSpawn"))) // 0x388f78
            point = nullptr;
        engine::SceneNode* node = point != nullptr
                                      ? static_cast<engine::MoeEntitySubModifier*>(point)->boundNode()
                                      : nullptr; // +0xb4
        if (node != nullptr) {
            const Vec3 position = node->worldPosition(); // MA 0x0004c900
            Transform world = node->worldTransform();    // MA 0x0004c220
            float yaw = 0.0f;
            float pitch = 0.0f;
            float roll = 0.0f;
            world.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
            body->state().position = position;   // +0x48
            const float pointHeading =
                static_cast<const MAModSubObjectSpawn&>(*point).subObjHeading(); // +0xe0
            body->state().heading =
                static_cast<float>(static_cast<X87>(yaw) * kRadiansToDegrees + pointHeading);
            atSpawnPoint = true;
        }
    }
    if (!atSpawnPoint) {
        const engine::MoePhysicsBody* parentBody = bodyOf(parent);
        if (parentBody != nullptr) {
            body->state().position = parentBody->state().position;
            body->state().heading =
                static_cast<float>(static_cast<X87>(parentBody->state().heading) + m_heading); // +0x74
        }
    }
    if (parent != nullptr)
        corporal->ignoreCollisionsWith(*parent); // MA 0x000e7c90
    corporal->setCorporalFlags(corporal->corporalFlags() | kSpawnedCorporalFlags);
    corporal->syncModelToBody(0); // slot 21
}

// MA 0x00119420 MASpawner::OpenDoors
void MASpawner::openDoors(MoeEntity* parent, MoeEntity* unit) {
    m_doorState = 1;
    m_doorCount = engine::MoeEntitySubModifier::countRespond(*parent, 1); // MA 0x00214510
    m_doorUid = parent->uid();
    if (m_doorCount == 0)
        return;
    m_doorsBusy = true;
    engine::MoeEntitySubModifier::activateRespondTree(*parent, m_doorState); // MA 0x00214540
    if (engine::MoePhysicsBody* body = bodyOf(unit))
        body->setSpeedCap(0.0f); // MA 0x00216f30
}

// MA 0x00119480 MASpawner::UpdateDoors
void MASpawner::updateDoors() {
    if (!m_doorsBusy || m_library == nullptr)
        return;
    MoeEntity* door = m_library->findByUid(m_doorUid, true);
    if (door == nullptr)
        return;
    if (m_doorState == 1) {
        if (engine::MoeEntitySubModifier::countRespondDone(*door, 1) != m_doorCount) // MA 0x00214560
            return;
        m_doorState = 0;
        m_doorCloseTime = static_cast<float>(gameTime() + static_cast<X87>(m_animTime));
        if (MoeEntity* last = m_library->findByUid(m_lastSpawnedUid, true)) {
            if (engine::MoePhysicsBody* body = bodyOf(last))
                body->setSpeedCap(kReleasedSpeedCap);
        }
    } else if (m_doorState == 0) {
        if (!(gameTime() > static_cast<double>(m_doorCloseTime)))
            return;
        m_doorState = 2;
        m_doorCount = engine::MoeEntitySubModifier::countRespond(*door, 2);
        engine::MoeEntitySubModifier::activateRespondTree(*door, m_doorState);
    } else if (m_doorState == 2) {
        if (engine::MoeEntitySubModifier::countRespondDone(*door, 2) != m_doorCount)
            return;
        m_doorState = 0;
        m_doorsBusy = false;
        m_nextSpawnTime = static_cast<float>(gameTime() + static_cast<X87>(m_spawnRate));
    }
}

// MA 0x00119880 MASpawner::CollectSpawnPointsCallback
bool MASpawner::collectSpawnPointsCallback(MoeEntity& entity, MASpawner& spawner) {
    if (entity.isKindOf(classId("MAModSubObjectSpawn")))
        spawner.m_spawnPoints.push_back(entity.uid());
    return true;
}

} // namespace ma::game
