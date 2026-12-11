#include "game/pickups/MAPowerUp.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/scene/SceneNode.h"
#include "game/audio/ChatterBox.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <cstdio>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

namespace {

// MACorporal flag the power-up clears that has no name yet.
constexpr std::uint32_t kCorporalFlag4000 = 0x4000;
// The mech's armour locations, and the two legs whose repair clears the
// destroyed-leg bytes.
constexpr std::int32_t kLocations = 6;
constexpr std::int32_t kLeftLeg = 2;
constexpr std::int32_t kRightLeg = 3;
// MADifficulty's row of the armour power-ups (2.0, 1.0, 0.75, 0.5), at the
// profile's difficulty (4).
constexpr int kArmorScaleRow = 4;
constexpr int kCurrentDifficulty = 4;
// The defense type a cloaking power-up gives a mover (the cloak).
constexpr std::int32_t kCloakDefenseType = defense_type::NullSignature;

// A string key as the loaders assign it: AsString's characters up to the
// first NUL (assign(first, first + strlen)).
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

std::string weaponClassKey(int i) {
    char key[68];
    std::snprintf(key, sizeof key, "PowerupWeaponFireClass%d", i); // sprintf in the original
    return key;
}

} // namespace

// MA 0x000cfa50 MAPowerUp::MAPowerUp
MAPowerUp::MAPowerUp() {
    m_flags |= engine::moe_flag::Group;
    MoeEntity::setCollidable(true); // MA 0x0006d820, not the slot
    if (m_node)
        m_node->setCollidable(true, 1); // MA 0x0004c1c0
    m_corporalFlags &= ~cf::CastShadows;
    if (m_node)
        m_node->setCastShadow(false); // MA 0x0004c390
    m_corporalFlags &= ~kCorporalFlag4000;
}

// MA 0x000cfcf0 (scalar deleting), MA 0x000cfb90
MAPowerUp::~MAPowerUp() = default;

// MA 0x000cfc40 MAPowerUp::Create
std::unique_ptr<MoeEntity> MAPowerUp::create() {
    return std::make_unique<MAPowerUp>();
}

// MA 0x000cede0
const char* MAPowerUp::typeName() const {
    return "Powerup Crate";
}

// MA 0x000cec50 MAPowerUp::GetClassInfo
const moe::ClassInfo* MAPowerUp::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPowerUp");
    return info;
}

// The static tables ----------------------------------------------------------------------------

std::vector<engine::mgTexture*>& MAPowerUp::hudIcons() {
    static std::vector<engine::mgTexture*> icons; // 0x00387c40
    return icons;
}

std::deque<std::uint32_t>& MAPowerUp::active() {
    static std::deque<std::uint32_t> uids; // 0x00387c4c
    return uids;
}

// MA 0x002352c0 StaticInit_Object_387c40
void MAPowerUp::constructHudIcons() {
    hudIcons().clear();
}

// MA 0x002352e0 StaticInit_Object_387c4c, with MA 0x000cfc10 (the deque's
// constructor; its map allocation MA 0x000cf670 and 0x000cf5b0 and the
// unwind funclet MA 0x000cf752 are STLport's, replaced by std::deque).
void MAPowerUp::constructActive() {
    active().clear();
}

// MA 0x000cf000: the bounds are a signed index below the table's size.
engine::mgTexture* MAPowerUp::hudIconTexture(std::int32_t index) {
    std::vector<engine::mgTexture*>& icons = hudIcons();
    if (index < 0 || static_cast<std::size_t>(index) >= icons.size())
        return nullptr;
    engine::mgTexture* texture = icons[static_cast<std::size_t>(index)];
    if (texture)
        texture->addRef(); // slot 9 (+0x24)
    return texture;
}

// MA 0x000cf630. The original's loop never advances its iterator: with any
// texture in the table it releases the first and then spins for ever (its
// App::Shutdown never runs in retail). OpenMA: every texture is released.
void MAPowerUp::releaseHudIcons() {
    std::vector<engine::mgTexture*>& icons = hudIcons();
    for (engine::mgTexture*& texture : icons) {
        if (texture) {
            texture->release(); // slot 10 (+0x28)
            texture = nullptr;
        }
    }
    icons.clear();
}

