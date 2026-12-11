#include "game/subobj/MAModSubObjectCamShake.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/frontend/PlayerProfile.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// The game's input layer's Rumble::Start (MA 0x0001c7e0); the original's
// fourth argument (100, a ramp it ignores) has no parameter. OpenMA: without
// an input layer (tests) nothing rumbles.
void startRumble(std::int32_t port, int motor, float strength, std::uint32_t durationMs) {
    if (input::InputLayer* input = World::inputLayer())
        input->rumble().start(port, motor, strength, durationMs, false, engine::gameTimer().gameTimeMs());
}

// The node moved by three draws of RandFloatRange(-max, max) (MA 0x001f7110):
// the first is added to z, the second to y, the third to x, each sum rounded
// to float; then SetPosition (slot 12).
void shake(SceneNode& node, const Vec3& at, GameRandom& random, float max) {
    const float lo = static_cast<float>(-X87(max));
    const float z = static_cast<float>(random.randFloatRange(lo, max) + X87(at.z));
    const float y = static_cast<float>(random.randFloatRange(lo, max) + X87(at.y));
    const float x = static_cast<float>(random.randFloatRange(lo, max) + X87(at.x));
    node.setPosition(Vec3{x, y, z});
}

} // namespace

// MA 0x0014a0b0 MAModSubObjectCamShake::MAModSubObjectCamShake
MAModSubObjectCamShake::MAModSubObjectCamShake() = default;

// MA 0x0014a1e0 MAModSubObjectCamShake::Create
std::unique_ptr<MoeEntity> MAModSubObjectCamShake::create() {
    return std::make_unique<MAModSubObjectCamShake>();
}

// MA 0x0014a290 (scalar deleting), MA 0x0014a120
// MAModSubObjectCamShake::~MAModSubObjectCamShake, the listener's MA 0x0014a110
MAModSubObjectCamShake::~MAModSubObjectCamShake() = default;

// MA 0x00149b20 MAModSubObjectCamShake::GetTypeName
const char* MAModSubObjectCamShake::typeName() const {
    return "Camera Shake";
}

// MA 0x0014a370 MAModSubObjectCamShake::Reset
bool MAModSubObjectCamShake::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (MoeEntityLibrary::editorMode()) {
        // OpenMA: without the World's scene manager nothing is collected.
        if (engine::SceneMgr* scene = World::get().sceneMgr()) // MA 0x0002fba0
            collectCameraNodes(scene->root());                 // +0x30
    }
    return true;
}

// MA 0x00149b40 MAModSubObjectCamShake::CopyFrom. OpenMA: the offset is taken
// from a MAModSubObjectCamShake only (the original asks, ignores the answer
// and reads src's +0xf8 whatever src is).
void MAModSubObjectCamShake::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectCamShake")))
        m_maxPositionOffset = static_cast<const MAModSubObjectCamShake&>(src).m_maxPositionOffset;
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00149ab0 MAModSubObjectCamShake::GetClassInfo
const moe::ClassInfo* MAModSubObjectCamShake::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectCamShake");
    return info;
}

// MA 0x00149b20 MAModSubObjectCamShake::GetTypeName (slot 21 too)
const char* MAModSubObjectCamShake::targetLabel() const {
    return "Camera Shake";
}

// MA 0x00149b30 MAModSubObjectCamShake::GetHelpText
const char* MAModSubObjectCamShake::helpText() const {
    return "Shake the camera(s) (if any) that is looking at this object";
}

// MA 0x00149c50 MAModSubObjectCamShake::Update
bool MAModSubObjectCamShake::isActiveNow() {
    if (!node()) // slot 29
        return true;
    if (!MAModSubObject::isActiveNow()) { // MA 0x00122590
        if (m_active) {
            m_active = false;
            if (MoeEntityLibrary::editorMode())
                restoreNodes();
        }
        return true;
    }
    m_active = true;
    GameRandom& random = GameRandom::get(); // MA 0x000c74a0
    if (MoeEntityLibrary::editorMode()) {
        (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0 (dropped)
        for (const auto& [camera, at] : m_editorNodes)
            shake(*camera, at, random, m_maxPositionOffset);
        return true;
    }
    CameraManager* cameras = &CameraManager::get(); // MA 0x00011820
    if (!cameras)                                   // OpenMA: the original creates it
        return true;
    for (MACamera* camera : cameras->cameras()) {
        if (!camera->viewEnabled()) // +0xba
            continue;
        SceneNode* cameraNode = camera->renderNode(); // +0x9c
        if (!cameraNode)                              // OpenMA: a camera always has its node
            continue;
        shake(*cameraNode, cameraNode->position(), random, m_maxPositionOffset); // MA 0x0004c200
        // Each shaken camera rumbles every local player's pad again.
        const auto& players = PlayerList::players(); // 0x00387cf4..0x00387cf8
        for (std::int32_t i = 0; i < static_cast<std::int32_t>(players.size()); ++i) {
            MoeEntity* player = PlayerList::getPlayer(i, nullptr); // MA 0x000d2770
            if (!player_access::isLocal(player))                   // +0xc2
                continue;
            const std::int32_t port = player_access::port(player); // MA 0x000d2390
            bool vibration = profiles::slot(0).vibration();        // 0x0038637d
            if (player_access::localIndex(player) > 0)             // MA 0x000d2700
                vibration = profiles::slot(1).vibration();         // 0x00384b0d
            if (port > -1 && vibration) {
                startRumble(port, input::Rumble::kLeft, kLeftStrength, kLeftDurationMs);
                startRumble(port, input::Rumble::kRight, kRightStrength, kRightDurationMs);
            }
        }
    }
    return true;
}

// MA 0x0014a3b0 MAModSubObjectCamShake::SaveProperties
bool MAModSubObjectCamShake::saveProperties(moe::PropertyBag& bag) {
    bag.set("MaxPositionOffset", Variant::makeFloat(m_maxPositionOffset));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014a490 MAModSubObjectCamShake::LoadProperties
bool MAModSubObjectCamShake::loadProperties(const moe::PropertyBag& bag) {
    m_maxPositionOffset = bag.get("MaxPositionOffset", Variant::makeFloat(m_maxPositionOffset)).asFloat();
    return MAModSubObject::loadProperties(bag);
}

// MA 0x00149c10 MAModSubObjectCamShake::RestoreNodes
void MAModSubObjectCamShake::restoreNodes() {
    (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0 (dropped)
    for (const auto& [camera, at] : m_editorNodes)
        camera->setPosition(at); // slot 12 (+0x30)
}

// MA 0x0014a1a0 MAModSubObjectCamShake::AddNode (MA 0x00149f20, MA 0x0014a08f)
void MAModSubObjectCamShake::addNode(SceneNode* node, const Vec3& position) {
    m_editorNodes.emplace_back(node, position);
}

// MA 0x0014a2b0 (unnamed)
void MAModSubObjectCamShake::collectCameraNodes(SceneNode* node) {
    if (!node)
        return;
    void* camera = nullptr;
    if (node->getInterface(3, &camera))  // slot 10 (+0x28): 3 the camera
        addNode(node, node->position()); // MA 0x0004c200, copied
    engine::ChildIterator it{};
    node->childBegin(it, 1);                          // slot 17 (+0x44)
    while (SceneNode* child = node->childNext(it, 1)) // slot 18 (+0x48)
        collectCameraNodes(child);
}

} // namespace ma::game
