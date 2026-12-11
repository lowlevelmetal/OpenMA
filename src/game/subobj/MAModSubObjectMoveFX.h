#pragma once

// MAModSubObjectMoveFX (MoeClassInfo 0x0034cefc, 0x10c bytes, 31 slots,
// vtables 0x00308848, 0x00308840 at +0x20, 0x00308838 at +0x24, the node
// listener 0x00308830 at +0xc4; local/re/maps/subobj.md 5.7, fx.md 9.6): a
// .cfx effect attached to the bound node that plays while the node moves
// (dust behind wheels and tracks, water wakes). At Reset the effect is made,
// attached and started, then marked stopped; every game frame a node that
// moved since the last frame sends the effect event 200 (start) and the next
// frame event 201 (stop), so a moving node alternates them (the original's).
// No time window: slot 23 does not consult it.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <memory>
#include <string>
#include <vector>

namespace ma::game {

class MAModSubObjectMoveFX : public MAModSubObject {
public:
    // The effect events (mgFX::SceneNode::TriggerEvent).
    static constexpr std::int32_t kEventStart = 200;
    static constexpr std::int32_t kEventStop = 201;

    // MA 0x001495f0 MAModSubObjectMoveFX::MAModSubObjectMoveFX:
    // MAModSubObject's; no effect, no file, the list +0x100 empty. (The last
    // position and the playing flag are left to Reset: 0 here.)
    MAModSubObjectMoveFX();
    // MA 0x00149720 MAModSubObjectMoveFX::Create (0x10c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001497d0 (scalar deleting), MA 0x001496a0 (the
    // destructor); the listener's slot 0 MA 0x00149690.
    ~MAModSubObjectMoveFX() override;
    // slot 2 (+0x08) MA 0x001497f0 (unnamed): the parent's answer (MA
    // 0x00170970), then a named effect file must exist ("Effect file '%s'
    // does not exist").
    bool validate(void* context, std::string& error) override;
    // slot 4: MA 0x00122450 ("MAModSubObject", inherited).
    // slot 9 (+0x24) MA 0x00149420 MAModSubObjectMoveFX::Start: the parent's;
    // not playing; the World's +0x28 read (dropped); without an effect and
    // with a file, the World's resource cache instantiates it (false when it
    // cannot) and it is named after the file; the effect is placed at 0,
    // becomes a child of the bound node (without one the target is looked
    // up and dropped) and starts; outside the editor it is marked stopped;
    // the last position 0. True.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00142b20 (the body of MASubObjRespondEffect's
    // OnRemove): the parent's, then an enabled modifier's effect is
    // destroyed (the World's scene manager read first and dropped).
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x00149520 MAModSubObject::PrecacheEffect.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x001498c0 (unnamed): the file (whatever
    // keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00149340 MAModSubObjectMoveFX::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001493b0 (unnamed): "Moving Effect".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00149680 (unnamed; MAModSubObjectTerrainHit's
    // too): "Plays an effect when the subobject collides with the terrain".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001493c0 MAModSubObjectMoveFX::Update: with an
    // effect, a moving node (slot 30) that is not playing starts it (event
    // 200); otherwise a playing effect is stopped (201). True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x0015f970 (inherited).
    // slot 30 (+0x78) MA 0x00149570 (unnamed; OpenMA: IsMoving): true in the
    // editor; without a node false; otherwise the node's world position is
    // compared with the last one (which it replaces): true when the
    // distance (Math::SqrtClamped of the float sum of the squares) is
    // above 0.
    virtual bool isMoving();

    // +0x20 slot 0: MA 0x00149910 MAModSubObjectMoveFX::SaveProperties
    // (EffectFile), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001499d0 MAModSubObjectMoveFX::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::SceneNode* effect() const { return m_effect; }
    const std::string& effectFile() const { return m_effectFile; }
    void setEffectFile(const std::string& file) { m_effectFile = file; }
    const Vec3& lastPosition() const { return m_lastPosition; }
    bool playing() const { return m_playing; }

protected:
    engine::SceneNode* m_effect = nullptr;   // +0xe0 (an mgFX::SceneNode)
    std::string m_effectFile;                // +0xe4
    Vec3 m_lastPosition{};                   // +0xf0
    bool m_playing = false;                  // +0xfc
    std::vector<std::uint32_t> m_unknown100; // +0x100 (a list freed by the destructor; no user found)
};

} // namespace ma::game
