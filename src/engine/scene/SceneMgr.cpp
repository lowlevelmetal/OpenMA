#include "engine/scene/SceneMgr.h"

#include "engine/render/materials/D3DLight.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/AnimationMgr.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneNodeFactory.h"
#include "engine/scene/SceneQueries.h"
#include "engine/scene/SceneQuery.h"
#include "engine/scene/SceneRenderer.h"
#include "engine/spatial/DummySDS.h"
#include "engine/sprite/Sprite2DMgr.h"

#include <algorithm>

namespace ma::engine {

namespace {

// MA 0x00346138, 0x0034613c (initialised data: 2048.0f each).
float g_globalParamA = 2048.0f;
float g_globalParamB = 2048.0f;

// MA 0x00071750: AnimationMgr::Update(dt) is an /OPT:ICF body that returns
// true.
bool animationMgrUpdate(AnimationMgr* mgr, std::uint32_t dtMs) {
    (void)mgr;
    (void)dtMs;
    return true;
}

} // namespace

// --- SceneMgrObserver ------------------------------------------------------------

// MA 0x00052010 SceneMgrObserver::Notify (the subject is the node's +0x14)
bool SceneMgrObserver::notify(Subject* subject, std::int32_t event) {
    SceneNode* node = static_cast<SceneNode*>(subject);
    switch (static_cast<SceneEvent>(event)) {
    case SceneEvent::Added:
        return m_sceneMgr->addNode(node);
    case SceneEvent::Removed:
        return m_sceneMgr->removeNode(node);
    case SceneEvent::Moved:
        return m_sceneMgr->updateNodeInSds(node);
    default:
        return false;
    }
}

// --- SceneMgr: life ---------------------------------------------------------------

// MA 0x0004ba60 SceneMgr::SceneMgr
SceneMgr::SceneMgr(mgD3DRenderer* renderer)
    : m_map(std::make_unique<std::map<std::uint32_t, std::uint32_t>>()), m_renderer(renderer) {}

// MA 0x0004bde0 SceneMgr::~SceneMgr; the map goes with MA 0x0004e9a0 (and its
// jump thunk MA 0x0004ea30), the camera list's nodes with the list.
SceneMgr::~SceneMgr() {
    if (m_initialised)
        shutdown();
}

// MA 0x0004be50 SceneMgr::Init
bool SceneMgr::init(SDS* sds) {
    if (m_initialised)
        return false;
    m_initialised = true;
    m_sds = sds;
    m_observer = std::make_unique<SceneMgrObserver>(this);
    m_animationMgr = new AnimationMgr();     // MA 0x00050f50 in a 0x68-byte block
    m_animationMgr->setFileManager(m_files); // OpenMA
    if (m_animationMgr->initGranny()) {      // MA 0x00051330
        m_factory = std::make_unique<SceneNodeFactory>(m_renderer, m_animationMgr);
        m_factory->setFileManager(m_files);
        // Renderer slot 38 (MA 0x000339a0): the ambient light (type 1; the
        // OpenMA null check is for a scene without a renderer).
        if (m_renderer != nullptr && m_renderer->createAmbientLight(&m_globalLight)) {
            m_globalLight->enable(true);                           // light slot 2 (+0x08)
            m_sceneRenderer = new SceneRenderer(this, m_renderer); // MA 0x0004f8e0 in a 0x50-byte block
            if (m_sceneRenderer != nullptr) {
                m_root = new RootNode(m_observer.get());
                m_collisionQuery = new SceneCollisionQuery(m_sds, m_root); // MA 0x000516a0
                m_rayQuery = new SceneRayQuery(m_sds, m_root);             // MA 0x00051e00
                // MA 0x00048bf0: the sprite batch takes the renderer.
                if (Sprite2DMgr* batch = Sprite2DMgr::get())
                    batch->attach(m_renderer);
                return true;
            }
        }
    }
    shutdown();
    return false;
}

// MA 0x0004c060 SceneMgr::InitWithDummySDS
bool SceneMgr::initWithDummySds() {
    m_ownsSds = true;
    return init(new DummySDS()); // MA 0x002032e0 DummySDS::DummySDS
}

// MA 0x0004bd00 SceneMgr::Shutdown. The original also frees what an
// unfinished Init did not make (the root, the light) and crashes on it;
// OpenMA skips what is missing.
bool SceneMgr::shutdown() {
    if (!m_initialised)
        return false;
    // MA 0x00048e50: the sprite batch lets the renderer go.
    if (Sprite2DMgr* batch = Sprite2DMgr::get())
        batch->detach();
    if (m_globalLight != nullptr)
        if (m_renderer != nullptr)                   // OpenMA: a scene without a renderer
            m_renderer->destroyLight(m_globalLight); // slot 43 MA 0x000339e0
    m_globalLight = nullptr;
    clearCameraList();
    if (m_root != nullptr)
        m_root->destroyTree();
    m_root = nullptr;
    if (m_animationMgr != nullptr)
        m_animationMgr->shutdownGranny(); // MA 0x00051370
    // The query objects' destructor is their vector's (MA 0x0004bb10).
    delete m_collisionQuery;
    m_collisionQuery = nullptr;
    delete m_rayQuery;
    m_rayQuery = nullptr;
    delete m_sceneRenderer; // MA 0x0004f9b0 SceneRenderer::~SceneRenderer
    m_sceneRenderer = nullptr;
    if (m_ownsSds && m_sds != nullptr) {
        delete m_sds; // slot 0, the scalar deleting destructor
        m_sds = nullptr;
    }
    // MA 0x000117e0: the factory's destructor does nothing.
    m_factory.reset();
    delete m_animationMgr; // slot 0, MA 0x00051310
    m_animationMgr = nullptr;
    m_observer.reset();
    m_initialised = false;
    return true;
}

// --- SceneMgr: nodes ----------------------------------------------------------------

// MA 0x0004b620 SceneMgr::LoadNodeFile
bool SceneMgr::loadNodeFile(std::string_view path, SceneNode** out, std::uint32_t flags) {
    return m_factory->loadNodeFileWithFlags(path, out, flags);
}

// MA 0x0004b630 SceneMgr::CreateObject3D
bool SceneMgr::createObject3D(SceneNode** out, void* mesh) {
    return m_factory->createObject3D(out, mesh);
}

// MA 0x0004b640 SceneMgr::CreateCamera
bool SceneMgr::createCamera(SceneNode** out) {
    return m_factory->createCamera(out);
}

// MA 0x0004b650 SceneMgr::CreateDirectionalLight
void SceneMgr::createDirectionalLight(SceneNode** out) {
    m_factory->createDirectionalLight(out);
}

// MA 0x0004b660 SceneMgr::CreatePointLight
void SceneMgr::createPointLight(SceneNode** out) {
    m_factory->createPointLight(out);
}

// MA 0x0004b670 SceneMgr::AddToScene
bool SceneMgr::addToScene(SceneNode* node, std::uint32_t unused, bool dynamic) {
    (void)unused;
    node->setDynamic(dynamic);
    return m_root->addChild(node);
}

// MA 0x0004b6a0 SceneMgr::Update
bool SceneMgr::update(std::uint32_t dtMs) {
    m_rendered = true;
    resetStats();
    if (m_updateMode != kFrozen) {
        if (!animationMgrUpdate(m_animationMgr, dtMs))
            return false;
        m_root->updateRootChildren(m_updateMode == kForceAll, m_sds);
    }
    // OpenMA (frame rate): what moved in this game frame is drawn blended
    // from where it was until the next one.
    if (m_endsGameFrames)
        SceneNode::finishGameFrame();
    return true;
}

// MA 0x0004b840 SceneMgr::Render
void SceneMgr::render() {
    if (!m_rendered)
        m_rendered = true;
    renderViews(m_sceneRenderer, m_renderer, m_root, m_sds, m_cameras);
}

// OpenMA (frame rate): see the header.
void SceneMgr::prepareViews() {
    if (m_sceneRenderer == nullptr)
        return;
    for (SceneNode* camera : m_cameras) {
        if (static_cast<CameraNode*>(camera)->active()) // CameraNode +0x16c
            m_sceneRenderer->prepareView(m_sds, camera);
    }
}

// MA 0x000501b0 (SceneRenderer::RenderViews). The renderer is the
// SceneRenderer's +0, the one SceneMgr gave it (MA 0x0004f8e0).
bool SceneMgr::renderViews(SceneRenderer* sceneRenderer, mgD3DRenderer* renderer, SceneNode* root, SDS* sds,
                           const std::list<SceneNode*>& cameras) {
    for (SceneNode* camera : cameras) {
        if (static_cast<CameraNode*>(camera)->active())   // CameraNode +0x16c
            sceneRenderer->renderView(root, sds, camera); // MA 0x00050080
    }
    if (renderer != nullptr)                         // OpenMA: a scene without a renderer
        renderer->setWorldMatrix(Mat44::identity()); // MA 0x00034280
    return true;
}

// MA 0x0004bb20 SceneMgr::AddNode: a camera is registered as a view; the
// node goes into the spatial database (a static node with flag 2, filed at
// its root).
bool SceneMgr::addNode(SceneNode* node) {
    void* camera = nullptr;
    if (node->getInterface(3, &camera))
        m_cameras.push_back(node);
    const std::uint32_t sdsFlags = (node->flags() & node_flags::kDynamic) == 0 ? 2u : 0u;
    // A radius of 512 or more is reported (the report, MA 0x0002fbb0, is
    // compiled out).
    const Sphere& sphere = node->worldSphere();
    SdsHandle* handle = m_sds->insert(node, sphere.center, sphere.radius, sdsFlags); // slot 1
    if (handle == nullptr)
        return false;
    node->setSdsHandle(handle);
    return true;
}

// MA 0x0004ba00 SceneMgr::RemoveNode
bool SceneMgr::removeNode(SceneNode* node) {
    void* camera = nullptr;
    if (node->getInterface(3, &camera))
        unregisterCamera(node);
    const bool removed = m_sds->remove(node->sdsHandle()); // slot 2
    if (removed)
        node->setSdsHandle(nullptr);
    return removed;
}

// MA 0x0004b860 SceneMgr::UpdateNodeInSDS
bool SceneMgr::updateNodeInSds(SceneNode* node) {
    const Sphere& sphere = node->worldSphere();
    m_sds->update(node->sdsHandle(), sphere.center, sphere.radius); // slot 3
    return true;
}

// MA 0x0004b9c0 SceneMgr::UnregisterCamera: the first entry.
bool SceneMgr::unregisterCamera(SceneNode* camera) {
    const auto it = std::find(m_cameras.begin(), m_cameras.end(), camera);
    if (it == m_cameras.end())
        return false;
    m_cameras.erase(it);
    return true;
}

// MA 0x0004b900 (an /OPT:ICF STLport list<T*>::clear) on the camera list
void SceneMgr::clearCameraList() {
    m_cameras.clear();
}

// MA 0x0004c620 SceneMgr::ResetStats
void SceneMgr::resetStats() {
    SceneNode::stats() = {};
}

// --- SceneMgr: the scene renderer's settings ------------------------------------------------

// MA 0x0004b6f0 SceneMgr::SetShadowsEnabled
void SceneMgr::setShadowsEnabled(bool enabled) {
    m_sceneRenderer->setShadowsEnabled(enabled); // MA 0x0004ebc0
}

// MA 0x0004b700 SceneMgr::AreShadowsActive
bool SceneMgr::areShadowsActive() {
    return m_sceneRenderer->areShadowsActive(); // MA 0x0004f030
}

// MA 0x0004b710 SceneMgr::SetShadowMode
bool SceneMgr::setShadowMode(std::int32_t mode, bool flag) {
    return m_sceneRenderer->setShadowMode(mode, flag); // MA 0x0004ebd0
}

// MA 0x0004b720 SceneMgr::SetShadowDistances
bool SceneMgr::setShadowDistances(float a, float b) {
    return m_sceneRenderer->setShadowDistances(a, b); // MA 0x0004ec10
}

// MA 0x0004b730 SceneMgr::SetShadowColor
bool SceneMgr::setShadowColor(const std::uint8_t* rgba) {
    return m_sceneRenderer->setShadowColor(rgba); // MA 0x0004f050
}

// MA 0x0004b740 SceneMgr::SetShadowAngle (low-confidence name)
bool SceneMgr::setShadowAngle(float radians) {
    return m_sceneRenderer->setMaxShadowAngle(radians); // MA 0x0021b390 (an /OPT:ICF setter of +0x20)
}

// MA 0x0004b7e0 SceneMgr::SetLightmapPassEnabled
void SceneMgr::setLightmapPassEnabled(bool enabled) {
    m_sceneRenderer->setLightmapPassEnabled(enabled); // MA 0x0004ec30
}

// MA 0x0004b830 SceneMgr::SetSceneRendererHelper
void SceneMgr::setSceneRendererHelper(void* helper) {
    m_sceneRenderer->setShadowHandler(static_cast<SceneShadowHandler*>(helper)); // MA 0x0004ec40
}

// MA 0x0004b750 SceneMgr::SetGlobalLightColor
void SceneMgr::setGlobalLightColor(const std::uint32_t* color) {
    // Light slot 4 (+0x10). OpenMA: no light before Init (the original
    // calls through it unchecked).
    if (m_globalLight != nullptr)
        m_globalLight->setColor(reinterpret_cast<const std::uint8_t*>(color));
}

// MA 0x0004b780 SceneMgr::GetGlobalLightColor
std::uint32_t* SceneMgr::getGlobalLightColor(std::uint32_t* color) {
    // Light slot 5 (+0x14), null-checked as above.
    if (m_globalLight != nullptr)
        m_globalLight->getColor(reinterpret_cast<std::uint8_t*>(color));
    return color;
}

// MA 0x0004b760 SceneMgr::SetFogEnable
void SceneMgr::setFogEnable(bool enable) {
    if (m_renderer != nullptr)            // OpenMA: a scene without a renderer
        m_renderer->setFogEnable(enable); // MA 0x00034d30
}

// MA 0x0004b770 SceneMgr::SetFog
void SceneMgr::setFog(const std::uint32_t* color, float start, float end) {
    // MA 0x00034d50 mgD3DRenderer::SetFog reads the colour's four bytes.
    if (m_renderer != nullptr) // OpenMA: a scene without a renderer
        m_renderer->setFog(reinterpret_cast<const std::uint8_t*>(color), start, end);
}

// MA 0x0004b7f0 SceneMgr::SetGlobalParams
void SceneMgr::setGlobalParams(float a, float b) {
    g_globalParamA = a;
    g_globalParamB = b;
}

// MA 0x0004b810 SceneMgr::GetGlobalParams
void SceneMgr::getGlobalParams(float* a, float* b) {
    *a = g_globalParamA;
    *b = g_globalParamB;
}

// --- SceneMgr: queries ----------------------------------------------------------------------

// MA 0x0004b7a0 SceneMgr::CollisionQueryA
std::int32_t SceneMgr::collisionNearby(const SceneCollisionRequest& request,
                                       std::vector<SceneCollisionHit>& hits) {
    return m_collisionQuery->queryNearby(request, hits); // MA 0x00051c00
}

std::int32_t SceneMgr::queryA(void* a, void* b) {
    return collisionNearby(*static_cast<const SceneCollisionRequest*>(a),
                           *static_cast<std::vector<SceneCollisionHit>*>(b));
}

// MA 0x0004b7b0 SceneMgr::CollisionQueryB
std::int32_t SceneMgr::collisionPair(const SceneCollisionRequest& request,
                                     std::vector<SceneCollisionHit>& hits) {
    return m_collisionQuery->queryPair(request, hits); // MA 0x00051bb0
}

std::int32_t SceneMgr::queryB(void* a, void* b) {
    return collisionPair(*static_cast<const SceneCollisionRequest*>(a),
                         *static_cast<std::vector<SceneCollisionHit>*>(b));
}

// MA 0x0004b7c0 SceneMgr::RayQuery
bool SceneMgr::rayQuery(const SceneQuery& query, SceneQueryResult& result) {
    return m_rayQuery->run(query, result); // MA 0x00051cf0
}

// MA 0x0004b7d0 SceneMgr::SphereQuery
bool SceneMgr::sphereQuery(const SceneQuery& query, std::list<SceneQueryResult>& results) {
    return m_rayQuery->runAll(query, results); // MA 0x00051ec0
}

// MA 0x0004b890 SceneMgr::RayPick
bool SceneMgr::rayPick(const Vec3 (&ray)[2], SceneNode** node, SceneNode** leaf, SceneNode* exclude,
                       float length) {
    SceneQuery query;
    query.initRay(ray, length); // MA 0x00051f70
    query.exclude = exclude;
    SceneQueryResult result;
    if (m_rayQuery->run(query, result)) {
        if (node != nullptr)
            *node = result.node;
        if (leaf != nullptr)
            *leaf = result.leaf;
        return true;
    }
    return false;
}

// MA 0x0004bbd0 SceneMgr::CollectSegmentNodes (the hit list's nodes are
// those of MA 0x0004b940/0x0004ba50, the pairs' of MA 0x0004b990).
bool SceneMgr::collectSegmentNodes(const Vec3 (&ray)[2], float length,
                                   std::list<std::pair<SceneNode*, float>>& out) {
    SceneQuery query;
    query.initRay(ray, length); // MA 0x00051f70
    std::list<SceneQueryResult> hits;
    const bool any = m_rayQuery->runAll(query, hits);
    for (const SceneQueryResult& hit : hits)
        out.emplace_back(hit.node, hit.distance);
    return any;
}

} // namespace ma::engine
