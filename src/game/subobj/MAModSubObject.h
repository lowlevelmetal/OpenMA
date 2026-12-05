#pragma once

// MAModSubObject (MoeClassInfo 0x0034c870, 0xe0 bytes, vtables 0x00303a08 with
// 30 slots, 0x003039fc at +0x20, 0x003039f4 at +0x24 and the node listener
// 0x003039ec at +0xc4; local/re/maps/subobj.md 2.3-2.5, vtables.md 5.2): the
// base of the sub-object modifiers of the .MTB trees (34 subclasses).
//
// A sub-object modifier acts on one scene node of its target's model, the
// node whose name its SubObjectName names. GetNode (slot 29) binds it to that
// node the first time it is asked, through the model's FindByHash, and
// listens for the node's destruction. Every game frame the Update pass calls
// slot 7, which runs the per-class work (slot 23) only when ShouldRun (slot
// 24) lets it: ShouldRun is the gate by the target's state (frozen,
// distance to the cameras, warning level, damage window; on a 'Mech the
// resource in use, the heat and the front torso's armour).
//
// The editor slots 16-18 (MA 0x00122460, 0x001226f0, 0x001227c0) and the
// editor-only branches selected by MoeEntityLibrary::editorMode() (never set
// in retail) are kept where they are plain conditions; the attribute
// declarations are not ported.

#include "engine/moe/MoeEntityModifier.h"
#include "engine/scene/Subject.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class SceneNode;
}

namespace ma::game {

struct VertexShaderRef;

class MAModSubObject : public engine::MoeEntitySubModifier {
public:
    // ResourceType (+0xc8): the 'Mech resource a modifier follows.
    enum ResourceType : std::int32_t {
        kResourceNone = 0,
        kResourceCooling = 1,
        kResourceArmorDamage = 2,
        kResourcePrimaryFiring = 3,
        kResourceSecondaryFiring = 4,
        kResourceTacticalFiring = 5,
        kResourceDefensiveFiring = 6,
        kResourceJumpJetting = 7,
    };

    // MA 0x001225f0 MAModSubObject::MAModSubObject: MoeEntitySubModifier's;
    // no resource, not a 'Mech, armour location -1, heating 0..100, no
    // listener registered, a bind pending, not in range; flags | 0x100.
    MAModSubObject();
    // MA 0x00122a60 MAModSubObject::Create (0xe0 bytes from the
    // "Moe\MoeEntity" heap in the original)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00122b10 MAModSubObject::`scalar deleting dtor', MA
    // 0x00122680 MAModSubObject::~MAModSubObject; the listener's slot 0 MA
    // 0x00122670 (the deleting destructor reached through +0xc4).
    ~MAModSubObject() override;

    // slot 2: MA 0x00170970, which answers what MA 0x0016dee0 and MA
    // 0x00070e90 answer: MoeEntity's Validate (inherited).
    // slot 3: MA 0x00131af0 (true, inherited).
    // slot 4 (+0x10) MA 0x00122450 (unnamed): "MAModSubObject".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00120950 (named MAModSubObject::Tick; the
    // subclasses' slot 7) and MA 0x00122570 (MAModSubObject's own, the body
    // of MoeEntitySubModifier::Tick): when ShouldRun, slot 23; then
    // MoeEntityModifier's Update (MA 0x00127c00, nothing).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00122440 MAModSubObject::Reset: the
    // sub-modifier's reset (MoeEntityModifier::Reset).
    bool activate() override;
    // slot 10 (+0x28) MA 0x001226b0 MAModSubObject::OnRemove (and its copy
    // MA 0x001440e0, named MAModSubObject::OnRemoveShared): the
    // sub-modifier's (MA 0x00124670, nothing), then the listener leaves the
    // node.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x001225a0 MAModSubObject::CopyFrom: ResourceType,
    // MinHeating and MaxHeating (whatever keepIdentity says), then the
    // sub-modifier's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00122430 MAModSubObject::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00122580 (unnamed): "null - Node".
    const char* targetLabel() const override;
    // slot 23 (+0x5c) MA 0x00122590 MAModSubObject::IsActiveNow: the
    // sub-modifier's time window (MA 0x00214310). The subclasses put their
    // per-frame work in this slot.
    bool isActiveNow() override;
    // slot 24 (+0x60) MA 0x00122bf0 MAModSubObject::ShouldRun: the gate by
    // the target's state (subobj.md 2.4).
    bool shouldRun() override;
    // slots 25-28: MoeEntitySubModifier's (MA 0x00214430, 0x00214440,
    // 0x00011690, 0x00121020).
    // slot 29 (+0x74) MA 0x00122b30 MAModSubObject::GetNode: the bound node,
    // binding it on the first call (find mode 2, all children): a failed bind
    // disables the modifier; a bound 'Mech target records the armour
    // location of the node. Later, a node no longer active in its switch
    // (bit 14 of its flags clear) is unbound and bound again with find
    // mode 1, and the node it had is returned.
    virtual engine::SceneNode* node();

