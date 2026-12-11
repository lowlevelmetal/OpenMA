#include "game/subobj/MAModSubObjectLensFilter.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/scene/CameraController.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/gui/ComponentColor.h"
#include "game/subobj/G23Pending.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG23;
using engine::CameraController;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// A string property as the original copies it: up to its first NUL.
std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

// The node in the camera's frustum (the camera node's mgD3DCamera +0x168,
// slot 11; the node's slot 19 TestFrustum: 0 outside, 1 intersects, 2
// inside, so not 0 = in view). OpenMA: a node without a camera counts as
// outside.
bool inView(SceneNode& node, const engine::CameraNode* cameraNode) {
    if (cameraNode == nullptr || cameraNode->camera() == nullptr)
        return false;
    const engine::Frustum* frustum = cameraNode->camera()->frustum(); // slot 11 (+0x2c)
    return frustum != nullptr && node.testFrustum(*frustum) != 0;    // slot 19 (+0x4c)
}

} // namespace

// MA 0x0014d280 MAModSubObjectLensFilter::MAModSubObjectLensFilter
MAModSubObjectLensFilter::MAModSubObjectLensFilter() = default;

// MA 0x0014d410 MAModSubObjectLensFilter::Create
std::unique_ptr<MoeEntity> MAModSubObjectLensFilter::create() {
    return std::make_unique<MAModSubObjectLensFilter>();
}

// MA 0x0014d4c0 (scalar deleting), MA 0x0014d380 (the destructor), the
// listener's MA 0x0014d370. OpenMA: an editor overlay OnRemove did not
// release is released here.
MAModSubObjectLensFilter::~MAModSubObjectLensFilter() {
    if (m_editorOverlay)
        m_editorOverlay->release();
}

// MA 0x0014d9e0 (named maybe_MAModSubObjectLensFilter::Start)
bool MAModSubObjectLensFilter::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    createOverlays(); // MA 0x0014d590
    return true;
}

// MA 0x0014ce20 MAModSubObjectLensFilter::OnRemove
void MAModSubObjectLensFilter::onRemove() {
    MAModSubObject::onRemove();                            // MA 0x001226b0
    CameraManager* cameras = pending::CameraManager_Get(); // MA 0x00011820
    if (!MoeEntityLibrary::editorMode()) {
        if (!m_overlays.empty()) {
            for (const auto& [uid, overlay] : m_overlays) {
                MoeEntity* camera = nullptr;
                if (pending::CameraManager_findCameraByUid(cameras, uid, &camera)) { // MA 0x000dce70
                    if (engine::CameraNode* cameraNode = pending::MACamera_cameraNode(*camera)) // +0x9c
                        cameraNode->removeController(overlay);                        // MA 0x00056910
                }
            }
            m_overlays.clear();
        }
        return;
    }
    if (m_editorOverlay) {
        (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0 (dropped)
        for (SceneNode* cameraNode : m_editorCameras)
            static_cast<engine::CameraNode*>(cameraNode)->removeController(m_editorOverlay); // MA 0x00056910
        m_editorCameras.clear();
        m_editorOverlay->release(); // slot 3 (+0x0c)
        m_editorOverlay = nullptr;
    }
}

// MA 0x0014db10 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectLensFilter only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectLensFilter::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectLensFilter"))) {
        const auto& m = static_cast<const MAModSubObjectLensFilter&>(src);
        if (&m != this)
            m_texture = m.m_texture;
        m_colour = m.m_colour;
        m_startAlpha = m.m_startAlpha;
        m_endAlpha = m.m_endAlpha;
        m_deltaAlpha = m.m_deltaAlpha;
        m_curAlpha = m.m_curAlpha;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x0014cc60 MAModSubObjectLensFilter::GetClassInfo
const moe::ClassInfo* MAModSubObjectLensFilter::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectLensFilter");
    return info;
}

// MA 0x0014cd40 (unnamed)
const char* MAModSubObjectLensFilter::targetLabel() const {
    return "Lens Filter";
}

// MA 0x0014d360 (unnamed)
const char* MAModSubObjectLensFilter::helpText() const {
    return "A filter to display when this sub-object comes into view.";
}

