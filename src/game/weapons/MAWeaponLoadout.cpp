#include "game/weapons/MAWeaponLoadout.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/weapons/G08Pending.h"
#include "game/weapons/MABarrel.h"
#include "game/world/GameClassIds.h"

namespace ma::game {

namespace pending = g08_pending;
using engine::MoeEntity;

namespace {

// 0x00384970
bool s_refreshAll = false;

// The mech's heat at 100 percent or more (FireClass, FireSalvo,
// IsOwnerOverheated; SetClassEffects tests it as "not below 100").
bool mechOverheated(const MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(class_ids::MAMech()) &&
           pending::MAMech_heatPercent(entity) > 99;
}

} // namespace

// MA 0x000c50b0, inlined in MA 0x000c61b0 MAWeaponLoadout::Create
MAWeaponLoadout::MAWeaponLoadout() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x000c61b0 MAWeaponLoadout::Create
std::unique_ptr<MoeEntity> MAWeaponLoadout::create() {
    return std::make_unique<MAWeaponLoadout>();
}

// MA 0x000c5100 (scalar deleting), MA 0x000c4fa0 (the destructor)
MAWeaponLoadout::~MAWeaponLoadout() = default;

// MA 0x000c6c00. The original asks MA 0x0006ddb0 (the class infos walked by
// name, without case) for "MAGroup"; IsKindOf by class id answers the same.
bool MAWeaponLoadout::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(class_ids::MAGroup());
}

// MA 0x000c4fc0
const char* MAWeaponLoadout::typeName() const {
    return "Weapon Loadout";
}

// MA 0x000c62a0
void MAWeaponLoadout::update(std::uint32_t dtMs) {
    if (!m_refreshed || s_refreshAll) {
        refreshGroups(); // MA 0x000c6000
        m_refreshed = true;
    }
    MAEntity::update(dtMs); // MA 0x00103310
}

// MA 0x000c4f90 MAWeaponLoadout::GetClassInfo
const moe::ClassInfo* MAWeaponLoadout::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWeaponLoadout");
    return info;
}

bool MAWeaponLoadout::refreshAll() {
    return s_refreshAll;
}

void MAWeaponLoadout::setRefreshAll(bool on) {
    s_refreshAll = on;
}

void MAWeaponLoadout::setLevel(std::int32_t fireClass, std::int32_t level) {
    if (fireClass >= 0 && fireClass < kClassCount)
        m_levels[static_cast<std::size_t>(fireClass)] = level;
}

std::int32_t MAWeaponLoadout::levelOf(std::int32_t fireClass) const {
    if (fireClass < 0 || fireClass >= kClassCount)
        return -1;
    return m_levels[static_cast<std::size_t>(fireClass)];
}

bool MAWeaponLoadout::matches(const MoeEntity* group, std::int32_t fireClass) const {
    return pending::MAWpnGrp_fireClass(group) == fireClass &&
           pending::MAWpnGrp_level(group) == levelOf(fireClass);
}

MABarrel* MAWeaponLoadout::firstBarrel(std::int32_t fireClass) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (matches(g, fireClass))
            return pending::MAWpnGrp_barrel(g); // MA 0x00113630
    }
    return nullptr;
}

// --- the groups --------------------------------------------------------------------------------

// MA 0x000c5120
std::int32_t MAWeaponLoadout::groupCount() const {
    std::int32_t n = 0;
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAWpnGrp()))
            ++n;
    }
    return n;
}

// MA 0x000c5150
bool MAWeaponLoadout::setCursor(MoeEntity* group) {
    m_cursor = group;
    if (group == nullptr)
        return false;
    return group->isKindOf(class_ids::MAWpnGrp());
}

