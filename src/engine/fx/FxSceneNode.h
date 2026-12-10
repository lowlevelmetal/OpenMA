#pragma once

// The effect's scene node, mgFX::SceneNode (vtable 0x31fbe0, 47 slots, 0x1a0
// bytes, scene-node type 9; the Subject at +0x14, the render item at +0x160
// (vtable 0x31fbb0), the sequencer listener at +0x164 (vtable 0x31fbac);
// constructors MA 0x0020ea10 and MA 0x0020eab0; local/re/maps/fx.md 5).
// It owns one mgFX sequencer (unit E11), whose emitters keep their
// particles in world space: the node feeds the sequencer its world position
// and transform after every transform update (and fires event 1), and draws
// it with an identity world matrix.
//
// Removing the node from the scene (slot 4) does not delete it at once: it
// stops the effect (event 2), moves under a plain placeholder node at its
// world position, and lets the mgFX manager delete the placeholder (and with
// it this node) once the particles are gone; a node marked stopped is
// deleted at once.
//
// The prototype of an effect is loaded once (load) and cached by the game's
// ResourceCache (unit G27); each instance is a clone (slot 8), which clones
// the sequencer.

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine {
class mgD3DRenderer;
class SceneMgr;
} // namespace ma::engine

namespace ma::engine::mgfx {

class Manager;
class Sequencer;

// The sequencer's listener (vtable 0x31fba8, one pure slot): the events the
// sequencer fires (unit E11's Sequencer::TriggerEvent calls it with the
// event id and three zeros).
class SequencerListener {
public:
    SequencerListener() = default;
    SequencerListener(const SequencerListener&) = delete;
    SequencerListener& operator=(const SequencerListener&) = delete;

    // slot 0
    virtual void onSequencerEvent(std::int32_t id, std::int32_t a, std::int32_t b, std::int32_t c) = 0;

protected:
    ~SequencerListener() = default;
};

class SceneNode final : public engine::SceneNode, public RenderItem, public SequencerListener {
public:
    // MA 0x0020ea10 mgFX::SceneNode::SceneNode(renderer, scene, manager)
    // and MA 0x0020e530 (named Init): type 9, not stopped, not collidable,
    // a bounding sphere of radius 5 at the origin.
    SceneNode(mgD3DRenderer* renderer, SceneMgr* scene, Manager* manager);
    // MA 0x0020eab0 (named SceneNodeDefault): as above with no renderer,
    // scene or manager (a clone's start; CopyFrom gives them).
    SceneNode();
    // slot 0 MA 0x0020e9f0 (scalar deleting; the Subject's and the render
    // item's slot 0, MA 0x0020e790 and 0x0020e7a0, are its thunks), MA
    // 0x0020e700 mgFX::SceneNode::~SceneNode: the sequencer destroyed by the
    // manager.
    ~SceneNode() override;

    // The "mgFX\SceneNode" heap (0x5253f4) CreateInstance allocates from.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 4 MA 0x0020e7b0 (named OnRemove): see above.
    bool destroyTree() override;
    // slot 8 MA 0x0020eb60 (named CreateInstance): a new node (the default
    // constructor), copyFrom this.
    engine::SceneNode* clone() override;
    // slot 9 MA 0x0020e1e0 mgFX::SceneNode::CopyFrom: the base's copy, the
    // effect's fields, a new sequencer cloned from the other's (owned by
    // this, added to the manager). Unlike load, the clone does not listen to
    // its sequencer. Returns true.
    bool copyFrom(const engine::SceneNode& other) override;
    // slot 10 MA 0x0020e410 (an /OPT:ICF body shared with Object3D and
    // others): interface 1 is the render item.
    bool getInterface(std::int32_t id, void** out) override;
    // slot 35 MA 0x0020e910 (named UpdateWorldTransform): the base's, then
    // the world position into the input slots 0-2 and the sequencer, the
    // world transform into the sequencer, and event 1.
    bool computeWorldMatrix() override;
    // slot 36 MA 0x0020e520: a jump to SceneNode::UpdateBounds (the base's
    // slot is kept).

