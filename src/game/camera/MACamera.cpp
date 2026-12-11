#include "game/camera/MACamera.h"

#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/CameraController.h"
#include "engine/scene/SceneMgr.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraActiveMsg.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/gui/ComponentColor.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "game/world/sky/MASky.h"
#include "game/world/sky/MASky2.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The game's clock in seconds (0x00364610) and the frame time (0x00364600).
double gameTime() {
    return engine::gameTimer().gameTime();
}

engine::MoeMsgReceiver* receiverOf(MoeEntity* entity) {
    return entity != nullptr ? static_cast<engine::MoeMsgReceiver*>(entity) : nullptr;
}

// A new overlay of the render camera: enabled, the colour and the rectangle
// (fractions of the view), inserted at the front of the node's controllers.
engine::CameraController* makeOverlay(MACameraNode* node, const float* argb, const float* rect) {
    auto* overlay = new engine::CameraController(); // MA 0x0005b150 (operator new 0x40)
    overlay->addRef();                              // slot 2
    overlay->setEnabled(true);                      // MA 0x0005b130
    overlay->setColor(argb);                        // MA 0x0005b0a0
    overlay->setRect(rect);                         // MA 0x0005b100
    if (node != nullptr)                    // OpenMA: the fade overlay without a node (no render camera)
        node->insertController(overlay, 0); // MA 0x00056bf0
    return overlay;
}

// The overlay taken off the render camera and released.
void dropOverlay(MACameraNode* node, engine::CameraController*& overlay) {
    if (overlay == nullptr)
        return;
    node->removeController(overlay); // MA 0x00056910
    overlay->release();              // slot 3
    overlay = nullptr;
}

} // namespace

MACamera* asMACamera(MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(classId("MACamera")) ? static_cast<MACamera*>(entity)
                                                                      : nullptr;
}

const MACamera* asMACamera(const MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(classId("MACamera")) ? static_cast<const MACamera*>(entity)
                                                                      : nullptr;
}

// MA 0x001409f0 MACamera::MACamera
MACamera::MACamera() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00140be0 MACamera::Create
std::unique_ptr<MoeEntity> MACamera::create() {
    return std::make_unique<MACamera>();
}

// MA 0x00140b70 MACamera::~MACamera, MA 0x00140c90 (scalar deleting), MA
// 0x001409a0 MACamera::DestroyList (the list +0x128). OpenMA: a camera
// destroyed without OnRemove (a test, a library torn down without its
// entities' OnRemove) leaves the manager and its render camera forgets it,
// so that neither keeps a dangling pointer.
MACamera::~MACamera() {
    if (CameraManager* manager = CameraManager::instance())
        manager->removeCamera(this);
    if (m_node != nullptr) {
        m_node->setOwnerCamera(nullptr);
        m_node->setOwner(nullptr);
    }
    forgetRenderNode();
}

// OpenMA
void MACamera::forgetRenderNode() {
    for (engine::CameraController** overlay : {&m_topBar, &m_bottomBar, &m_fadeOverlay}) {
        if (*overlay != nullptr) {
            (*overlay)->release(); // the camera's own reference (the node released its own)
            *overlay = nullptr;
        }
    }
    m_node = nullptr;
}

// MA 0x0013f050 MACamera::GetClassInfo
const moe::ClassInfo* MACamera::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACamera");
    return info;
}

// MA 0x001416f0 MACamera::Validate
bool MACamera::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (m_parent == nullptr) {
        error = "MACamera must have a parent";
        return false;
    }
    if (m_parent->isKindOf(classId("MAEntity")))
        return true;
    error = "MACamera parent must be an MAEntity class";
    return false;
}

// MA 0x0013f060 MACamera::IsValidParent, MA 0x000e2320 (its copy)
bool MACamera::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (!parent->isKindOf(classId("MAEntity")) && !parent->isKindOf(classId("MAActionCamera")))
        return false;
    return true; // MA 0x00070d30
}

// MA 0x0013f3d0
const char* MACamera::typeName() const {
    return "Game Camera";
}