// MA 0x000c6440. OpenMA: a cursor left without a weapon group to move to
// ends (the original loops for ever).
MoeEntity* MAWeaponLoadout::nextGroupCursor() {
    if (m_cursor == nullptr) {
        m_cursor = firstGroup();
    } else {
        const MoeEntity* start = m_cursor;
        do {
            m_cursor = m_cursor->sibling();
            if (m_cursor == nullptr)
                m_cursor = m_child;
            if (m_cursor == nullptr || m_cursor == start) {
                if (m_cursor != nullptr && !m_cursor->isKindOf(class_ids::MAWpnGrp()))
                    m_cursor = nullptr;
                break;
            }
        } while (!m_cursor->isKindOf(class_ids::MAWpnGrp()));
    }
    return m_cursor;
}

// MA 0x000c5180
MoeEntity* MAWeaponLoadout::findGroup(std::int32_t fireClass) const {
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAWpnGrp()) && matches(c, fireClass))
            return c;
    }
    return nullptr;
}

// MA 0x000c51d0
MoeEntity* MAWeaponLoadout::firstGroup() const {
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAWpnGrp()))
            return c;
    }
    return nullptr;
}

// MA 0x000c5200
MoeEntity* MAWeaponLoadout::nextGroup(MoeEntity* group) {
    for (MoeEntity* c = group->sibling(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAWpnGrp()))
            return c;
    }
    return nullptr;
}

// MA 0x000c5030
bool MAWeaponLoadout::isMaxLevel(std::int32_t fireClass) const {
    return levelOf(fireClass) == 2;
}

// MA 0x000c5050
std::int32_t MAWeaponLoadout::level(std::int32_t fireClass) const {
    return levelOf(fireClass);
}

// --- questions -------------------------------------------------------------------------------

// MA 0x000c5240
bool MAWeaponLoadout::targetsMultiple(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr && barrel->engagesMultipleTargets();
}

// MA 0x000c52e0
bool MAWeaponLoadout::isGroupSeeker(std::int32_t fireClass) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (matches(g, fireClass))
            return pending::MAWpnGrp_isSeeker(g);
    }
    return false;
}

// MA 0x000c5380
bool MAWeaponLoadout::isGroupMissileClass(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr && barrel->isMissileClass(); // MA 0x00109430
}

// MA 0x000c5420
bool MAWeaponLoadout::isGroupPPC(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr && barrel->barrelClassName() == 6;
}

// MA 0x000c54d0
float MAWeaponLoadout::groupTimeToLock(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr ? barrel->timeToLock() : 0.0f;
}

// MA 0x000c5570
float MAWeaponLoadout::groupLoseLockRate(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr ? barrel->loseLockRate() : 0.0f;
}

// MA 0x000c5610
std::uint32_t MAWeaponLoadout::groupFireRate(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr ? barrel->fireRate() : 0u;
}

// MA 0x000c56b0
X87 MAWeaponLoadout::groupRefireProgress(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr ? barrel->refireProgress() : 0.0; // MA 0x00109d40
}

// MA 0x000c5760
X87 MAWeaponLoadout::groupFuseProgress(std::int32_t fireClass) const {
    const MABarrel* barrel = firstBarrel(fireClass);
    return barrel != nullptr ? barrel->fuseProgress() : 0.0; // MA 0x00109270
}

// MA 0x000c5810
float MAWeaponLoadout::groupMaxRange(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const {
    float longest = 0.0f;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel == nullptr) // OpenMA: the original reads it unchecked
            continue;
        if (!ignoreAmmo && !barrel->hasAmmo(overheated)) // MA 0x00109e40
            continue;
        if (barrel->range() > longest)
            longest = barrel->range();
    }
    return longest;
}

// MA 0x000c58f0
std::int32_t MAWeaponLoadout::countActiveBarrels(std::int32_t fireClass, bool overheated,
                                                 bool ignoreAmmo) const {
    std::int32_t n = 0;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        if (!ignoreAmmo) {
            const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
            if (barrel == nullptr || !barrel->hasAmmo(overheated))
                continue;
        }
        ++n;
    }
    return n;
}

// MA 0x000c59a0
bool MAWeaponLoadout::isGroupDisabled(std::int32_t fireClass) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && !barrel->damaged())
            return false;
    }
    return true;
}

