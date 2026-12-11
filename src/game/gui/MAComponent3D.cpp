#include "game/gui/MAComponent3D.h"

#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace {

engine::ViewportRect viewportRect(const engine::GoGuiRect& r) {
    return {r.x, r.y, r.width, r.height};
}

} // namespace

// MA 0x000b2bd0 MAComponent3D::ctor
MAComponent3D::MAComponent3D() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b2c90 MAComponent3D::dtor, MA 0x000b2d60 MAComponent3D::ScalarDeletingDtor
MAComponent3D::~MAComponent3D() = default;

// MA 0x000b2d00 MAComponent3D::Create
std::unique_ptr<engine::RuntimeObj> MAComponent3D::create() {
    return std::make_unique<MAComponent3D>();
}

std::uint32_t MAComponent3D::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponent3D");
    return id;
}

// MA 0x000b2700 MAComponent3D::GetRuntimeClass
const moe::ClassInfo& MAComponent3D::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponent3D");
    return info;
}

// MA 0x000b3100 MAComponent3D::LoadProperties
bool MAComponent3D::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_modelName = bag.get("sModelName", Variant::makeString(m_modelName)).asString();
    m_cameraRotation = bag.get("CamRotation", Variant::makeVec3(m_cameraRotation)).asVec3();
    m_cameraDistance = bag.get("CamDist", Variant::makeFloat(m_cameraDistance)).asFloat();
    return MAComponent::loadProperties(bag);
}

// MA 0x000b32d0 MAComponent3D::WriteAttributes
bool MAComponent3D::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("sModelName", Variant::makeString(m_modelName));
    bag.set("CamRotation", Variant::makeVec3(m_cameraRotation));
    bag.set("CamDist", Variant::makeFloat(m_cameraDistance));
    return MAComponent::saveProperties(bag);
}

// MA 0x000b2830 MAComponent3D::Initialize
bool MAComponent3D::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    World& world = World::get(); // MA 0x000cb000
    // OpenMA: without the World's renderer (+0x28, MA 0x000c6eb0) no scene is
    // made (the original's scene manager calls through it).
    if (world.renderer() == nullptr)
        return false;
    m_scene = new engine::SceneMgr(world.renderer()); // MA 0x0004ba60
    m_scene->setEndsGameFrames(false);                // OpenMA (frame rate): updated in Render
    m_scene->setFileManager(world.fileManager());     // OpenMA: the original's FileManager singleton
    if (!m_scene->initWithDummySds())                 // MA 0x0004c060
        return false;
    m_scene->setFogEnable(false);      // MA 0x0004b760
    m_scene->setShadowsEnabled(false); // MA 0x0004b6f0
    if (!m_modelName.empty()) {
        // OpenMA: a World without its resource cache (+0x58) finds no model.
        ResourceCache* cache = world.resourceCache();
        m_model = cache != nullptr ? cache->instantiateNode(m_modelName) : nullptr; // MA 0x000fc7e0
        if (m_model == nullptr)
            return false;
        m_model->setPosition(Vec3(0.0f, 0.0f, 0.0f)); // slot 12
        Transform unturned;
        unturned.setEuler(0.0f, 0.0f, 0.0f);   // MA 0x001f56c0
        m_model->setRotation(unturned);        // slot 13
        m_scene->addToScene(m_model, 1, true); // MA 0x0004b670
    }
    engine::SceneNode* camera = nullptr;
    m_scene->createCamera(&camera); // MA 0x0004b640
    m_camera = static_cast<engine::CameraNode*>(camera);
    // OpenMA: a factory that made no camera (none fails) leaves it unset.
    if (m_camera == nullptr)
        return true;
    m_camera->setViewport(viewportRect(viewport()));          // MA 0x00056760
    m_camera->setLens(kNear, kFar, kFov, false);              // MA 0x00056750
    m_camera->setPosition(Vec3(0.0f, 0.0f, kInitialCameraZ)); // slot 12
    m_camera->lookAt(Vec3(0.0f, 0.0f, 0.0f));                 // MA 0x00056850
    m_camera->setVisible(true, 1);                            // MA 0x0004c180
    m_camera->setActive(true);                                // +0x16c
    m_scene->addToScene(m_camera, 1, true);                   // MA 0x0004b670
    return true;
}

// MA 0x000b2a20 MAComponent3D::Release
void MAComponent3D::release() {
    if (m_scene != nullptr) {
        if (m_model != nullptr) {
            m_model->destroyTree(); // slot 4
            m_model = nullptr;
        }
        if (m_camera != nullptr) {
            m_camera->destroyTree(); // slot 4
            m_camera = nullptr;
        }
        delete m_scene; // MA 0x0004bde0
        m_scene = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000b2a90 MAComponent3D::Render
bool MAComponent3D::render() {
    if (!MAComponent::render() || m_camera == nullptr || m_scene == nullptr)
        return false;
    m_camera->setViewport(viewportRect(viewport())); // MA 0x00056760
    if (m_model != nullptr) {
        m_camera->setPosition(Vec3(0.0f, 0.0f, -m_cameraDistance)); // FCHS, FSTP float; slot 12
        Transform turned;
        turned.setDirectionUp(m_cameraRotation, Vec3(0.0f, 1.0f, 0.0f)); // MA 0x001f56e0
        m_model->setRotation(turned);                                    // slot 13
    }
    // OpenMA: no clear without the World's renderer (the original calls through it).
    if (engine::mgD3DRenderer* renderer = World::get().renderer()) // MA 0x000cb000, MA 0x000c6eb0
        renderer->clear(kClearZ, 0, 1.0f, 0);                      // slot 21
    m_scene->update(0);                                            // MA 0x0004b6a0
    m_scene->render();                                             // MA 0x0004b840
    if (formShowsOutlines()) {
        const engine::GoGuiRect r = viewport();
        engine::Sprite2DMgr::get()->drawFrame(rectInts(r).data(), kFrameColour); // MA 0x000111d0, 0x00048780
    }
    return true;
}

} // namespace ma::game