// MA 0x000cf360, with MA 0x000cef80 (STLport's find, unrolled by four).
bool MAPowerUp::findHudIcon(engine::mgTexture* texture) {
    std::vector<engine::mgTexture*>& icons = hudIcons();
    const auto it = std::find(icons.begin(), icons.end(), texture);
    if (it == icons.end())
        return false;
    m_hudIconIndex = static_cast<std::int32_t>(it - icons.begin());
    return true;
}

// MA 0x000cfd10, with MA 0x000cf8c0 (the vector's insert when full).
bool MAPowerUp::registerHudIcon(engine::mgTexture* texture) {
    if (!texture)
        return false;
    if (!findHudIcon(texture)) {
        hudIcons().push_back(texture);
        texture->addRef(); // slot 9 (+0x24)
        m_hudIconIndex = static_cast<std::int32_t>(hudIcons().size()) - 1;
    }
    return true;
}

// MA 0x000cfd90, with MA 0x00182400 (the deque's push_back).
void MAPowerUp::pushActive() {
    active().push_back(m_uid);
}

// MA 0x000cef60
void MAPowerUp::startExpiry() {
    m_timed = true;
    m_timer = kNetworkLifeTime;
}

// MA 0x000cf780 MAPowerUp::EnforceActiveLimit. The count is taken before
// each pop: with more than 50 queued, the front is looked up in the World's
// level library (+0x98); when it is still a power-up, the walk ends if the
// count is no longer above 50, else the power-up starts its 1 s fade (unless
// fading). The front is popped either way and the walk goes on while the
// deque is not empty, so UIDs that no longer resolve are dropped even below
// the limit, up to the next live power-up.
void MAPowerUp::enforceActiveLimit() {
    std::deque<std::uint32_t>& q = active();
    std::int32_t count = static_cast<std::int32_t>(q.size());
    if (count <= kActiveLimit)
        return;
    do {
        const std::uint32_t uid = q.front();
        engine::MoeEntityLibrary* library = World::get().levelLibrary();  // MA 0x000cb000, +0x98
        MoeEntity* e = library ? library->findByUid(uid, true) : nullptr; // MA 0x0006bf50
        if (e && e->isKindOf(classId("MAPowerUp"))) {
            if (count <= kActiveLimit)
                return;
            auto* powerUp = static_cast<MAPowerUp*>(e);
            if (!powerUp->m_expiring) {
                powerUp->m_expiring = true;
                powerUp->m_timer = kFadeTime;
            }
        }
        q.pop_front(); // MA 0x000133c0 frees an emptied block
        count = static_cast<std::int32_t>(q.size());
    } while (count != 0);
}

// MA 0x000cfe50: MACorporal's Validate; then, with a sound, the check is
// inverted in the original: a sound the ChatterBox HAS fails with "Sound
// event not available '<name>'" (the error replaced), one it lacks passes.
bool MAPowerUp::validate(void* context, std::string& error) {
    if (!MACorporal::validate(context, error)) // MA 0x000ea350
        return false;
    if (m_sound.empty())
        return true;
    ChatterBox* chatter = ChatterBox::get();     // MA 0x000d2220
    if (!chatter || !chatter->hasEvent(m_sound)) // MA 0x000d1670 (OpenMA: none passes)
        return true;
    error = "Sound event not available '";
    error += m_sound;
    error += "'";
    return false;
}

// MA 0x000cfdd0: the World's scene is read and dropped; a power-up with a HUD
// icon loads its texture (the renderer's slot 16) and enters it in the table
// (the table holds its own reference; the load's is released). The answer is
// MACorporal's Preload's and the load's, both evaluated.
bool MAPowerUp::preActivate() {
    bool loaded = true;
    (void)World::get().sceneMgr(); // MA 0x000cb000, 0x0002fba0
    if (!m_hudIcon.empty()) {
        engine::mgD3DRenderer* renderer = nullptr;
        engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
        engine::mgTexture* texture = nullptr;
        // OpenMA: nothing loads without a renderer (the original calls through it).
        if (renderer)
            loaded = renderer->findTexture(m_hudIcon.c_str(), &texture); // slot 16 (+0x40)
        registerHudIcon(texture);
        if (texture)
            texture->release(); // slot 10 (+0x28)
    }
    const bool base = MACorporal::preActivate(); // MA 0x000e9c20
    return base && loaded;
}

