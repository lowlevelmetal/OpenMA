#pragma once

// MAEffect, an effect entity (MoeClassInfo 0x0034cb18, 0x230 bytes, primary
// vtable 0x00305cd8 with 42 slots, scene node observer 0x00305cc0 at +0x98,
// message receiver 0x00305cc8 at +0x24, property interface 0x00305cd0 at
// +0x20; unit G21, local/re/maps/fx.md 9.2): an MACorporal whose visuals are
// its model and modifier tree (explosions, muzzle flashes, smoke columns are
// data), with what the code adds: a delayed blast (G09's BlastDamage at
// +0x18c), a timed removal with an optional direct hit on the entity it is
// attached to, and the attachment itself (the effect follows its owner, or a
// mech's skeleton). MACorporal::SpawnEffect (MA 0x000e77f0) spawns them.
//
// Slots it keeps from MACorporal: 2 is MA 0x0017ad30 (a forward to
// MACorporal::Validate, ported in game/entity/MACorporal.cpp), 3 MA
// 0x00126cd0 (an identical copy of MACorporal::IsValidParent), the
// receiver's slot 0 MA 0x00130940 (an identical copy of MACorporal's
// OnMessage); 11, 15 and the rest MACorporal's. The observer's slot 0 MA
// 0x001309e0 is the thunk to the deleting destructor. Slots 16-18 (MA
// 0x001308b0 DeclareAttributes, 0x00130c20 SetAttribute, 0x00130cb0
// GetAttribute) are the editor's.

#include "core/Transform.h"
#include "game/entity/MACorporal.h"
#include "game/weapons/BlastDamage.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
struct SceneQueryResult;
} // namespace ma::engine

namespace ma {
struct Ray;
} // namespace ma

namespace ma::game {

class MAEffect : public MACorporal {
public:
    // MA 0x001309f0 MAEffect::MAEffect: MACorporal's, then the blast (MA
    // 0x0018ecf0, unit G09's: zeros), the attachment and timers cleared, the
    // player index -1, indestructible, MoeEntity's flag 0x8, shadows (0x8000)
    // and 0x4000 cleared, not collidable, the body's terrain follow off.
    MAEffect();
    // MA 0x00130e90 MAEffect::Create (0x230 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00305cd8 --------------------------------------------
    // slot 1 (+0x04) MA 0x00130b20 (scalar deleting), MA 0x001307b0
    // MAEffect::~MAEffect (the vtables reset, MA 0x000117e0 on the blast, a
    // no-op, then MACorporal's destructor MA 0x000eb4c0).
    ~MAEffect() override;
    // slot 4 (+0x10) MA 0x00130960 MAEffect::GetTypeName: "3D Effect/Object".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001312f0 MAEffect::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00130820 MAEffect::Activate
    bool activate() override;
    // slot 10 (+0x28) MA 0x00130b80 (named maybe_MAEffect::Deactivate;
    // OpenMA: MAEffect::OnRemove). MA 0x0012fb20 is an identical copy in the
    // slot of its three subclasses, which inherit this.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x00130970 MAEffect::CopyFromTemplate
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001307a0 MAEffect::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00305cd0) -----------------------
    // slot 0 MA 0x00131490 MAEffect::SaveProperties: EffectBlastDamage
    // (uint32), EffectBlastRadius, EffectBlastDelay (float),
    // EffectBlastDamageDone (int32 0/1), then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00131740 MAEffect::LoadProperties: the same keys, the
    // current values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00130860 MAEffect::SetDirectDamageTimer(on, time, damage): the
    // direct-hit flag, the removal pending when it or the kill timer is on,
    // corporal flag 0x8000000 with it, then the removal time as given (not
    // added to the game time) and the damage.
    void setDirectDamageTimer(bool on, float time, std::uint32_t damage);
    // MA 0x00130950 MAEffect::Detach: the attachment cleared (+0x1ac).
    void detach() { m_attachedUid = 0; }
    // MA 0x00130b40 MAEffect::SetKillTimer(on, seconds): the kill flag, the
    // removal pending when it or the direct hit is on, the removal time the
    // game time + seconds.
    void setKillTimer(bool on, float seconds);
    // MA 0x00130d30 MAEffect::AttachTo(owner, skeleton): the owner's UID
    // (nothing without an owner that has a scene node); with `skeleton` and an
    // MAMech owner that has a skeleton node, the offset is the effect's
    // position in that node's space; otherwise the effect's position less
    // the owner's. The node's world transform is kept (+0x1b0).
    void attachTo(engine::MoeEntity* owner, bool skeleton);
    // MA 0x00130f40 MAEffect::ApplyDirectDamage: with the direct hit on and a
    // damage, the attached entity (when it still exists) gets a damage
    // message from this effect, handed straight to its receiver (not posted):
    // a building only when a ray of 10 from 20% behind the effect along the
    // building's direction finds the building, with the ray's hit point and
    // the damage in the impact; any other entity with an empty impact naming
    // this effect.
    void applyDirectDamage();
    // MA 0x00130bd0 (named maybe_MAEffect::RayTestEntity): a ray query of
    // `length` from `ray` (type 3, details wanted) through the World's scene.
    static void rayTestEntity(const Ray& ray, float length, engine::SceneQueryResult& result);