// MA 0x000c5a50
float MAWeaponLoadout::groupEngageArc(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && (ignoreAmmo || barrel->hasAmmo(overheated)))
            return barrel->engageArc();
    }
    return 0.0f;
}

// MA 0x000c5b10
float MAWeaponLoadout::groupEngageCylinder(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && (ignoreAmmo || barrel->hasAmmo(overheated)))
            return barrel->engageCylinder();
    }
    return 0.0f;
}

// MA 0x000c5c90 (the sum wraps in 32 bits)
std::int32_t MAWeaponLoadout::groupCurrentAmmo(std::int32_t fireClass) const {
    std::uint32_t sum = 0;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        if (const MABarrel* barrel = pending::MAWpnGrp_barrel(g))
            sum += static_cast<std::uint32_t>(barrel->curAmmo());
    }
    return static_cast<std::int32_t>(sum);
}

// MA 0x000c5d30
std::int32_t MAWeaponLoadout::groupMaxAmmo(std::int32_t fireClass) const {
    std::uint32_t sum = 0;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        if (const MABarrel* barrel = pending::MAWpnGrp_barrel(g))
            sum += static_cast<std::uint32_t>(barrel->maxAmmo());
    }
    return static_cast<std::int32_t>(sum);
}

// MA 0x000c5dd0
std::uint32_t MAWeaponLoadout::groupMaxCharge(std::int32_t fireClass) const {
    std::uint32_t highest = 0;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && highest < barrel->chargePercent())
            highest = barrel->chargePercent();
    }
    return highest;
}

// MA 0x000c5e80
float MAWeaponLoadout::groupMaxFuseTime(std::int32_t fireClass) const {
    float highest = 0.0f;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && highest < barrel->fuseTime())
            highest = barrel->fuseTime();
    }
    return highest;
}

// MA 0x000c62e0
bool MAWeaponLoadout::isGroupFull(std::int32_t fireClass) const {
    const std::int32_t maximum = groupMaxAmmo(fireClass); // MA 0x000c5d30
    if (maximum != 0 && groupCurrentAmmo(fireClass) != maximum)
        return false;
    return true;
}

// MA 0x000c6320: the classes in order, stopping at the first that is not.
bool MAWeaponLoadout::areAllGroupsFull() const {
    bool full = true;
    for (std::int32_t c = 0; c < kClassCount; ++c) {
        if (!full)
            return false;
        const std::int32_t maximum = groupMaxAmmo(c);
        full = full && (maximum == 0 || groupCurrentAmmo(c) == maximum);
    }
    return full;
}

// MA 0x000c5fd0
bool MAWeaponLoadout::isOwnerOverheated() const {
    return mechOverheated(m_parent);
}

// MA 0x000c64e0
std::uint32_t MAWeaponLoadout::triggerMode(const InputEvent& input, std::int32_t fireClass,
                                           bool forcePress) const {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        const MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && !barrel->damaged())
            return barrel->triggerMode(input, forcePress); // MA 0x00109450
    }
    return 1;
}

// --- changes ---------------------------------------------------------------------------------

// MA 0x000c5bd0
void MAWeaponLoadout::setGroupMaxAmmo(std::int32_t fireClass, std::int32_t maximum) {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel != nullptr && !barrel->damaged())
            barrel->setMaxAmmo(maximum < 1 ? 0 : maximum);
    }
}

// MA 0x000c6370: the ammunition becomes min(max(maximum, 0), maximum), that
// is the maximum.
void MAWeaponLoadout::refillGroup(std::int32_t fireClass) {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel == nullptr || barrel->damaged())
            continue;
        std::int32_t ammo = barrel->maxAmmo() < 1 ? 0 : barrel->maxAmmo();
        if (barrel->maxAmmo() <= ammo)
            ammo = barrel->maxAmmo();
        barrel->setCurAmmo(ammo);
    }
}

// MA 0x000c6790
void MAWeaponLoadout::emptyGroup(std::int32_t fireClass) {
    setGroupMaxAmmo(fireClass, 0); // MA 0x000c5bd0
    refillGroup(fireClass);        // MA 0x000c6370
}