// MA 0x000d0160. The original asks IsKindOf(MAPowerUp) of the source and
// ignores the answer. OpenMA: copied only from an MAPowerUp. The cloak's two
// fields are not copied.
void MAPowerUp::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAPowerUp"))) {
        const auto& s = static_cast<const MAPowerUp&>(src);
        m_armor = s.m_armor;
        m_refillAmmo = s.m_refillAmmo;
        m_weaponUpgrades = s.m_weaponUpgrades;
        if (&s != this) {
            m_sound = s.m_sound;
            m_hudIcon = s.m_hudIcon;
        }
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x000cf430: the fraction is the time left over 1 s, stored as a float;
// the mask gets 0x102 and the bits blend 3 (0xc in bits 4:2) without the z
// write whatever the fraction; the alpha (mask 0x40) only within [0, 1] (a
// NaN passes); the node's slot 15 takes the state.
void MAPowerUp::updateFade() {
    if (!m_node)
        return;
    const float t = static_cast<float>(static_cast<X87>(m_timer) / kFadeTime);
    engine::MaterialRenderState state = m_node->renderState(); // MA 0x0004c290
    state.bits = ((state.bits & ~0x10u) | 0xcu) & ~0x400u;
    state.mask |= 0x102u;
    if (!(t < 0.0f) && !(t > 1.0f)) {
        state.mask |= 0x40u;
        state.alpha = t;
    }
    m_node->setRenderState(state); // slot 15 (+0x3c)
}

// MA 0x000cf4e0: MACorporal's update; a fading power-up counts down, fades
// and is deleted at 0; a timed one counts down (the unrounded difference
// compared) and starts its fade at 0. A body that moves (FastLength3 of its
// velocity not 0) clears corporal flag 0x1000.
void MAPowerUp::update(std::uint32_t dtMs) {
    MACorporal::update(dtMs); // MA 0x000e9530
    const double frameDt = engine::gameTimer().frameDt();
    if (m_expiring) {
        m_timer = static_cast<float>(static_cast<X87>(m_timer) - frameDt);
        updateFade();
        if (m_timer <= 0.0f)
            setPendingDelete(true); // MA 0x0006d6a0
    } else if (m_timed) {
        const X87 left = static_cast<X87>(m_timer) - frameDt;
        m_timer = static_cast<float>(left);
        if (left <= 0.0) {
            m_expiring = true;
            m_timer = kFadeTime;
        }
    }
    // OpenMA: nothing without a body (the original reads through it).
    if (const engine::MoePhysicsBody* body = physicsBody()) { // MA 0x000e5e30
        const Vec3& v = body->state().velocity;               // body +0x54
        if (!(math::fastLength3(v.x, v.y, v.z) == 0.0))       // MA 0x001f5900
            m_corporalFlags &= ~cf::StaticModel;
    }
}

// MA 0x000cedf0
bool MAPowerUp::isUseful(MoeEntity* collector) {
    if (!collector)
        return false; // OpenMA: the original asks a null collector its class
    if (collector->isExactly(classId("MAMech"))) {
        MechArmor* armor = static_cast<MAMech*>(collector)->armor(); // +0x1e4
        if (armor && !(armor->hitPoints(0) > 0))                     // MA 0x00104eb0
            return false;
    }
    if (m_armor != 0) {
        if (collector->isKindOf(classId("MAMech"))) {
            if (MechArmor* armor = static_cast<MAMech*>(collector)->armor()) {
                for (std::int32_t i = 0; i < kLocations; ++i) {
                    if (armor->percent(i) != 100) // MA 0x00104e90
                        return true;
                }
            }
        } else if (const MAEntity* e = asMAEntity(collector); e && e->hitPercent() != 100) { // +0x8c
            return true;
        }
    }
    // The loadout (+0xbc). OpenMA: a collector that is no corporal has none.
    MACorporal* corporal = asCorporal(collector);
    MoeEntity* loadout = corporal ? corporal->weaponLoadout() : nullptr;
    if (!loadout)
        return false;
    if (m_refillAmmo && !asWeaponLoadout(loadout)->areAllGroupsFull())
        return true;
    for (std::int32_t g = 0; g < kWeaponClasses; ++g) {
        if (m_weaponUpgrades[static_cast<std::size_t>(g)] == 0 ||
            asWeaponLoadout(loadout)->countActiveBarrels(g, false, false) == 0)
            continue;
        if (!asWeaponLoadout(loadout)->isMaxLevel(g))
            return true;
        if (!asWeaponLoadout(loadout)->isGroupFull(g))
            return true;
    }
    return false;
}