// MA 0x001408d0 MACamera::Update, MA 0x000e24c0 (its copy)
void MACamera::update(std::uint32_t dtMs) {
    if (m_startPending && gameTime() > m_startTime) {
        m_startPending = false;
        startSequence(m_slot, m_sequence, m_sequenceIndex); // slot 26
    }
    if (m_sequenceRunning && m_duration != 0.0f) {
        if (m_fadeOut > 0.0f && m_fadeOverlay != nullptr)
            m_fadeOutActive = true;
        if (static_cast<X87>(m_startTime) + m_duration < gameTime())
            nextInSequence(); // slot 28
    }
    if (m_viewEnabled) {
        updateFadeIn();
        updateFadeOut();
    }
    MAEntity::update(dtMs); // MA 0x00103310
}

// MA 0x00140120 MACamera::Activate
bool MACamera::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    CameraManager& manager = CameraManager::get();
    // The sky: the first exact MASky of the library's tree, else MASky2.
    m_skyUid = 0;
    if (m_library != nullptr && m_library->root() != nullptr) {
        MoeEntity* sky = m_library->findFirstOfClass(*m_library->root(), classId("MASky")); // MA 0x0006bdc0
        if (sky == nullptr)
            sky = m_library->findFirstOfClass(*m_library->root(), classId("MASky2"));
        m_skyUid = sky != nullptr ? sky->uid() : 0;
    }
    createRenderCamera();
    updateView(0);                // slot 24
    manager.registerCamera(this); // MA 0x000dd500
    findEnvironment();
    if (m_fadeIn != 0.0f || m_fadeOut != 0.0f) {
        const float whole[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        m_fadeOverlay = makeOverlay(m_node, m_transitionColor, whole);
    }
    if (m_topBar == nullptr && m_bottomBar == nullptr && m_node != nullptr && m_letterBoxed) {
        const float black[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        const float top[4] = {0.0f, 0.0f, 1.0f, kLetterboxHeight};
        m_topBar = makeOverlay(m_node, black, top);
        const float bottom[4] = {0.0f, kLetterboxBottomTop, 1.0f, kLetterboxHeight};
        m_bottomBar = makeOverlay(m_node, black, bottom);
    }
    return true;
}

// MA 0x00140460 MACamera::OnRemove, MA 0x000e22f0 (its copy)
void MACamera::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20
    if (m_node == nullptr)
        return;
    CameraManager::get().unregisterCamera(this); // MA 0x000dd1d0
    (void)World::get().sceneMgr();               // MA 0x0002fba0, the answer dropped
    dropOverlay(m_node, m_topBar);
    dropOverlay(m_node, m_bottomBar);
    dropOverlay(m_node, m_fadeOverlay);
    engine::gameTimer().setTimeScale(1.0); // MA 0x0001f180
    m_node->setOwnerCamera(nullptr);       // OpenMA: the node goes with its tree
    m_node->destroyTree();                 // slot 4
    m_node = nullptr;
}

// MA 0x0013f3e0 (named MACamera::CopyFrom). The original asks
// IsKindOf(MACamera) of the source and ignores the answer. OpenMA: the
// fields are copied only from an MACamera.
void MACamera::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACamera"))) {
        const auto& s = static_cast<const MACamera&>(src);
        if (!keepIdentity) {
            m_position = s.m_position;
            m_defaultCamera = s.m_defaultCamera;
            m_duration = s.m_duration;
        }
        m_nearPlane = s.m_nearPlane;
        m_farPlane = s.m_farPlane;
        m_fov = s.m_fov;
        m_maxRotationRate = s.m_maxRotationRate;
        m_minRotationRate = s.m_minRotationRate;
        m_rotationRateMultiplier = s.m_rotationRateMultiplier;
        m_outerDeadband = s.m_outerDeadband;
        m_innerDeadband = s.m_innerDeadband;
        m_slowMoScale = s.m_slowMoScale;
        m_fadeIn = s.m_fadeIn;
        m_fadeOut = s.m_fadeOut;
        for (int i = 0; i < 4; ++i)
            m_transitionColor[i] = s.m_transitionColor[i];
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x0013f370 MACamera::UpdateViewIfActive
bool MACamera::syncModelToBody(std::uint32_t dtMs) {
    if (m_viewEnabled)
        updateView(dtMs); // slot 24
    return true;
}