// MA 0x000c67b0
void MAWeaponLoadout::upgradeGroup(std::int32_t fireClass) {
    if (fireClass < 0 || fireClass >= kClassCount) // OpenMA: the original indexes unchecked
        return;
    std::int32_t& lvl = m_levels[static_cast<std::size_t>(fireClass)];
    if (lvl >= 3)
        return;
    ++lvl;
    refillGroup(fireClass);
    if (countActiveBarrels(fireClass, false, false) == 0 && lvl > 0) {
        --lvl;
        refillGroup(fireClass);
    }
}

// MA 0x000c6b80
bool MAWeaponLoadout::downgradeSpentGroups() {
    bool any = false;
    for (std::int32_t c = 0; c < kClassCount; ++c) {
        std::int32_t& lvl = m_levels[static_cast<std::size_t>(c)];
        if (lvl == 0)
            continue;
        if (!(1.0 <= groupRefireProgress(c))) // MA 0x000c56b0
            continue;
        const bool spent =
            countActiveBarrels(c, false, false) == 0 || (groupMaxAmmo(c) != 0 && groupCurrentAmmo(c) == 0);
        if (!spent)
            continue;
        if (lvl > 0) {
            --lvl;
            refillGroup(c);
        }
        any = true;
    }
    return any;
}

// MA 0x000c5080
bool MAWeaponLoadout::removeChargeEffectsCB(MoeEntity& entity) {
    if (entity.isExactly(class_ids::MABarrel()))
        static_cast<MABarrel&>(entity).removeChargeEffects(); // MA 0x00109ea0
    return true;
}

// MA 0x000c5f40
void MAWeaponLoadout::releaseTriggers(bool clearTrigger) {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (MABarrel* barrel = pending::MAWpnGrp_barrel(g)) // OpenMA: the original reads it unchecked
            barrel->release(clearTrigger);                  // MA 0x0010a710
    }
    engine::traversePostOrder(*this, &removeChargeEffectsCB); // MA 0x0006d900
}

// MA 0x000c6000
void MAWeaponLoadout::refreshGroups() {
    std::array<std::array<bool, 3>, kClassCount> sounding{};
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        const std::int32_t c = pending::MAWpnGrp_fireClass(g);
        const std::int32_t l = pending::MAWpnGrp_level(g);
        if (c < 0 || c >= kClassCount || l < 0 || l >= 3)
            continue;
        MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        if (barrel == nullptr) // OpenMA: the original reads it unchecked
            continue;
        bool& seen = sounding[static_cast<std::size_t>(c)][static_cast<std::size_t>(l)];
        if (!seen && !barrel->damaged()) {
            barrel->setPlaysSound(true);
            barrel->setSoundVolume(countActiveBarrels(c, false, false)); // MA 0x001092b0
            seen = true;
        } else {
            barrel->setPlaysSound(false);
        }
    }
}

// MA 0x000c6110
void MAWeaponLoadout::updateDamagedBarrels() {
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        MABarrel* barrel = pending::MAWpnGrp_barrel(g);
        const bool hasNode = pending::MAWpnGrp_updateBarrelNode(g) != nullptr; // MA 0x00113770
        if (barrel == nullptr) // OpenMA: the original reads it unchecked
            continue;
        if (!hasNode) {
            barrel->setDamaged(true);
            barrel->setCurAmmo(0);
        } else {
            barrel->setDamaged(false);
        }
    }
    refreshGroups();
}

// --- firing ------------------------------------------------------------------------------------

// MA 0x000c65a0
bool MAWeaponLoadout::fireClass(const Vec3* aim, std::int32_t fireClass, std::uint32_t trigger,
                                MoeEntity* target, const Vec3* offset, float rateScale, bool locked) {
    const bool overheated = mechOverheated(m_parent);
    bool fired = false;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (matches(g, fireClass) && pending::MAWpnGrp_fire(g, aim, overheated, trigger, target, offset,
                                                            rateScale, locked)) // MA 0x00113790
            fired = true;
    }
    return fired;
}

