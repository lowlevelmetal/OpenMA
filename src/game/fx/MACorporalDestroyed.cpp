#include "game/fx/MACorporalDestroyed.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneNode.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

// MA 0x0017aca0 MACorporalDestroyed::MACorporalDestroyed
MACorporalDestroyed::MACorporalDestroyed() {
    m_corporalFlags &= ~cf::Flag4;
    m_indestructible = true; // +0x94
}

// MA 0x0017aec0 (scalar deleting), MA 0x0017ad00
MACorporalDestroyed::~MACorporalDestroyed() = default;

// MA 0x0017ae10 MACorporalDestroyed::Create
std::unique_ptr<MoeEntity> MACorporalDestroyed::create() {
    return std::make_unique<MACorporalDestroyed>();
}

// MA 0x0017ad50
const char* MACorporalDestroyed::typeName() const {
    return "Generic 3D Object (Destroyed)";
}

// MA 0x0017ac90 MACorporalDestroyed::GetClassInfo
const moe::ClassInfo* MACorporalDestroyed::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACorporalDestroyed");
    return info;
}

std::deque<std::uint32_t>& MACorporalDestroyed::wrecks() {
    static std::deque<std::uint32_t> uids; // 0x00389290
    return uids;
}

// MA 0x00236490 StaticInit_Object_389290 (the deque's constructor, MA
// 0x000cfc10, which the power-ups' deque shares).
void MACorporalDestroyed::constructWrecks() {
    wrecks().clear();
}

// MA 0x0017aee0 MACorporalDestroyed::Activate: MACorporal's; static-model
// and shadow flags (0x2000, 0x8000) cleared and the node's shadow off; not
// registered; removal 13 s from now. Debris with a DamageTimer above 0 is
// made collidable (slot 5), checked for collisions every frame (+0x11c 0),
// collision type 2, and its timer becomes the game time it ends.
bool MACorporalDestroyed::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    m_corporalFlags &= ~(cf::NotStaticModel | cf::CastShadows);
    if (m_node)
        m_node->setCastShadow(false); // MA 0x0004c390
    m_registered = false;
    const X87 now = engine::gameTimer().gameTime();
    m_expiry = static_cast<float>(now + kLifeTime);
    if (m_damageTimer > 0.0f) {
        setCollidable(true); // slot 5 (+0x14)
        m_unknown11c = 0;
        m_collisionType = 2;
        m_damageTimer = static_cast<float>(engine::gameTimer().gameTime() + static_cast<X87>(m_damageTimer));
    }
    return true;
}

// MA 0x0017add0: the original copies without asking the source's class.
// OpenMA: copied only from an MACorporalDestroyed.
void MACorporalDestroyed::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACorporalDestroyed"))) {
        const auto& s = static_cast<const MACorporalDestroyed&>(src);
        m_damageTimer = s.m_damageTimer;
        m_damageAmount = s.m_damageAmount;
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x0017b040 MACorporalDestroyed::UpdateFade: the fraction is computed
// from the double game time and stored as a float before the tests; the
// mask gets 0x102 and the bits the alpha blend (0x8 in bits 4:2) without the
// z write whatever the fraction; the alpha (mask 0x40) only within [0, 1]
// (a NaN passes); the node's slot 15 takes the state.
void MACorporalDestroyed::updateFade() {
    if (!m_node)
        return;
    const float t =
        static_cast<float>((static_cast<X87>(m_expiry) - engine::gameTimer().gameTime()) / kFadeTime);
    engine::MaterialRenderState state = m_node->renderState(); // MA 0x0004c290
    state.mask |= 0x102u;
    state.bits = ((state.bits & ~0x14u) | 0x8u) & ~0x400u;
    if (!(t < 0.0f) && !(t > 1.0f)) {
        state.mask |= 0x40u;
        state.alpha = t;
    }
    m_node->setRenderState(state); // slot 15 (+0x3c)
}