// MA 0x0013fc80 MACamera::GetFollowTarget
MoeEntity* MACamera::followTarget() {
    MoeEntity* parent = m_parent;
    if (parent == nullptr || parent->isKindOf(classId("MATerrain")))
        return nullptr;
    if (parent->isKindOf(classId("MAPlayer"))) {
        const MAPlayer* player = asMAPlayer(parent);
        const std::uint32_t uid = player != nullptr ? player->vehicleUid() : 0;  // MA 0x000d2840
        return m_library != nullptr ? m_library->findByUid(uid, true) : nullptr; // MA 0x0006bf50
    }
    return parent;
}

// MA 0x001405c0 MACamera::StartSequence
void MACamera::startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list, std::int32_t index) {
    CameraManager& manager = CameraManager::get();
    m_slot = slot;
    manager.activateCamera(this, slot); // MA 0x000dd200
    m_startTime = static_cast<float>(gameTime());
    m_sequenceRunning = true;
    m_sequence = list;
    m_sequenceIndex = index;
    engine::gameTimer().setTimeScale(static_cast<double>(m_slowMoScale)); // MA 0x0001f180
    updateView(0);                                                        // slot 24
}

// MA 0x0013fff0 (no Ghidra function; read with tools/re/carve.py)
void MACamera::startSequenceDelayed(float delay, std::int32_t slot, const std::vector<std::uint32_t>* list,
                                    std::int32_t index) {
    if (delay < kImmediateStart) {
        startSequence(slot, list, index); // slot 26
        return;
    }
    m_slot = slot;
    m_startTime = static_cast<float>(gameTime() + delay);
    m_startPending = true;
    m_sequence = list;
    m_sequenceIndex = index;
}

// MA 0x00140630 MACamera::NextInSequence, MA 0x000e0780 (its copy)
void MACamera::nextInSequence() {
    CameraManager& manager = CameraManager::get();
    m_sequenceRunning = false;
    if (m_sequence != nullptr) {
        ++m_sequenceIndex;
        if (m_sequenceIndex < static_cast<std::int32_t>(m_sequence->size())) {
            const std::uint32_t uid = (*m_sequence)[static_cast<std::size_t>(m_sequenceIndex)];
            MoeEntity* next = m_library != nullptr ? m_library->findByUid(uid, true) : nullptr;
            if (MACamera* camera = asMACamera(next)) {
                camera->startSequence(m_slot, m_sequence, m_sequenceIndex); // slot 26
                return;
            }
        }
    }
    engine::gameTimer().setTimeScale(1.0);
    manager.endSequence(m_slot); // MA 0x000dd8b0
}

// MA 0x00140530 MACamera::OnViewBegin
void MACamera::onViewBegin() {
    MoeEntity* sky = m_library != nullptr ? m_library->findByUid(m_skyUid, true) : nullptr;
    if (sky != nullptr) {
        if (sky->isExactly(classId("MASky")))
            static_cast<MASky*>(sky)->updateSkyTransform(); // MA 0x0012dd90
        else if (sky->isExactly(classId("MASky2")))
            static_cast<MASky2*>(sky)->updateSkyTransform(); // MA 0x0011ade0
    }
    drawOwnerHUDMarkers(true);
    MoeEntity* environment = m_library != nullptr ? m_library->findByUid(m_environmentUid, true) : nullptr;
    if (environment != nullptr)
        static_cast<MAEnvironment*>(environment)
            ->attachPrecipitationToCamera(this->renderNode()); // MA 0x000d6280
}

// MA 0x001405b0 MACamera::OnViewEnd
void MACamera::onViewEnd() {
    drawOwnerHUDMarkers(false);
}