    // +0x20 slot 0: MA 0x00122dd0 MAModSubObject::SaveProperties
    // (ResourceType, MinHeating, MaxHeating; int32), then the sub-modifier's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00122fe0 MAModSubObject::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00131b00, the message type read (MoeEntity's).

    // MA 0x00122840 MAModSubObject::BindNode(findMode): the target's model
    // (MACorporal +0xa8) finds the node by the name hash (slot 22,
    // FindByHash); the listener joins the node's observers. Without a
    // target the modifier deletes itself; without a model or a node the
    // answer is false. (The original builds an error text from the
    // descriptions and drops it.)
    bool bindNode(std::int32_t findMode);
    // MA 0x00122930 MAModSubObject::UnbindNode: the listener leaves the node,
    // which is forgotten. True.
    bool unbindNode();
    // MA 0x00122990 MAModSubObject::IsNearAnyCamera(entity, radius): false
    // without a library; true for a game-critical entity (MAEntity +0x9c bit
    // 8) or one without a model; otherwise whether the model's world
    // position is nearer than max(far plane, radius) to a camera whose view
    // is enabled (squared distances, x87).
    bool isNearAnyCamera(engine::MoeEntity& entity, float radius) const;

    // MA 0x0015e750 MAModSubObject::StepClamp(v, rate, sign, min, max): v
    // moves by frameDt * rate * sign (the timer's double frame time) and is
    // stored; past max it becomes max, below min it becomes min, and then
    // the answer is true. The comparisons use the unrounded sum.
    static bool stepClamp(float& value, float rate, float sign, float min, float max);
    // MA 0x00149520 MAModSubObject::PrecacheEffect (slot 11 of the classes
    // with an effect file at +0xe4: MAModSubObjectEffect,
    // MASubObjRespondEffect, MoveFX, TerrainHit): the World's resource cache
    // preloads the file when there is one; the answer is that and'ed with
    // the parent's PreActivate (true).
    static bool precacheEffect(const std::string& effectFile);
    // MA 0x00145f00 (named MAModSubObject::BindVertexShaderToMeshes; the
    // helper of MAModSubObjectShield and MAModSubObjectUVAnimate, whose colour
    // +0xe0 and flag +0xea are `colour` and `materialColour`): with a node,
    // the scene's global light colour and the environment's directional
    // colour (white in the editor) are read; then, when the node is an
    // Object3D, each mesh gets the shader and the colour becomes the mesh
    // material's diffuse colour, as it is with `materialColour`, else per
    // channel clamp(diffuse + global/2 + directional/2 - 128, 0, 255) for
    // B, G, R (alpha kept).
    static void bindVertexShaderToMeshes(engine::SceneNode* node, VertexShaderRef* shader,
                                         std::array<std::uint8_t, 4>& colour, bool materialColour);

    std::int32_t resourceType() const { return m_resourceType; }
    bool targetIsMech() const { return m_targetIsMech; }
    std::int32_t armorLocation() const { return m_armorLocation; }
    std::int32_t minHeating() const { return m_minHeating; }
    std::int32_t maxHeating() const { return m_maxHeating; }
    bool listening() const { return m_listening; }
    bool bindPending() const { return m_bindPending; }
    bool wasInRange() const { return m_wasInRange; }
    engine::SceneNode* boundNode() const { return m_node; }

    // The distance ShouldRun culls at (0x44160000).
    static constexpr float kCullRadius = 600.0f;

protected:
    // OpenMA: the common body of the respond classes' slot 21 (MA 0x00143070,
    // 0x00143980, 0x00144a20, 0x001456b0): `label` (each class's static
    // string) becomes `prefix` followed by the respond state's name (None,
    // Activate, Deactivate; nothing for another state); its characters are
    // returned.
    static const char* respondLabel(std::string& label, const char* prefix, std::int32_t state);
    // OpenMA: the effect-file check of MA 0x00121170 and MA 0x00142f40: a
    // named file must exist (File::Exists through the file manager
    // singleton, which the vfs foundation does not have yet: without it
    // the check passes).
    static bool effectFileExists(const std::string& file, std::string& error);

    // The embedded scene-node observer (+0xc4, vtable 0x003039ec).
    class NodeListener final : public engine::SceneObserver {
    public:
        explicit NodeListener(MAModSubObject& owner) : m_owner(owner) {}
        // slot 1 MA 0x00122970 MAModSubObject::NodeListener::OnEvent: on
        // event 2 (the node is destroyed) the modifier forgets the node,
        // stops listening and is disabled. True.
        bool notify(engine::Subject* subject, std::int32_t event) override;

    private:
        MAModSubObject& m_owner;
    };

    NodeListener m_listener{*this};    // +0xc4
    std::int32_t m_resourceType = 0;   // +0xc8
    bool m_targetIsMech = false;       // +0xcc
    std::int32_t m_armorLocation = -1; // +0xd0 (computed, never read)
    std::int32_t m_minHeating = 0;     // +0xd4
    std::int32_t m_maxHeating = 100;   // +0xd8 (never read: ShouldRun uses MaxDamagePercent)
    bool m_listening = false;          // +0xdc
    bool m_bindPending = true;         // +0xdd
    bool m_wasInRange = false;         // +0xde
};

} // namespace ma::game