// MA 0x0014d820 MAModSubObjectLensFilter::Update. The alpha is stored
// rounded and the colour takes the same value.
bool MAModSubObjectLensFilter::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (bound == nullptr || !MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    if (m_overlaysPending)
        createOverlays(); // MA 0x0014d590
    const auto show = [&](CameraController* overlay, bool visible) {
        if (overlay == nullptr) // OpenMA: the original calls through it
            return;
        if (visible) {
            m_curAlpha = static_cast<float>(X87(m_curAlpha) -
                                            engine::gameTimer().frameDt() * X87(m_deltaAlpha)); // 0x00364600
            const float argb[4] = {m_curAlpha, m_colour[1], m_colour[2], m_colour[3]};
            overlay->setColor(argb); // MA 0x0005b0a0
        }
        overlay->setEnabled(visible); // MA 0x0005b130
    };
    if (MoeEntityLibrary::editorMode()) {
        (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0 (dropped)
        for (SceneNode* cameraNode : m_editorCameras)
            show(m_editorOverlay, inView(*bound, static_cast<engine::CameraNode*>(cameraNode)));
        return true;
    }
    CameraManager* cameras = pending::CameraManager_Get(); // MA 0x00011820
    for (const auto& [uid, overlay] : m_overlays) {
        MoeEntity* camera = nullptr;
        if (!pending::CameraManager_findCameraByUid(cameras, uid, &camera)) // MA 0x000dce70
            continue;
        show(overlay, inView(*bound, pending::MACamera_cameraNode(*camera))); // +0x9c
    }
    return true;
}

// MA 0x0014dbc0 MAModSubObjectLensFilter::SaveProperties
bool MAModSubObjectLensFilter::saveProperties(moe::PropertyBag& bag) {
    bag.set("Texture", Variant::makeString(m_texture));
    // The colour packed inline as ColorF::ToPackedARGB does (MA 0x000d4ef0).
    bag.set("Color", Variant::makeUInt32(ColorF{{m_colour[0], m_colour[1], m_colour[2], m_colour[3]}}.toPacked()));
    bag.set("StartAlpha", Variant::makeFloat(m_startAlpha));
    bag.set("EndAlpha", Variant::makeFloat(m_endAlpha));
    bag.set("DeltaAlpha", Variant::makeFloat(m_deltaAlpha));
    bag.set("CurAlpha", Variant::makeFloat(m_curAlpha));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014dfc0 MAModSubObjectLensFilter::LoadProperties
bool MAModSubObjectLensFilter::loadProperties(const moe::PropertyBag& bag) {
    m_texture = cString(bag.get("Texture", Variant::makeString(m_texture)).asString());
    // The default is the colour packed inline (MA 0x000d4ef0's arithmetic);
    // the value is unpacked by MA 0x0008c8c0 ColorF::FromPackedRGBA.
    const std::uint32_t packed = ColorF{{m_colour[0], m_colour[1], m_colour[2], m_colour[3]}}.toPacked();
    const ColorF c = ColorF::fromPacked(bag.get("Color", Variant::makeUInt32(packed)).asUInt32());
    m_colour = {c.v[0], c.v[1], c.v[2], c.v[3]};
    m_startAlpha = bag.get("StartAlpha", Variant::makeFloat(m_startAlpha)).asFloat();
    m_endAlpha = bag.get("EndAlpha", Variant::makeFloat(m_endAlpha)).asFloat();
    m_deltaAlpha = bag.get("DeltaAlpha", Variant::makeFloat(m_deltaAlpha)).asFloat();
    m_curAlpha = bag.get("CurAlpha", Variant::makeFloat(m_curAlpha)).asFloat();
    return MAModSubObject::loadProperties(bag);
}

// MA 0x0014d590 MAModSubObjectLensFilter::CreateOverlays
void MAModSubObjectLensFilter::createOverlays() {
    CameraManager* cameras = pending::CameraManager_Get(); // MA 0x00011820
    const float argb[4] = {m_startAlpha, m_colour[1], m_colour[2], m_colour[3]};
    m_overlaysPending = false;
    engine::mgTexture* texture = nullptr;
    engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000cb000, MA 0x000c6eb0
    m_curAlpha = m_startAlpha;
    // The texture the renderer finds by name (slot 16), given to the overlay
    // (MA 0x0005b0d0) and released (slot 10). OpenMA: without a renderer
    // there is none.
    const auto applyTexture = [&](CameraController& overlay) {
        if (!m_texture.empty() && renderer != nullptr)
            renderer->findTexture(m_texture.c_str(), &texture);
        if (texture != nullptr) {
            overlay.setTexture(texture);
            texture->release();
        }
    };
    if (!MoeEntityLibrary::editorMode()) {
        if (cameras == nullptr) // OpenMA: the original creates the manager
            return;
        for (MoeEntity* camera : pending::CameraManager_cameras(cameras)) {
            if (!pending::MACamera_viewEnabled(*camera)) // +0xba
                continue;
            auto* overlay = new CameraController(); // 0x40 bytes
            overlay->setEnabled(false);             // MA 0x0005b130
            overlay->setColor(argb);                // MA 0x0005b0a0
            applyTexture(*overlay);
            if (engine::CameraNode* cameraNode = pending::MACamera_cameraNode(*camera)) // +0x9c
                cameraNode->insertController(overlay, 0);                               // MA 0x00056bf0
            m_overlays.emplace_back(camera->uid(), overlay);                            // +0x28
        }
        return;
    }
    m_editorOverlay = new CameraController(); // 0x40 bytes
    m_editorOverlay->addRef();                // slot 2 (+0x08)
    m_editorOverlay->setEnabled(false);
    m_editorOverlay->setColor(argb);
    applyTexture(*m_editorOverlay);
    if (engine::SceneMgr* scene = World::get().sceneMgr()) // MA 0x0002fba0
        collectCameraNodes(scene->root());                 // +0x30, MA 0x0014d4e0
    for (SceneNode* cameraNode : m_editorCameras)
        static_cast<engine::CameraNode*>(cameraNode)->insertController(m_editorOverlay, 0); // MA 0x00056bf0
}

// MA 0x0014d4e0 (unnamed)
void MAModSubObjectLensFilter::collectCameraNodes(SceneNode* node) {
    if (!node)
        return;
    void* camera = nullptr;
    if (node->getInterface(3, &camera)) // slot 10 (+0x28): 3 the camera
        m_editorCameras.push_back(node);
    engine::ChildIterator it{};
    node->childBegin(it, 1); // slot 17 (+0x44)
    while (SceneNode* child = node->childNext(it, 1)) // slot 18 (+0x48)
        collectCameraNodes(child);
}

} // namespace ma::game