// MA 0x00140cb0 MACamera::SaveProperties
bool MACamera::saveProperties(moe::PropertyBag& bag) {
    bag.set("DefaultActive", Variant::makeInt32(m_defaultCamera ? 1 : 0));
    bag.set("CameraNearPlane", Variant::makeFloat(m_nearPlane));
    bag.set("CameraFarPlane", Variant::makeFloat(m_farPlane));
    bag.set("CameraFOV", Variant::makeFloat(m_fov));
    bag.set("CameraPosition", Variant::makeVec3(m_position));
    bag.set("MaxRotationRate", Variant::makeFloat(m_maxRotationRate));
    bag.set("MinRotationRate", Variant::makeFloat(m_minRotationRate));
    bag.set("RotationRateMultiplier", Variant::makeFloat(m_rotationRateMultiplier));
    bag.set("RotationDeadband", Variant::makeFloat(m_outerDeadband));
    bag.set("RotationDeadbandInner", Variant::makeFloat(m_innerDeadband));
    bag.set("Duration", Variant::makeFloat(m_duration));
    bag.set("LetterBoxed", Variant::makeBool(m_letterBoxed));
    bag.set("FadeInTimer", Variant::makeFloat(m_fadeIn));
    bag.set("FadeOutTimer", Variant::makeFloat(m_fadeOut));
    bag.set("SlowMoScale", Variant::makeFloat(m_slowMoScale));
    // The colour packed inline as ColorF::ToPackedARGB (MA 0x000d4ef0) does.
    ColorF colour;
    for (int i = 0; i < 4; ++i)
        colour.v[i] = m_transitionColor[i];
    bag.set("TransitionFilterColor", Variant::makeUInt32(colour.toPacked()));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00141780 MACamera::LoadProperties: AsFloat's x87 result stored as a
// float.
bool MACamera::loadProperties(const moe::PropertyBag& bag) {
    m_defaultCamera = bag.get("DefaultActive", Variant::makeInt32(m_defaultCamera ? 1 : 0)).asInt32() != 0;
    m_nearPlane = bag.get("CameraNearPlane", Variant::makeFloat(m_nearPlane)).asFloat();
    m_farPlane = bag.get("CameraFarPlane", Variant::makeFloat(m_farPlane)).asFloat();
    m_fov = bag.get("CameraFOV", Variant::makeFloat(m_fov)).asFloat();
    m_position = bag.get("CameraPosition", Variant::makeVec3(m_position)).asVec3();
    m_maxRotationRate = bag.get("MaxRotationRate", Variant::makeFloat(m_maxRotationRate)).asFloat();
    m_minRotationRate = bag.get("MinRotationRate", Variant::makeFloat(m_minRotationRate)).asFloat();
    m_rotationRateMultiplier =
        bag.get("RotationRateMultiplier", Variant::makeFloat(m_rotationRateMultiplier)).asFloat();
    m_outerDeadband = bag.get("RotationDeadband", Variant::makeFloat(m_outerDeadband)).asFloat();
    m_innerDeadband = bag.get("RotationDeadbandInner", Variant::makeFloat(m_innerDeadband)).asFloat();
    m_duration = bag.get("Duration", Variant::makeFloat(m_duration)).asFloat();
    m_letterBoxed = bag.get("LetterBoxed", Variant::makeBool(m_letterBoxed)).asBool();
    m_fadeIn = bag.get("FadeInTimer", Variant::makeFloat(m_fadeIn)).asFloat();
    m_fadeOut = bag.get("FadeOutTimer", Variant::makeFloat(m_fadeOut)).asFloat();
    m_slowMoScale = bag.get("SlowMoScale", Variant::makeFloat(m_slowMoScale)).asFloat();
    ColorF current;
    for (int i = 0; i < 4; ++i)
        current.v[i] = m_transitionColor[i];
    const std::uint32_t packed =
        bag.get("TransitionFilterColor", Variant::makeUInt32(current.toPacked())).asUInt32();
    const ColorF loaded = ColorF::fromPacked(packed); // MA 0x0008c8c0
    for (int i = 0; i < 4; ++i)
        m_transitionColor[i] = loaded.v[i];
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x0013f390 MACamera::GetTargetPosition
bool MACamera::targetPosition(Vec3* out) {
    MoeEntity* target = followTarget(); // slot 25
    if (target == nullptr || !target->isKindOf(classId("MACorporal")))
        return false;
    *out = static_cast<MACorporal*>(target)->position(); // MA 0x000e7700
    return true;
}

// MA 0x0013f4f0 MACamera::GetBlockerAlpha
X87 MACamera::blockerAlpha() {
    return kBlockerAlpha;
}

// MA 0x0013fac0 MACamera::EnableView
void MACamera::enableView() {
    if (m_viewEnabled)
        return;
    (void)CameraManager::get(); // MA 0x00011820 (its no-op hook MA 0x00011b30 called with this camera)
    if (m_node != nullptr)      // OpenMA: a camera that was never activated has no render camera
        m_node->setActive(true);
    m_viewEnabled = true;
    m_startTime = static_cast<float>(gameTime());
    World::get().setHudVisible(!m_letterBoxed);                    // MA 0x000c7390
    MACameraActiveMsg msg(receiverOf(m_parent), receiverOf(this)); // MA 0x00192610
    msg.active = true;
    msg.post(); // MA 0x001926a0
    if (m_fadeIn > 0.0f && m_fadeOverlay != nullptr) {
        m_fadeInActive = true;
        const float* c = m_fadeOverlay->color();
        const float argb[4] = {1.0f, c[1], c[2], c[3]};
        m_fadeOverlay->setColor(argb); // MA 0x0005b0a0
    }
}

// MA 0x0013fbe0 MACamera::DisableView
void MACamera::disableView() {
    if (!m_viewEnabled)
        return;
    (void)CameraManager::get(); // MA 0x00011820 (its no-op hook MA 0x00011b30)
    if (m_node != nullptr)
        m_node->setActive(false);
    m_viewEnabled = false;
    // OpenMA: a camera without a parent posts nothing (the original reads
    // the flags of none).
    if (m_parent == nullptr || (m_parent->flags() & engine::moe_flag::PendingDelete) != 0)
        return;
    MACameraActiveMsg msg(receiverOf(m_parent), receiverOf(this));
    msg.active = false;
    msg.post();
}

// MA 0x0013fcd0 MACamera::RotateToward: each FSTP of the original rounds
// where marked.
X87 MACamera::rotateToward(float current, float target) const {
    const float from = static_cast<float>(math::wrapDegrees360(current)); // FSTP
    const X87 to = math::wrapDegrees360(target);                          // FST: kept unrounded below
    const float toStored = static_cast<float>(to);
    const float diff = static_cast<float>(math::wrapDegrees180(static_cast<float>(to - from)));
    const X87 size = math::abs(diff);
    X87 rate = size * m_rotationRateMultiplier * size;
    if (rate < m_minRotationRate)
        rate = m_minRotationRate;
    if (rate > m_maxRotationRate)
        rate = m_maxRotationRate;
    const float step = static_cast<float>(engine::gameTimer().frameDt() * rate);
    if (size <= step)
        return toStored;
    const float next = diff < 0.0f ? static_cast<float>(static_cast<X87>(from) - step)
                                   : static_cast<float>(static_cast<X87>(step) + from);
    return math::wrapDegrees360(next);
}

// MA 0x0013fdb0 MACamera::CreateRenderCamera
void MACamera::createRenderCamera() {
    World& world = World::get();
    engine::SceneMgr* scene = world.sceneMgr();         // MA 0x0002fba0
    engine::mgD3DRenderer* renderer = world.renderer(); // MA 0x000c6eb0
    auto* node = new MACameraNode(renderer);            // MA 0x00192790 (0x190 bytes, "SceneMgr\SceneNode")
    m_node = node;
    if (scene != nullptr)                          // OpenMA: no scene manager (tests)
        scene->addToScene(node, 0, true);          // MA 0x0004b670
    node->setOwner(static_cast<MoeEntity*>(this)); // MA 0x0004c160
    node->setActive(false);
    if (node->camera() != nullptr)                            // OpenMA: no renderer camera (tests)
        node->setLens(m_nearPlane, m_farPlane, m_fov, false); // MA 0x00056750
    node->setOwnerCamera(this);
}

// MA 0x0013fed0 MACamera::FindEnvironmentUID
std::uint32_t MACamera::findEnvironment() {
    if (m_library != nullptr && m_library->root() != nullptr) {
        for (MoeEntity* c = m_library->root()->child(); c != nullptr; c = c->sibling()) {
            if (c->isKindOf(classId("MAEnvironment"))) {
                m_environmentUid = c->uid();
                break;
            }
        }
    }
    return m_environmentUid;
}

// MA 0x0013ff30 MACamera::DrawOwnerHUDMarkers
void MACamera::drawOwnerHUDMarkers(bool on) {
    MoeEntity* target = followTarget(); // slot 25
    if (target == nullptr || !target->isKindOf(classId("MACorporal")) || m_library == nullptr)
        return;
    const auto count = static_cast<std::int32_t>(PlayerList::players().size());
    for (std::int32_t i = 0; i < count; ++i) {
        MAPlayer* player = asMAPlayer(m_library->findByUid(PlayerList::playerUid(i), true)); // MA 0x000d2740
        if (player == nullptr || !player->isLocal())
            continue;
        MoeEntity* vehicle = m_library->findByUid(player->vehicleUid(), true);
        if (target != vehicle)
            continue;
        if (vehicle == nullptr)
            return;
        const MAEntity* unit = asMAEntity(vehicle);
        if (unit != nullptr && unit->hitPoints() < 1 && on)
            return;
        player->drawHUDMarkers(on ? 1u : 0u); // MA 0x000d24c0
        return;
    }
}

// MA 0x00140050 MACamera::StartFadeIn
void MACamera::startFadeIn() {
    if (!(m_fadeIn > 0.0f) || m_fadeOverlay == nullptr)
        return;
    m_fadeInEnd = static_cast<float>(gameTime() + m_fadeIn);
    const float* c = m_fadeOverlay->color();
    const float argb[4] = {1.0f, c[1], c[2], c[3]};
    m_fadeOverlay->setColor(argb);
}

// MA 0x001400c0 MACamera::ArmFadeOut
void MACamera::armFadeOut() {
    if (!(m_fadeOut > 0.0f))
        return;
    const float now = static_cast<float>(gameTime());
    if (!(m_fadeOutEnd < now))
        return;
    const X87 left = (static_cast<X87>(m_startTime) + m_duration) - now;
    if (left <= m_fadeOut)
        m_fadeOutEnd = static_cast<float>(static_cast<X87>(now) + m_fadeOut);
}

// MA 0x001406e0 MACamera::UpdateFadeIn
void MACamera::updateFadeIn() {
    if (!m_fadeInActive || m_fadeOverlay == nullptr)
        return;
    if (m_fadeInEnd == 0.0f) {
        startFadeIn();
        return;
    }
    const float* c = m_fadeOverlay->color();
    float argb[4] = {c[0], c[1], c[2], c[3]};
    const X87 now = gameTime();
    if (now < m_fadeInEnd) {
        X87 alpha = (m_fadeInEnd - now) / m_fadeIn;
        if (alpha < 0.0) {
            argb[0] = 0.0f;
            m_fadeOverlay->setColor(argb);
            return;
        }
        if (alpha > 1.0)
            alpha = 1.0;
        argb[0] = static_cast<float>(alpha);
        m_fadeOverlay->setColor(argb);
        return;
    }
    if (argb[0] > 0.0f) {
        argb[0] = 0.0f;
        m_fadeInActive = false;
        m_fadeInEnd = 0.0f;
    }
    m_fadeOverlay->setColor(argb);
}

// MA 0x001407f0 MACamera::UpdateFadeOut
void MACamera::updateFadeOut() {
    if (!m_fadeOutActive || m_fadeOverlay == nullptr)
        return;
    if (m_fadeOutEnd == 0.0f) {
        armFadeOut();
        return;
    }
    const X87 now = gameTime();
    if (now < m_fadeOutEnd) {
        X87 alpha = 1.0 - (m_fadeOutEnd - now) / m_fadeOut;
        if (alpha < 0.0)
            alpha = 0.0;
        else if (alpha > 1.0)
            alpha = 1.0;
        const float* c = m_fadeOverlay->color();
        const float argb[4] = {static_cast<float>(alpha), c[1], c[2], c[3]};
        m_fadeOverlay->setColor(argb);
        return;
    }
    m_fadeOutActive = false;
    m_fadeOutEnd = 0.0f;
}

} // namespace ma::game