    // --- fields --------------------------------------------------------------------
    // The splash damage and the direct damage MACorporal::PreDamage and the
    // 'Mech armour read of an MAEffect sender, and the player index it was
    // spawned for (SpawnEffect writes it).
    std::uint32_t blastDamage() const { return m_blast.amount(); }
    float blastRadius() const { return m_blast.radius(); }
    float blastDelay() const { return m_blastDelay; }
    bool blastDone() const { return m_blastDone; }
    std::uint32_t directDamage() const { return m_directDamage; }
    // +0x188: what a barrel spawned the effect for (1 its charge effect, 2 its
    // fire effect, 0 otherwise; unit G08's MABarrel writes and reads it).
    std::int32_t barrelKind() const { return static_cast<std::int32_t>(m_unknown188); }
    void setBarrelKind(std::int32_t kind) { m_unknown188 = static_cast<std::uint32_t>(kind); }
    std::int32_t playerIndex() const { return m_playerIndex; }
    void setPlayerIndex(std::int32_t index) { m_playerIndex = index; }
    std::uint32_t attachedUid() const { return m_attachedUid; }
    const Vec3& attachOffset() const { return m_attachOffset; }
    bool attachedToSkeleton() const { return m_attachToSkeleton; }
    bool killTimerOn() const { return m_killTimerOn; }
    bool directDamageOn() const { return m_directDamageOn; }
    bool killPending() const { return m_killPending; }
    float killTime() const { return m_killTime; }

protected:
    std::uint32_t m_unknown188 = 0;   // +0x188 (copied by CopyFromTemplate; see barrelKind())
    BlastDamage m_blast;              // +0x18c radius, +0x190 damage (unit G09's BlastDamage)
    float m_blastDelay = 0.0f;        // +0x1a4 EffectBlastDelay (seconds)
    bool m_blastDone = false;         // +0x1a8 EffectBlastDamageDone
    std::uint32_t m_attachedUid = 0;  // +0x1ac the entity it follows
    Transform m_attachTransform;      // +0x1b0 the owner's node's world transform at AttachTo
    Vec3 m_attachOffset;              // +0x210
    bool m_attachToSkeleton = false;  // +0x21c
    bool m_killTimerOn = false;       // +0x21d
    bool m_directDamageOn = false;    // +0x21e
    std::uint32_t m_directDamage = 0; // +0x220
    bool m_killPending = false;       // +0x224
    float m_killTime = 0.0f;          // +0x228 (game time, seconds)
    std::int32_t m_playerIndex = -1;  // +0x22c
};

// The entity as an MAEffect: null when it is none.
MAEffect* asEffect(engine::MoeEntity* entity);
const MAEffect* asEffect(const engine::MoeEntity* entity);

} // namespace ma::game
