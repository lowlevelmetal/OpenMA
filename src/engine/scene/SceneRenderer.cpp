#include "engine/scene/SceneRenderer.h"

#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/RenderQueue.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/SDS.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"

#include <bit>

namespace ma::engine {

using namespace node_flags;

namespace {

// MA 0x002eba1c: the share of a caster's radius taken off its distance.
constexpr float kRadiusShare = 0.7f;
// MA 0x3f860a92 (pushed): 60 degrees, whose cosine IsLightAboveAngle keeps
// in MA 0x003683b0 (guard MA 0x003683b4).
constexpr float kAlignedAngle = std::bit_cast<float>(0x3f860a92u);
// MA 0x437a0000 (pushed): the length of the ray IsShadowVisible casts.
constexpr float kInShadowRay = 250.0f;
// MA 0x002ebc6c: the height above a caster's position its flat shadow lies at.
constexpr float kProjectedShadowLift = 0.2f;
// MA 0x42960000, 0x42c80000 (pushed): the Z biases of the projected shadows
// and of the visible volumes.
constexpr float kProjectedShadowZBias = 75.0f;
constexpr float kVisibleVolumeZBias = 100.0f;
// MA 0x3f000000 (stored): the visible volumes' opacity.
constexpr float kVisibleVolumeAlpha = 0.5f;
// The renderer's enums (local/re/maps/scene.md 6.2).
enum : std::int32_t { kColorWrites = 1, kZ = 2, kStencil = 3 };
enum : std::int32_t { kAlways = 0, kLess = 2, kLessEqual = 3, kGreater = 4 };
enum : std::int32_t { kKeep = 0, kIncr = 2, kDecr = 3 };
enum : std::int32_t { kCullNone = 0, kCullClockwise = 1, kCullCounterClockwise = 2 };

// OpenMA (frame rate): see SceneRenderer::setPrepareItems.
bool g_prepareItems = true;

// OpenMA debugging aid: see SceneRenderer::lastDrawnView.
SceneRenderer::DrawnView g_lastDrawnView;

RenderItem* renderItemOf(SceneNode* node) {
    void* item = nullptr;
    if (!node->getInterface(1, &item))
        return nullptr;
    return static_cast<RenderItem*>(item);
}

// CameraNode +0x168, its renderer camera.
mgD3DCamera* d3dCamera(SceneNode* camera) {
    return static_cast<CameraNode*>(camera)->camera();
}

// The camera's slots 9-11 (MA 0x00037b40, 0x00037b70, 0x00037bb0). OpenMA:
// a camera node made without a renderer (tests) has no camera; it then
// culls against a frustum of no planes, which every bounding sphere
// intersects, and has an empty viewport and zero planes.
const Frustum& cameraFrustum(SceneNode* camera) {
    static const Frustum noPlanes{};
    const mgD3DCamera* d3d = d3dCamera(camera);
    return d3d != nullptr ? *d3d->frustum() : noPlanes;
}

void cameraViewport(SceneNode* camera, std::int32_t (&rect)[4]) {
    const mgD3DCamera* d3d = d3dCamera(camera);
    if (d3d == nullptr)
        return;
    ViewportRect viewport;
    d3d->viewport(&viewport);
    rect[0] = viewport.x;
    rect[1] = viewport.y;
    rect[2] = viewport.width;
    rect[3] = viewport.height;
}

void cameraProjection(SceneNode* camera, float* nearPlane, float* farPlane, float* fov) {
    if (const mgD3DCamera* d3d = d3dCamera(camera))
        d3d->projection(nearPlane, farPlane, fov);
}

} // namespace

// MA 0x0004f8e0 SceneRenderer::SceneRenderer
SceneRenderer::SceneRenderer(SceneMgr* sceneMgr, mgD3DRenderer* renderer) : m_renderer(renderer) {
    m_queue = std::make_unique<RenderQueue>(sceneMgr); // MA 0x000563b0 in a 0x40-byte block
    createShadowMaterial();
}

// MA 0x0004f9b0 SceneRenderer::~SceneRenderer (MA 0x00055f00 for the queue)
SceneRenderer::~SceneRenderer() {
    m_queue.reset();
    delete m_shadowHandler; // its slot 0 with 1
    m_shadowHandler = nullptr;
}

// MA 0x0004f540 (named SceneRenderer::InitShadowResources): a SOLID material
// whose render state overrides (mask | 0x123) bits 0, 4 and 9 set, bits 1,
// 2, 3 and 10 cleared.
void SceneRenderer::createShadowMaterial() {
    m_renderer->createMaterial(0, &m_shadowMaterial); // renderer slot +0x34
    MaterialRenderState state;
    state.construct();   // MA 0x0003d530
    state.setDefaults(); // MA 0x0003d550
    state.bits = (state.bits & ~0x2u) | 0x1u | 0x200u;
    state.bits = ((state.bits & ~0xcu) | 0x10u) & ~0x400u;
    state.mask |= 0x1u | 0x20u | 0x2u | 0x100u;
    if (m_shadowMaterial != nullptr)             // OpenMA: none before the renderer's Init
        m_shadowMaterial->setRenderState(state); // material slot 4
}

// --- settings ------------------------------------------------------------------------------------

// MA 0x0004ebd0 SceneRenderer::SetShadowMode
bool SceneRenderer::setShadowMode(std::int32_t mode, bool flag) {
    if (mode == 4) {
        m_maxShadowType = 3;
        m_shadowVolumesVisible = true;
        m_transparentShadows = flag;
        return true;
    }
    m_maxShadowType = mode;
    m_transparentShadows = flag;
    m_shadowVolumesVisible = false;
    return true;
}

// MA 0x0004ec30 SceneRenderer::SetLightmapPassEnabled (MA 0x000556f0 on +0x4)
void SceneRenderer::setLightmapPassEnabled(bool enabled) {
    m_queue->setLightmapPassEnabled(enabled);
}

// MA 0x0004ec40 (named SceneRenderer::SetHelper)
void SceneRenderer::setShadowHandler(SceneShadowHandler* handler) {
    if (m_shadowHandler != nullptr && m_shadowHandler != handler)
        delete m_shadowHandler;
    m_shadowHandler = handler;
}

// MA 0x0004f030 SceneRenderer::AreShadowsActive: on, and a highest type
// other than 1 (mode 4 counts one more).
bool SceneRenderer::areShadowsActive() const {
    if (!m_shadowsEnabled)
        return false;
    const std::int32_t type = m_maxShadowType + (m_shadowVolumesVisible ? 1 : 0);
    return type != 1;
}

// MA 0x0004f050 SceneRenderer::SetShadowColor
bool SceneRenderer::setShadowColor(const std::uint8_t* bgra) {
    m_shadowColor[2] = bgra[2];
    m_shadowColor[1] = bgra[1];
    m_shadowColor[0] = bgra[0];
    m_shadowColor[3] = bgra[3];
    return true;
}

// --- the view ------------------------------------------------------------------------------------

// MA 0x00050080 SceneRenderer::RenderView
bool SceneRenderer::renderView(SceneNode* root, SDS* sds, SceneNode* camera) {
    static_cast<CameraNode*>(camera)->beginView(); // slot 47
    if (const mgD3DCamera* d3d = d3dCamera(camera)) { // OpenMA: the frame-rate log's record
        d3d->position(&g_lastDrawnView.position);
        g_lastDrawnView.view = *d3d->viewMatrix();
        g_lastDrawnView.alpha = RenderItem::drawAlpha();
        ++g_lastDrawnView.count;
    }
    m_visible.clear();
    collectVisible(sds, cameraFrustum(camera), m_visible);
    m_debugPass = false;
    submitVisible(m_visible, camera);
    m_renderer->setZBias(0.0f);
    SceneNode* light = findShadowLight(root);
    m_queue->flush(light, 0.0f);
    if (light != nullptr && m_shadowsEnabled) {
        const std::int32_t type = m_maxShadowType + (m_shadowVolumesVisible ? 1 : 0);
        if (type != 1) {
            m_renderer->clear(4, 0, 1.0f, 0); // the stencil only
            if (m_transparentShadows)
                m_queue->flushSortedAlpha();
            m_renderer->setZBias(0.0f);
            renderShadows(m_visible, camera, light);
        }
    }
    m_renderer->setZBias(0.0f);
    if (!m_transparentShadows)
        m_queue->flushSortedAlpha();
    m_renderer->setZBias(0.0f);
    if (m_debugPass)
        debugPass(m_visible);
    static_cast<CameraNode*>(camera)->endView(); // slot 48
    return true;
}

// OpenMA (frame rate): RenderView's culling and preparing alone, for a game
// frame that is not drawn (see the header).
bool SceneRenderer::prepareView(SDS* sds, SceneNode* camera) {
    // The game frame's view: BeginView at alpha 1 (no blended matrix, so no
    // EndView is owed).
    const float alpha = RenderItem::drawAlpha();
    RenderItem::setDrawAlpha(1.0f);
    static_cast<CameraNode*>(camera)->beginView(); // slot 47
    RenderItem::setDrawAlpha(alpha);
    m_visible.clear();
    collectVisible(sds, cameraFrustum(camera), m_visible);
    m_prepareOnly = true;
    submitVisible(m_visible, camera);
    m_prepareOnly = false;
    return true;
}

bool SceneRenderer::prepareItems() {
    return g_prepareItems;
}

const SceneRenderer::DrawnView& SceneRenderer::lastDrawnView() {
    return g_lastDrawnView;
}

void SceneRenderer::setPrepareItems(bool prepare) {
    g_prepareItems = prepare;
}

// MA 0x0004fa30 SceneRenderer::CollectVisible
std::int32_t SceneRenderer::collectVisible(SDS* sds, const Frustum& frustum, std::vector<SceneNode*>& out) {
    m_sdsResults.clear();
    sds->queryFrustum(frustum, m_sdsResults); // slot 4
    std::int32_t count = 0;
    for (void* object : m_sdsResults) {
        auto* node = static_cast<SceneNode*>(object);
        if (node->cullTest(frustum) != 0) { // node slot 20
            out.push_back(node);
            ++count;
        }
    }
    return count;
}

// MA 0x0004f070 SceneRenderer::SubmitVisible
bool SceneRenderer::submitVisible(const std::vector<SceneNode*>& visible, SceneNode* camera) {
    for (SceneNode* node : visible)
        cullAndSubmit(node, camera, false);
    return true;
}

// MA 0x0004ec70 SceneRenderer::CullAndSubmit
bool SceneRenderer::cullAndSubmit(SceneNode* node, SceneNode* camera, bool inside) {
    if ((node->flags() & kTraverse) == 0)
        return true;
    const Frustum& frustum = cameraFrustum(camera); // mgD3DCamera slot 11
    std::int32_t containment = 2;
    if (!inside) {
        containment = node->cullTest(frustum);
        if (containment == 0)
            return true;
    }
    if ((node->flags() & kVisible) != 0) {
        if (RenderItem* item = renderItemOf(node)) {
            if (g_prepareItems || m_prepareOnly)
                item->prepare(frustum, camera->position()); // slot 2, the camera's local position
            if (!m_prepareOnly)
                m_queue->submit(node, camera);
        }
        // The render state's bits 11-12: the debug drawing of the bounds.
        if (!m_prepareOnly && ((node->accumRenderState().bits >> 11) & 3u) != 0)
            m_debugPass = true;
    }
    const bool childrenInside = containment == 2;
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        cullAndSubmit(child, camera, childrenInside);
    return true;
}

// MA 0x0004ea40 SceneRenderer::FindShadowLight
SceneNode* SceneRenderer::findShadowLight(SceneNode* root) {
    ChildIterator it = 0;
    root->childBegin(it, kActiveChildren);
    for (SceneNode* child = root->childNext(it, kActiveChildren); child != nullptr;
         child = root->childNext(it, kActiveChildren)) {
        if (child->type() == SceneNodeType::Light && (child->flags() & kVisible) != 0 &&
            static_cast<LightNode*>(child)->kind() == LightNode::kDirectional) // slot 47
            return child;
    }
    return nullptr;
}

// --- shadows -------------------------------------------------------------------------------------

// MA 0x0004fc70 SceneRenderer::RenderShadows. A caster's distance is
// Math::FastLength3 of its world position less the camera's local position
// (each component stored as a float), less 0.7 of its culling radius,
// stored as a float. Its type is the first shadow type of its descendants.
// The handler sees every caster first.
bool SceneRenderer::renderShadows(const std::vector<SceneNode*>& visible, SceneNode* camera,
                                  SceneNode* light) {
    if (m_shadowVolumesVisible)
        renderVisibleShadowVolumes(visible);
    const Vec3 lightDir = clampedLightDir(*light);
    std::vector<SceneNode*> projected;
    std::vector<SceneNode*> volumes;
    for (SceneNode* node : visible) {
        const std::int32_t casterType = node->findShadowType(); // MA 0x0004c460
        const Vec3& eye = camera->position();                   // MA 0x0004c200
        const Vec3 at = node->worldPosition();                  // MA 0x0004c900
        const float dz = at.z - eye.z;
        const float dy = at.y - eye.y;
        const float dx = at.x - eye.x;
        const X87 length = math::fastLength3(dx, dy, dz);
        const float distance =
            static_cast<float>(length - static_cast<X87>(node->worldSphere().radius) * kRadiusShare);
        std::int32_t technique = kNoShadow;
        if (casterType > 1 && distance < m_noShadowDistance) {
            const std::int32_t maxType = m_maxShadowType + (m_shadowVolumesVisible ? 1 : 0);
            if (maxType == 2 || casterType == 2 || distance > m_volumeShadowDistance)
                technique = kProjectedShadow;
            else if (node->findShadowType() == 3)
                technique = kVolumeShadow;
        }
        if (m_shadowHandler != nullptr && m_shadowHandler->handleShadow(node, lightDir, technique)) // slot 1
            continue;
        if (technique == kProjectedShadow)
            projected.push_back(node);
        else if (technique == kVolumeShadow)
            volumes.push_back(node);
    }
    if (!isCameraAlignedWithLight(camera, light)) {
        renderShadowVolumes(volumes, light);
    } else {
        std::vector<SceneNode*> inShadow;
        renderShadowCasters(volumes, light, camera, inShadow);
        renderShadowVolumes(inShadow, light);
    }
    renderProjectedShadows(projected, light);
    // The shadow colour over the view where the stencil is above 0.
    m_renderer->setRenderMode(kColorWrites, true);
    m_renderer->enableTest(kZ, false);
    m_renderer->enableTest(kStencil, true);
    m_renderer->setCompareFunc(kStencil, kLess);
    m_renderer->setStencilOps(kKeep, kKeep, 0);
    m_renderer->setCullMode(kCullCounterClockwise);
    std::int32_t viewport[4] = {0, 0, 0, 0};
    cameraViewport(camera, viewport); // mgD3DCamera slot 10
    // MA 0x00047a20 Sprite2DMgr::DrawRect on the sprite batch.
    if (Sprite2DMgr* batch = Sprite2DMgr::get())
        batch->drawRect(viewport, {m_shadowColor[0], m_shadowColor[1], m_shadowColor[2], m_shadowColor[3]},
                        m_shadowMaterial);
    m_renderer->setRenderMode(kZ, true);
    m_renderer->enableTest(kZ, true);
    m_renderer->setRenderMode(kStencil, false);
    m_renderer->enableTest(kStencil, false);
    m_renderer->setCompareFunc(kZ, kLessEqual);
    return true;
}

// MA 0x0004f1e0 SceneRenderer::RenderShadowVolumes
bool SceneRenderer::renderShadowVolumes(const std::vector<SceneNode*>& casters, SceneNode* light) {
    if (casters.empty())
        return true;
    m_renderer->setRenderMode(kColorWrites, false);
    m_renderer->setRenderMode(kZ, false);
    m_renderer->enableTest(kStencil, true);
    m_lightDir = clampedLightDir(light->rotation()); // MA 0x0004c210
    m_renderer->setCullMode(kCullClockwise);
    m_renderer->setCompareFunc(kStencil, kAlways);
    m_renderer->setCompareFunc(kZ, kGreater);
    m_renderer->setStencilOps(kIncr, kKeep, 1);
    for (SceneNode* node : casters)
        renderShadowVolumeTree(node, false);
    m_renderer->setCullMode(kCullCounterClockwise);
    m_renderer->setStencilOps(kDecr, kKeep, 1);
    for (SceneNode* node : casters)
        renderShadowVolumeTree(node, false);
    m_renderer->setRenderMode(kColorWrites, true);
    m_renderer->setRenderMode(kZ, true);
    m_renderer->enableTest(kStencil, false);
    return true;
}

// MA 0x0004faf0 (named SceneRenderer::RenderShadowCasters)
bool SceneRenderer::renderShadowCasters(const std::vector<SceneNode*>& casters, SceneNode* light,
                                        SceneNode* camera, std::vector<SceneNode*>& inShadow) {
    if (casters.empty())
        return true;
    m_renderer->setRenderMode(kColorWrites, false);
    m_renderer->setRenderMode(kZ, false);
    m_renderer->enableTest(kStencil, true);
    const Vec3 lightDir = clampedLightDir(light->rotation());
    m_lightDir = lightDir;
    m_renderer->setCullMode(kCullClockwise);
    m_renderer->setCompareFunc(kStencil, kAlways);
    m_renderer->setCompareFunc(kZ, kLess);
    m_renderer->setStencilOps(kDecr, kKeep, 1);
    for (SceneNode* node : casters) {
        if (isCameraInShadow(node, lightDir, camera))
            inShadow.push_back(node);
        else
            renderShadowVolumeTree(node, false);
    }
    m_renderer->setCullMode(kCullCounterClockwise);
    m_renderer->setStencilOps(kIncr, kKeep, 1);
    for (SceneNode* node : casters) {
        if (!isCameraInShadow(node, lightDir, camera))
            renderShadowVolumeTree(node, false);
    }
    m_renderer->setRenderMode(kColorWrites, true);
    m_renderer->setRenderMode(kZ, true);
    m_renderer->enableTest(kStencil, false);
    return true;
}

// MA 0x0004f5b0 (named SceneRenderer::RenderProjectedShadows). The
// projection's translation row is set per caster from h = its local y +
// 0.2: (-(m12 h), h, -(m12 h)) with m12 the projection's row 1, column 2 (the
// original uses it for the x shift too).
bool SceneRenderer::renderProjectedShadows(const std::vector<SceneNode*>& casters, SceneNode* light) {
    m_renderer->setRenderMode(kColorWrites, false);
    m_renderer->setRenderMode(kZ, false);
    m_renderer->enableTest(kStencil, true);
    Mat44 projection = shadowProjection(light);
    m_renderer->setZBias(kProjectedShadowZBias);
    m_renderer->setCompareFunc(kZ, kLessEqual);
    m_renderer->setCompareFunc(kStencil, kLessEqual);
    m_renderer->setStencilOps(kIncr, kKeep, 0);
    m_renderer->setCullMode(kCullNone);
    for (SceneNode* node : casters) {
        const X87 height = static_cast<X87>(node->position().y) + kProjectedShadowLift;
        const float shift = static_cast<float>(-(static_cast<X87>(projection.m[1][2]) * height));
        projection.m[3][0] = shift;
        projection.m[3][1] = static_cast<float>(height);
        projection.m[3][2] = shift;
        renderProjectedShadowTree(node, projection);
    }
    m_renderer->setZBias(0.0f);
    m_renderer->setRenderMode(kColorWrites, true);
    m_renderer->setRenderMode(kZ, true);
    m_renderer->enableTest(kStencil, false);
    return true;
}

// MA 0x0004f300. Each node's render state is overridden (mask | 0x163:
// alpha 0.5, bits 0, 3 and 9 set, bits 1, 2, 4 and 10 cleared) through
// slot 33 while its volume is drawn, then set back to the accumulated state
// it had (which becomes its own).
bool SceneRenderer::renderVisibleShadowVolumes(const std::vector<SceneNode*>& visible) {
    for (SceneNode* node : visible) {
        m_renderer->setCullMode(kCullNone);
        m_renderer->setZBias(kVisibleVolumeZBias);
        MaterialRenderState saved;
        MaterialRenderState modified;
        saved.construct();
        modified.construct();
        saved = node->accumRenderState(); // MA 0x0004c2a0
        modified.mask = saved.mask | 0x2u | 0x100u | 0x40u | 0x1u | 0x20u;
        modified.bits = ((((saved.bits & ~0x14u) | 0x8u) & ~0x400u) & ~0x2u) | 0x1u | 0x200u;
        modified.alpha = kVisibleVolumeAlpha;
        modified.scale = saved.scale;
        node->setRenderStateChecked(modified); // slot 33
        node->updateTransforms(true);          // slot 29
        renderShadowVolumeTree(node, true);
        m_renderer->setZBias(0.0f);
        node->setRenderStateChecked(saved);
        node->updateTransforms(true);
    }
    return true;
}

// MA 0x0004eab0
bool SceneRenderer::renderProjectedShadowTree(SceneNode* node, const Mat44& projection) {
    if ((node->flags() & kTraverse) == 0)
        return true;
    if (RenderItem* item = renderItemOf(node))
        item->renderProjectedShadow(projection); // slot 4
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        renderProjectedShadowTree(child, projection);
    return true;
}

// MA 0x0004eb30
bool SceneRenderer::renderShadowVolumeTree(SceneNode* node, bool visible) {
    if ((node->flags() & kTraverse) == 0)
        return true;
    if (RenderItem* item = renderItemOf(node))
        item->renderShadowVolume(m_lightDir, m_transparentShadows, visible); // slot 3
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        renderShadowVolumeTree(child, visible);
    return true;
}

// MA 0x0004f0b0. The ray starts at the camera's local position plus its
// normalized direction (Transform::GetPosDir) times twice the near
// distance, the x term stored before its sum, the z product stored before
// its doubling; it runs along -lightDir (Ray::Set normalizes) as a type 0
// query of 250, the bounding spheres only.
bool SceneRenderer::isCameraInShadow(SceneNode* node, const Vec3& lightDir, SceneNode* camera) {
    Vec3 start = camera->position();
    Vec3 dir;
    Vec3 up;
    camera->rotation().getDirectionUp(&dir, &up); // MA 0x001f57d0
    dir.normalize();                              // MA 0x00037c50
    float nearPlane = 0.0f;
    float farPlane = 0.0f;
    float fov = 0.0f;
    cameraProjection(camera, &nearPlane, &farPlane, &fov); // mgD3DCamera slot 9
    const X87 kx = static_cast<X87>(dir.x) * nearPlane;
    const X87 ky = static_cast<X87>(dir.y) * nearPlane;
    const float kz = static_cast<float>(static_cast<X87>(dir.z) * nearPlane);
    const float twiceKx = static_cast<float>(kx + kx);
    start.x = static_cast<float>(static_cast<X87>(twiceKx) + start.x);
    start.y = static_cast<float>(static_cast<X87>(start.y) + (ky + ky));
    start.z = static_cast<float>(static_cast<X87>(start.z) + (static_cast<X87>(kz) + kz));
    const Vec3 toLight{-lightDir.x, -lightDir.y, -lightDir.z};
    Ray ray;
    ray.set(start, toLight); // MA 0x001f7d20 Ray::Set
    SceneQuery query;
    query.initRay(ray, kInShadowRay);
    query.type = static_cast<std::int32_t>(SceneQueryType::Type0);
    SceneQueryResult result;
    return node->intersect(query, result); // slot 26
}

// MA 0x0004ed80
bool SceneRenderer::isCameraAlignedWithLight(SceneNode* camera, SceneNode* light) {
    if (m_transparentShadows || m_shadowVolumesVisible)
        return false;
    Transform& cameraRotation = camera->rotation();
    Transform& lightRotation = light->rotation();
    Vec3 cameraDir;
    Vec3 lightDir;
    Vec3 up;
    cameraRotation.getDirectionUp(&cameraDir, &up);
    lightRotation.getDirectionUp(&lightDir, &up);
    cameraDir.y = 0.0f;
    lightDir.y = 0.0f;
    cameraDir.normalize();
    lightDir.normalize();
    const float dot = static_cast<float>(
        (static_cast<X87>(lightDir.z) * cameraDir.z + static_cast<X87>(lightDir.x) * cameraDir.x) +
        static_cast<X87>(lightDir.y) * cameraDir.y);
    static const float cosLimit = static_cast<float>(math::cos(kAlignedAngle)); // MA 0x001f5a70 Math::Cos
    return dot > cosLimit;
}

// MA 0x0004f420. The reciprocal of the light's y stays unrounded; the two
// shear terms are stored.
Mat44 SceneRenderer::shadowProjection(SceneNode* light) {
    const Vec3 dir = clampedLightDir(*light);
    const X87 inverseY = static_cast<X87>(1.0f) / dir.y;
    Mat44 m;
    m.m[1][1] = 0.0f;
    m.m[1][0] = static_cast<float>(-(static_cast<X87>(dir.x) * inverseY));
    m.m[1][2] = static_cast<float>(-(inverseY * dir.z));
    return m;
}

// MA 0x0004eeb0 SceneRenderer::GetClampedLightDirFromNode
Vec3 SceneRenderer::clampedLightDir(SceneNode& light) {
    return clampedLightDir(light.rotation()); // MA 0x0004c210
}

// MA 0x0004ef70 SceneRenderer::GetClampedLightDir: the Euler angles
// (Transform::GetEuler); a pitch past straight down (above pi/2) is kept at
// most at the limit plus pi/2 (unrounded), any other at least at the limit;
// the direction of a fresh Euler transform (MA 0x001f56c0, then
// Transform::GetPosDir).
Vec3 SceneRenderer::clampedLightDir(Transform& rotation) {
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    if (pitch > math::kHalfPiF) {
        const X87 limit = static_cast<X87>(m_maxShadowAngle) + math::kHalfPiF;
        if (limit < pitch)
            pitch = static_cast<float>(limit);
    } else if (m_maxShadowAngle > pitch) {
        pitch = m_maxShadowAngle;
    }
    Transform clamped;
    clamped.setEuler(yaw, pitch, roll);
    Vec3 dir;
    Vec3 up;
    clamped.getDirectionUp(&dir, &up);
    return dir;
}

// --- the debug pass ------------------------------------------------------------------------------

// MA 0x0004f850 SceneRenderer::DebugPass
bool SceneRenderer::debugPass(const std::vector<SceneNode*>& visible) {
    m_renderer->setWorldMatrix(Mat44::identity()); // renderer slot +0x74
    for (SceneNode* node : visible) {
        const std::uint8_t color[4] = {0xff, 0xff, 0x32, 0x80};
        debugDrawNode(node, color);
    }
    return true;
}

// MA 0x0004f790: nodes with collidable children and bounds; the mode is the
// render state's bits 11-12; the children of a root child drawn in mode 1,
// and those under a volume that covers them, are not visited.
void SceneRenderer::debugDrawNode(SceneNode* node, const std::uint8_t* bgra) {
    if ((node->flags() & kCollidableChildren) == 0 || (node->flags() & kHasBounds) == 0)
        return;
    const std::uint32_t mode = (node->accumRenderState().bits >> 11) & 3u;
    if ((node->flags() & kCollidable) != 0)
        debugDrawNodeVolume(node, mode, bgra);
    const bool rootChildSphere =
        mode == 1 && node->parent() != nullptr && node->parent()->type() == SceneNodeType::Root;
    if ((node->flags() & kVolumeCoversChildren) != 0 || rootChildSphere)
        return;
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        debugDrawNode(child, bgra);
}

// MA 0x0004f6c0
bool SceneRenderer::debugDrawNodeVolume(SceneNode* node, std::uint32_t mode, const std::uint8_t* bgra) {
    if (mode == 0)
        return true;
    if (mode == 1) {
        if (node->parent() != nullptr && node->parent()->type() == SceneNodeType::Root) {
            debugDrawVolume(node->boundsVolume(), bgra);
            return false;
        }
        return true;
    }
    if ((node->flags() & kNoVolume) == 0 && (node->flags() & kHasBounds) != 0) {
        const BoundingVolume* volume = node->volume();
        if (mode == 2) {
            const SphereVolume sphere(volume->bounds()); // MA 0x001fa7c0
            debugDrawVolume(sphere, bgra);
        } else {
            debugDrawVolume(*volume, bgra);
        }
    }
    return true;
}

// MA 0x0004f4a0
void SceneRenderer::debugDrawVolume(const BoundingVolume& volume, const std::uint8_t* bgra) {
    if (volume.kind() == VolumeKind::Obb) {
        // MA 0x0004a490: the helper's wire box.
        if (RenderHelper* helper = RenderHelper::get())
            helper->drawObb(static_cast<const OBBVolume&>(volume).world(),
                            {bgra[0], bgra[1], bgra[2], bgra[3]});
        return;
    }
    if (volume.kind() == VolumeKind::Compound) {
        const auto& compound = static_cast<const CompoundVolume&>(volume);
        for (int i = 0; i < compound.partCount(); ++i)
            debugDrawVolume(*compound.part(i), bgra); // MA 0x001f8830
        return;
    }
    // MA 0x0004aea0: the helper's sphere of 8 segments.
    if (RenderHelper* helper = RenderHelper::get())
        helper->drawSphere(volume.bounds().center, volume.bounds().radius, 8,
                           {bgra[0], bgra[1], bgra[2], bgra[3]});
}

} // namespace ma::engine
