#pragma once

// MAModSubObjectTerrainHit (MoeClassInfo 0x0034d158, 0x124 bytes, vtables
// 0x0030b0b0, 0x0030b0a8 at +0x20, 0x0030b0a0 at +0x24, the node listener
// 0x0030b098 at +0xc4; local/re/maps/subobj.md 5.7): a .cfx effect on the
// bound node that fires (effect event 200) when the node comes within
// TriggerHeight of the terrain, and stops (event 201) when the node rises
// again or has stayed down for EffectResetTime ms. Footstep dust and
// splashes; RainOnly ones wait for the rain. It has no time window.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class SceneNode;
}

namespace ma::game {

class MAModSubObjectTerrainHit : public MAModSubObject {
public:
    // The effect events (mgFX::SceneNode::TriggerEvent).
    static constexpr std::int32_t kEventStart = 200;
    static constexpr std::int32_t kEventStop = 201;
    // The precipitation intensity above which RainOnly effects play
    // (0x003036c0, MAModSubObjectEffect's).
    static constexpr float kRainThreshold = 0.15f;

    // MA 0x001597d0 MAModSubObjectTerrainHit::MAModSubObjectTerrainHit:
    // MAModSubObject's; no effect, no file, not in contact, trigger height
    // 0, reset time 300 ms, not RainOnly.
    MAModSubObjectTerrainHit();
    // MA 0x00159900 MAModSubObjectTerrainHit::Create (0x124 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001599b0 (scalar deleting), MA 0x00159880 (the
    // destructor); the listener's slot 0 MA 0x00159870.
    ~MAModSubObjectTerrainHit() override;
    // slot 2 (+0x08) MA 0x001599d0 (unnamed): the parent's answer (MA
    // 0x00170970), then a named effect file must exist ("Effect file '%s'
    // does not exist").
    bool validate(void* context, std::string& error) override;
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x001594d0 MAModSubObjectTerrainHit::Reset: the
    // parent's; not in contact; the effect made from the file (false when
    // the World's resource cache cannot), placed at the node's origin as its
    // child; outside the editor it is marked stopped and remembers whether
    // it rains already; it starts unless it waits for the rain. True.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00142b20 (MASubObjRespondEffect's OnRemove, shared
    // by this class): MAModSubObject's, then an enabled modifier's effect
    // destroyed.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x00149520 MAModSubObject::PrecacheEffect.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00159b80 MAModSubObjectTerrainHit::CopyFrom: the
    // file (unless the same object), TriggerHeight, EffectResetTime and
    // RainOnly (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001593b0 MAModSubObjectTerrainHit::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001594c0 (unnamed): "Terrain Hit Effect - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00149680 (unnamed, shared): "Plays an effect when
    // the subobject collides with the terrain".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001596a0 MAModSubObjectTerrainHit::Update: with an
    // effect: a RainOnly effect stops (201) until it rains; the node's world
    // height at or below the terrain's height + TriggerHeight: on contact
    // event 200 and the time noted, staying down past EffectResetTime ms
    // event 201; above it: event 201, not in contact. True. (No time
    // window.)
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00159bf0 MAModSubObjectTerrainHit::SaveProperties
    // (EffectFile string; TriggerHeight float; EffectResetTime uint32;
    // RainOnly int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00159e80 MAModSubObjectTerrainHit::LoadProperties:
    // the same keys (strings up to the first NUL), then the parent's. The
    // default the original passes for TriggerHeight is the effect file's
    // name as a string value (converted to a float when the key is missing).
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::SceneNode* effect() const { return m_effect; }
    const std::string& effectFile() const { return m_effectFile; }
    bool inContact() const { return m_inContact; }
    float triggerHeight() const { return m_triggerHeight; }
    std::uint32_t contactTime() const { return m_contactTime; }
    std::uint32_t effectResetTime() const { return m_effectResetTime; }
    bool rainOnly() const { return m_rainOnly; }
    bool rainStarted() const { return m_rainStarted; }

protected:
    engine::SceneNode* m_effect = nullptr;   // +0xe0 (an mgFX::SceneNode)
    std::string m_effectFile;                // +0xe4 (key EffectFile)
    bool m_inContact = false;                // +0xf0
    float m_triggerHeight = 0.0f;            // +0x104 (key TriggerHeight)
    std::uint32_t m_contactTime = 0;         // +0x108 (not set by the constructor)
    std::uint32_t m_effectResetTime = 300;   // +0x110 (key EffectResetTime, ms)
    bool m_rainOnly = false;                 // +0x114 (key RainOnly)
    bool m_rainStarted = false;              // +0x115
    std::vector<std::uint32_t> m_unknown118; // +0x118 (a vector of dwords; no reader found)
};

} // namespace ma::game