// MA 0x000cf3b0
void MAPowerUp::collect(MoeEntity* collector) {
    if (!collector || m_collected)
        return;
    m_collected = true;
    if (!m_sound.empty()) {
        if (ChatterBox* chatter = ChatterBox::get())       // MA 0x000d2220 (OpenMA: none, no sound)
            chatter->playEvent(m_sound, collector, false); // MA 0x000d2060
    }
    spawnDestructionEffect(); // slot 32 (+0x80)
    applyArmor(collector);
    if (m_refillAmmo) {
        if (MACorporal* corporal = asCorporal(collector))
            corporal->resetWeapons(); // MA 0x000e62a0, on the collector
    }
    applyWeaponUpgrades(collector);
    applyCloak(collector);
    startHudTimer(collector);
}

// MA 0x000cf1e0 MAPowerUp::ApplyArmor: outside network games, a collector
// under an MAPlayer gets the armour scaled by the difficulty (row 4, rounded
// to a float). A mech's six locations each get ftol(armour * scale) added,
// kept at the maximum (a negative amount fills it); with both legs above 0
// the destroyed-leg bytes are cleared. Anything else gets its hit points the
// same way and its percentage follows.
void MAPowerUp::applyArmor(MoeEntity* collector) {
    float scale = 1.0f;
    MoeEntity* owner = collector->parent();
    if (!GameOptions::get().isMultiplayer() && owner && owner->isKindOf(classId("MAPlayer")))
        scale =
            static_cast<float>(MADifficulty::getScale(kArmorScaleRow, kCurrentDifficulty)); // MA 0x00181b00
    if (collector->isKindOf(classId("MAMech"))) {
        MechArmor* armor = static_cast<MAMech*>(collector)->armor(); // +0x1e4
        if (!armor)
            return;
        for (std::int32_t i = 0; i < kLocations; ++i) {
            const std::int32_t maximum = armor->maxHitPoints(i);                   // MA 0x00104e70
            const std::int32_t amount = ftol32(static_cast<X87>(m_armor) * scale); // MA 0x001d0a50
            std::int32_t value = maximum;
            if (amount >= 0 && armor->hitPoints(i) + amount <= maximum)
                value = armor->hitPoints(i) + amount;
            armor->setHitPoints(i, value); // MA 0x00104e30
        }
        if (armor->hitPoints(kRightLeg) != 0 && armor->hitPoints(kLeftLeg) != 0)
            static_cast<MAMech*>(collector)->clearLegGimps(); // +0x8a5, +0x8a4
        return;
    }
    // OpenMA: the hit points are read as an MAEntity's (+0x84, +0x88).
    MAEntity* entity = asMAEntity(collector);
    if (!entity)
        return;
    const std::int32_t maximum = entity->maxHitPoints();
    const std::int32_t amount = ftol32(static_cast<X87>(m_armor) * scale);
    std::int32_t value = maximum;
    if (amount >= 0) {
        value = amount + entity->hitPoints();
        if (maximum < value)
            value = maximum;
    }
    entity->setHitPoints(value);
    entity->updateHitPercent(); // MA 0x00103330
}

// MA 0x000cef20: the count is read again after each selection.
void MAPowerUp::applyWeaponUpgrades(MoeEntity* collector) {
    MACorporal* corporal = asCorporal(collector);
    if (!corporal)
        return; // OpenMA: the original calls it as an MACorporal
    for (std::int32_t g = 0; g < kWeaponClasses; ++g) {
        for (std::int32_t i = 0; i < m_weaponUpgrades[static_cast<std::size_t>(g)]; ++i)
            corporal->selectWeaponGroupFor(g); // MA 0x000e9260
    }
}