// MA 0x0017b0f0 MACorporalDestroyed::Update: MACorporal's; the node is
// collidable (both bits) while the game time is below the damage end time;
// a fading wreck fades. Past its expiry a registered wreck starts a 1 s fade
// (and stays), a registered one that faded is deleted, any other is made
// non-collidable, loses corporal flag 0x80000 and its node's owner, and is
// deleted.
void MACorporalDestroyed::update(std::uint32_t dtMs) {
    MACorporal::update(dtMs); // MA 0x000e9530
    engine::SceneNode* node = m_node;
    if (engine::gameTimer().gameTime() < static_cast<X87>(m_damageTimer)) {
        if (node)
            node->setCollidable(true, 1); // MA 0x0004c1c0
    } else if (node) {
        node->setCollidable(false, 1);
    }
    if (m_fading)
        updateFade();
    const X87 now = engine::gameTimer().gameTime();
    if (!(now > static_cast<X87>(m_expiry)))
        return;
    if (m_registered) {
        if (!m_fading) {
            m_fading = true;
            m_expiry = static_cast<float>(now + kFadeTime);
            return;
        }
    } else if (node) {
        node->setCollidable(false, 1);
        m_corporalFlags &= ~cf::Flag80000;
        node->setOwner(nullptr); // MA 0x0004c160
    }
    setPendingDelete(true); // MA 0x0006d6a0
}

// MA 0x0017b300 MACorporalDestroyed::RegisterWreck
void MACorporalDestroyed::registerWreck() {
    m_registered = true;
    m_expiry = static_cast<float>(engine::gameTimer().gameTime() + kRegisteredLifeTime);
    wrecks().push_back(m_uid); // MA 0x00182400 (the deque's push_back)
}

// MA 0x0017b1c0 MACorporalDestroyed::EnforceWreckLimit. The count is taken
// before each pop: with more than 30 queued, the front is looked up in the
// World's level library (+0x98); when it is still a wreck, the walk ends if
// the count is no longer above 30, else the wreck starts its 1 s fade
// (unless fading). The front is popped either way and the walk goes on
// while the deque is not empty, so UIDs that no longer resolve are dropped
// even below the limit, up to the next live wreck.
void MACorporalDestroyed::enforceWreckLimit() {
    std::deque<std::uint32_t>& q = wrecks();
    std::int32_t count = static_cast<std::int32_t>(q.size());
    if (count <= kWreckLimit)
        return;
    do {
        const std::uint32_t uid = q.front();
        engine::MoeEntityLibrary* library = World::get().levelLibrary();  // MA 0x000cb000, +0x98
        MoeEntity* e = library ? library->findByUid(uid, true) : nullptr; // MA 0x0006bf50
        if (e && e->isKindOf(classId("MACorporalDestroyed"))) {
            if (count <= kWreckLimit)
                return;
            auto* wreck = static_cast<MACorporalDestroyed*>(e);
            if (!wreck->m_fading) {
                wreck->m_fading = true;
                wreck->m_expiry = static_cast<float>(engine::gameTimer().gameTime() + kFadeTime);
            }
        }
        q.pop_front();
        count = static_cast<std::int32_t>(q.size());
    } while (count != 0);
}

// MA 0x0017b360 MACorporalDestroyed::SaveProperties
bool MACorporalDestroyed::saveProperties(moe::PropertyBag& bag) {
    bag.set("DamageTimer", Variant::makeFloat(m_damageTimer));
    bag.set("DamageAmount", Variant::makeFloat(m_damageAmount));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x0017b4e0 MACorporalDestroyed::LoadProperties
bool MACorporalDestroyed::loadProperties(const moe::PropertyBag& bag) {
    m_damageTimer = bag.get("DamageTimer", Variant::makeFloat(m_damageTimer)).asFloat();
    m_damageAmount = bag.get("DamageAmount", Variant::makeFloat(m_damageAmount)).asFloat();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

} // namespace ma::game