    // --- the render item (+0x160) ---------------------------------------------------
    // slot 1 MA 0x0020ec10 (named Render): unless the active camera is
    // orthographic, the world matrix identity and the sequencer drawn.
    bool render() override;
    // slots 2-6: /OPT:ICF `return true` bodies (MA 0x002134c0, 0x00203230,
    // 0x00071750, 0x00011690, 0x00011690): nothing to prepare, no shadows,
    // transparent.
    bool prepare(const Frustum& frustum, const Vec3& eye) override {
        (void)frustum;
        (void)eye;
        return true;
    }
    bool renderProjectedShadow(const Mat44& projection) override {
        (void)projection;
        return true;
    }
    bool isTransparent() override { return true; }

    // --- the sequencer listener (+0x164) ----------------------------------------------
    // MA 0x0020e320 mgFX::SceneNode::OnSequencerEvent: event 2 marks the node
    // stopped.
    void onSequencerEvent(std::int32_t id, std::int32_t a, std::int32_t b, std::int32_t c) override;

    // --- non-virtual -------------------------------------------------------------------
    // MA 0x0020e660 mgFX::SceneNode::Load(path, start): the sequencer of the
    // .cfx file from the manager (false when that fails), listened to, owned
    // by this node and held by its parent, started when asked, with no
    // drift.
    bool loadEffect(const char* path, bool start);
    // MA 0x0020e340 mgFX::SceneNode::Start
    void start();
    // MA 0x0020e330 mgFX::SceneNode::TriggerEvent
    void triggerEvent(std::int32_t id);
    // MA 0x0020e350 / 0x0020e3a0 Set/GetEmitterVelocity: parameters
    // 0x11-0x13 of emitter `index`.
    void setEmitterVelocity(const Vec3& velocity, std::int32_t index);
    void getEmitterVelocity(Vec3* velocity, std::int32_t index);
    // MA 0x0020e3f0 mgFX::SceneNode::SetDriftVelocity
    void setDriftVelocity(const Vec3& velocity);
    // MA 0x0020e440 mgFX::SceneNode::SetEmissionRate: parameter 0 of every
    // emitter (0 stops emitting; the particles live on).
    void setEmissionRate(float rate);
    // MA 0x0020e4a0 mgFX::SceneNode::GetEmissionRate: the last emitter's (0
    // without one).
    X87 emissionRate();
    // MA 0x0020e500 mgFX::SceneNode::MarkStopped: removal deletes the node at
    // once.
    void markStopped() { m_stopped = true; }
    // MA 0x0020e510 mgFX::SceneNode::IsFinished: stopped and every emitter
    // empty (the sequencer's).
    bool isFinished();

    Sequencer* sequencer() const { return m_sequencer; }
    Manager* manager() const { return m_manager; }
    SceneMgr* scene() const { return m_scene; }
    mgD3DRenderer* renderer() const { return m_renderer; }
    bool stopped() const { return m_stopped; }
    float* slots() const { return m_slots; }
    // +0x190: the precipitation intensity MAModSubObjectEffect (unit G22)
    // stores beside the emitters' alpha override.
    void setRainIntensity(float intensity) { m_rainIntensity = intensity; }
    float rainIntensity() const { return m_rainIntensity; }

    // OpenMA: the node behind a scene node the game knows is an effect (the
    // original's cast).
    static SceneNode* from(engine::SceneNode* node) { return static_cast<SceneNode*>(node); }

private:
    // MA 0x0020e530 (named mgFX::SceneNode::Init)
    void init(mgD3DRenderer* renderer, SceneMgr* scene, Manager* manager);

    float* m_slots = nullptr;              // +0x168 (the sequencer's input slots)
    Sequencer* m_sequencer = nullptr;      // +0x16c
    Manager* m_manager = nullptr;          // +0x170
    SceneMgr* m_scene = nullptr;           // +0x174
    mgD3DRenderer* m_renderer = nullptr;   // +0x178
    std::uint32_t m_copied17c[4] = {};     // +0x17c (copied by CopyFrom; no reader in the unit)
    bool m_stopped = false;                // +0x18c
    float m_rainIntensity = 0.0f;          // +0x190
};

} // namespace ma::engine::mgfx