// MA 0x000c66a0
bool MAWeaponLoadout::setClassEffects(std::int32_t fireClass, std::uint32_t trigger, bool pressed,
                                      float rateScale) {
    const bool overheated = !pressed && mechOverheated(m_parent);
    bool fired = false;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (matches(g, fireClass) &&
            pending::MAWpnGrp_fireEffectOnly(g, overheated, trigger, rateScale)) // MA 0x00113810
            fired = true;
    }
    return fired;
}

// MA 0x000c5060
bool MAWeaponLoadout::fireGroupEffect(MoeEntity* group, bool overheated, std::uint32_t trigger,
                                      float rateScale) {
    return pending::MAWpnGrp_fireEffectOnly(group, overheated, trigger, rateScale);
}

// MA 0x000c6810
bool MAWeaponLoadout::fireSalvo(TargetList* targets, std::int32_t fireClass, std::uint32_t trigger,
                                float rateScale, bool storeAim) {
    // OpenMA: no list counts as an empty one (the original reads it unchecked).
    const std::int32_t count = targets != nullptr ? pending::TargetList_currentCount(targets) : 0;
    if (count == 0)
        return setClassEffects(fireClass, trigger, !(rateScale == 0.0f), 1.0f);
    bool fired = false;
    const bool overheated = m_parent != nullptr && m_parent->isKindOf(class_ids::MAMech()) &&
                            pending::MAMech_heatPercent(m_parent) >= 100;
    MoeEntity* shooter =
        m_parent != nullptr && m_parent->isKindOf(class_ids::MACorporal()) ? m_parent : nullptr;
    // Each record takes `perTarget` barrels (0 when there are more records
    // than barrels: then every barrel takes the next record).
    const std::int32_t perTarget = countActiveBarrels(fireClass, overheated, false) / count;
    std::int32_t taken = perTarget;
    std::int32_t index = 0;
    pending::TargetRecord record;
    pending::TargetRecord* stored = nullptr;
    MoeEntity* target = nullptr;
    for (MoeEntity* g = firstGroup(); g != nullptr; g = nextGroup(g)) {
        if (!matches(g, fireClass))
            continue;
        if (taken >= perTarget) {
            pending::TargetList_getCurrent(targets, index, record);     // MA 0x00115f90
            stored = pending::TargetList_getCurrentPtr(targets, index); // MA 0x00115ff0
            taken = 0;
            const std::int32_t next = index + 1;
            const std::int32_t last = count - 1;
            index = (next < last ? next : last) < 0 ? 0 : (next < last ? next : last);
            target = m_library != nullptr ? m_library->findByUid(record.uid, true) : nullptr;
            if (target != nullptr && !target->isKindOf(class_ids::MACorporal()))
                target = nullptr;
        }
        ++taken;
        Vec3 aimOffset;
        if (engine::SceneNode* node = pending::MAWpnGrp_updateBarrelNode(g)) { // MA 0x00113770
            const Vec3 from = node->worldPosition();
            if (target != nullptr)
                aimOffset = pending::MAWpnGrp_aimAtEntity(shooter, from, target, g, 1.0f,
                                                          record.locked); // MA 0x00114c40
            else
                aimOffset = pending::MAWpnGrp_aimAtPoint(shooter, from, record.point, g, 1.0f,
                                                         record.locked); // MA 0x00114f90
        }
        if (storeAim) {
            if (stored != nullptr)
                stored->aimOffset = aimOffset;
        } else {
            aimOffset = record.aimOffset;
        }
        if (pending::MAWpnGrp_fire(g, &record.point, overheated, trigger, target, &aimOffset, rateScale,
                                   record.locked)) // MA 0x00113790
            fired = true;
    }
    return fired;
}

MAWeaponLoadout* asWeaponLoadout(MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(class_ids::MAWeaponLoadout())
               ? static_cast<MAWeaponLoadout*>(entity)
               : nullptr;
}

} // namespace ma::game
