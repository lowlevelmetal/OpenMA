#pragma once

// MAModSubObjectCamShake (MoeClassInfo 0x0034cf24, 0x100 bytes, vtables
// 0x003089c8, 0x003089bc at +0x20, 0x003089b4 at +0x24, the node listener
// 0x003089ac at +0xc4; local/re/maps/subobj.md 5.7, fx.md 9.6): while its
// time window is open, every game frame each camera whose view is enabled
// has its node moved by a random offset of up to MaxPositionOffset on each
// axis, and the local players with vibration on get two rumbles (explosions,
// collapsing buildings, the dropship's landing).
//
// In the editor (MoeEntityLibrary::editorMode(), never set in retail) the
// cameras are the scene's camera nodes, collected at Reset with their
// positions, which are put back when the window closes.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <memory>
#include <utility>
#include <vector>

namespace ma::game {

class MAModSubObjectCamShake : public MAModSubObject {
public:
    // The rumbles each shaken camera starts for each player (Rumble::Start
    // strengths 0x3f000000 and 0x3f4ccccd, ramp 100 ms, durations 500 and
    // 1000 ms).
    static constexpr float kLeftStrength = 0.5f;
    static constexpr float kRightStrength = 0.8f;
    static constexpr std::uint32_t kLeftDurationMs = 500;
    static constexpr std::uint32_t kRightDurationMs = 1000;

    // MA 0x0014a0b0 MAModSubObjectCamShake::MAModSubObjectCamShake:
    // MAModSubObject's; the lists empty, offset 1, not active.
    MAModSubObjectCamShake();
    // MA 0x0014a1e0 MAModSubObjectCamShake::Create (0x100 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014a290 (scalar deleting), MA 0x0014a120
    // MAModSubObjectCamShake::~MAModSubObjectCamShake (both lists freed); the
    // listener's slot 0 MA 0x0014a110.
    ~MAModSubObjectCamShake() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00149b20 MAModSubObjectCamShake::GetTypeName:
    // "Camera Shake" (also slot 21).
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0014a370 MAModSubObjectCamShake::Reset: the
    // parent's; in the editor the scene's camera nodes are collected (MA
    // 0x0014a2b0) from the root of the World's scene.
    bool activate() override;
    // slot 10: MA 0x001440e0 (inherited). slot 11: MA 0x00011690 (true).
    // slot 14 (+0x38) MA 0x00149b40 MAModSubObjectCamShake::CopyFrom: the
    // offset (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00149ab0 MAModSubObjectCamShake::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00149b20: "Camera Shake".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00149b30 MAModSubObjectCamShake::GetHelpText.
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00149c50 MAModSubObjectCamShake::Update: with a
    // bound node; outside the time window the active flag is cleared (in
    // the editor the cameras are put back the first time); inside it the
    // flag is set and every enabled camera's node is moved to its position
    // plus three draws of RandFloatRange(-offset, offset) from the game RNG
    // (the first for z, then y, then x; each sum rounded to float), and
    // then, for each player of the list that is local, has a port and has
    // vibration on, Rumble::Start(port, 0, 0.5, 100, 500, 0) and
    // Rumble::Start(port, 1, 0.8, 100, 1000, 0). True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x0014a3b0 MAModSubObjectCamShake::SaveProperties
    // (MaxPositionOffset, float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014a490 MAModSubObjectCamShake::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00149c10 MAModSubObjectCamShake::RestoreNodes: each collected
    // camera node back at its collected position (slot 12). The World's scene
    // manager is read first and dropped.
    void restoreNodes();
    // MA 0x0014a1a0 MAModSubObjectCamShake::AddNode (with its vector growth
    // MA 0x00149f20 and its unwind handler MA 0x0014a08f): the node and its
    // position appended.
    void addNode(engine::SceneNode* node, const Vec3& position);
    // MA 0x0014a2b0 (unnamed; OpenMA: CollectCameraNodes): a node that is a
    // camera (slot 10, interface 3) is added with its position; then its
    // children (mode 1), recursively.
    void collectCameraNodes(engine::SceneNode* node);

    float maxPositionOffset() const { return m_maxPositionOffset; }
    bool active() const { return m_active; }
    const std::vector<std::pair<engine::SceneNode*, Vec3>>& editorNodes() const { return m_editorNodes; }

protected:
    // +0xe0: the editor's camera nodes and their positions (OpenMA: by value;
    // the original keeps a pointer to a copy it never frees).
    std::vector<std::pair<engine::SceneNode*, Vec3>> m_editorNodes;
    std::vector<std::uint32_t> m_unknownEc; // +0xec (a second list, freed by the destructor; no user found)
    float m_maxPositionOffset = 1.0f;       // +0xf8 (key MaxPositionOffset)
    bool m_active = false;                  // +0xfc
};

} // namespace ma::game