// MA 0x000ceee0. The CloakingDuration is not read here.
void MAPowerUp::applyCloak(MoeEntity* collector) {
    if (!m_cloaking || !collector->isKindOf(classId("MAMover")))
        return;
    auto* mover = static_cast<MAMover*>(collector);
    mover->setDefenseType(kCloakDefenseType); // +0x1bc
    mover->setDefense(true, false);           // slot 43 (+0xac)
}

// MA 0x000cf320
void MAPowerUp::startHudTimer(MoeEntity* collector) {
    MoeEntity* owner = collector->parent();
    if (!owner || !owner->isKindOf(classId("MAPlayer")) || m_hudIcon.empty())
        return;
    static_cast<MAPlayer*>(owner)->startPowerupTimer(m_hudIconIndex); // MA 0x000d2f90
}

// MA 0x000d0230 MAPowerUp::SaveProperties: PowerupArmor, RefillAllAmmo (0/1)
// and the six PowerupWeaponFireClass%d (int32), PowerupSound and
// HUDIconImage (string), EnableCloaking (0/1), CloakingDuration (float), then
// MACorporal's.
bool MAPowerUp::saveProperties(moe::PropertyBag& bag) {
    bag.set("PowerupArmor", Variant::makeInt32(m_armor));
    bag.set("RefillAllAmmo", Variant::makeInt32(m_refillAmmo ? 1 : 0));
    for (int i = 0; i < kWeaponClasses; ++i)
        bag.set(weaponClassKey(i), Variant::makeInt32(m_weaponUpgrades[static_cast<std::size_t>(i)]));
    bag.set("PowerupSound", Variant::makeString(m_sound));
    bag.set("HUDIconImage", Variant::makeString(m_hudIcon));
    bag.set("EnableCloaking", Variant::makeInt32(m_cloaking ? 1 : 0));
    bag.set("CloakingDuration", Variant::makeFloat(m_cloakingDuration));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x000d0890 MAPowerUp::LoadProperties: the current values by default.
// PowerupPrimary, PowerupSecondary and PowerupTactical load the first three
// upgrades, which PowerupWeaponFireClass0..5 then load again (the classes
// win when present).
bool MAPowerUp::loadProperties(const moe::PropertyBag& bag) {
    m_armor = bag.get("PowerupArmor", Variant::makeInt32(m_armor)).asInt32();
    m_refillAmmo = bag.get("RefillAllAmmo", Variant::makeInt32(m_refillAmmo ? 1 : 0)).asInt32() != 0;
    m_weaponUpgrades[0] = bag.get("PowerupPrimary", Variant::makeInt32(m_weaponUpgrades[0])).asInt32();
    m_weaponUpgrades[1] = bag.get("PowerupSecondary", Variant::makeInt32(m_weaponUpgrades[1])).asInt32();
    m_weaponUpgrades[2] = bag.get("PowerupTactical", Variant::makeInt32(m_weaponUpgrades[2])).asInt32();
    for (int i = 0; i < kWeaponClasses; ++i) {
        std::int32_t& upgrade = m_weaponUpgrades[static_cast<std::size_t>(i)];
        upgrade = bag.get(weaponClassKey(i), Variant::makeInt32(upgrade)).asInt32();
    }
    m_sound = cString(bag.get("PowerupSound", Variant::makeString(m_sound)));
    m_hudIcon = cString(bag.get("HUDIconImage", Variant::makeString(m_hudIcon)));
    m_cloaking = bag.get("EnableCloaking", Variant::makeInt32(m_cloaking ? 1 : 0)).asInt32() != 0;
    m_cloakingDuration = bag.get("CloakingDuration", Variant::makeFloat(m_cloakingDuration)).asFloat();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

MAPowerUp* asPowerUp(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAPowerUp")) ? static_cast<MAPowerUp*>(entity) : nullptr;
}

} // namespace ma::game
