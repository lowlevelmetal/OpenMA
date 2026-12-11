#pragma once

// The scene manager (0x3c bytes, constructor MA 0x0004ba60;
// local/re/maps/scene.md 1-2): the root of the scene-node tree, the spatial
// database its children are filed in, the registered views (camera nodes),
// the node factory, the scene renderer and the two query objects, the
// global directional light and the update mode.
//
// Per game frame Game::Update calls update(dt) after the entity passes: the
// dirty parts of the tree get their world matrices and bounds again, and the
// moved dynamic root children their place in the spatial database. Per
// drawn frame App::RenderScene calls render(): each active registered view is
// drawn by the scene renderer.
//
// The root's children are observed (SceneMgrObserver): a node added to the
// root is inserted into the spatial database (static nodes at its root, so
// every query returns them; dynamic ones by their bounding sphere) and, if it
// is a camera, registered as a view.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"
#include "engine/scene/Subject.h"

#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class RootNode;
class SDS;
class SceneMgr;
class SceneNode;
class SceneNodeFactory;
struct SceneCollisionHit;
struct SceneCollisionRequest;
struct SceneQuery;
struct SceneQueryResult;

// The observer SceneMgr puts on the root's children (vtable 0x2ebdec, 8
// bytes, constructor MA 0x00052060).
class SceneMgrObserver : public SceneObserver {
public:
    // MA 0x00052060 SceneMgrObserver::SceneMgrObserver
    explicit SceneMgrObserver(SceneMgr* sceneMgr) : m_sceneMgr(sceneMgr) {}
    // slot 0 MA 0x00052080
    ~SceneMgrObserver() override = default;
    // slot 1 MA 0x00052010 SceneMgrObserver::Notify: Added -> AddNode, Removed ->
    // RemoveNode, Moved -> UpdateNodeInSDS; false for anything else.
    bool notify(Subject* subject, std::int32_t event) override;

private:
    SceneMgr* m_sceneMgr; // +0x04
};

class SceneMgr {
public:
    // The update modes (+0x38).
    enum UpdateMode : std::int32_t { kIncremental = 0, kForceAll = 1, kFrozen = 2 };

    // MA 0x0004ba60 SceneMgr::SceneMgr
    explicit SceneMgr(mgD3DRenderer* renderer);
    // MA 0x0004bde0 SceneMgr::~SceneMgr
    ~SceneMgr();
    SceneMgr(const SceneMgr&) = delete;
    SceneMgr& operator=(const SceneMgr&) = delete;

    // OpenMA: the file manager the node factory opens files with (the
    // original's FileManager singleton); give it before init.
    void setFileManager(vfs::FileManager* files) { m_files = files; }

    // MA 0x0004be50 SceneMgr::Init: everything the scene needs, filed in
    // `sds`; false (and shut down) when a part fails, or when already done.
    bool init(SDS* sds);
    // MA 0x0004c060 SceneMgr::InitWithDummySDS: a list-based spatial
    // database of its own (the front end's 3D widgets).
    bool initWithDummySds();
    // MA 0x0004bd00 SceneMgr::Shutdown
    bool shutdown();

    // MA 0x0004b620 SceneMgr::LoadNodeFile
    bool loadNodeFile(std::string_view path, SceneNode** out, std::uint32_t flags);
    // MA 0x0004b630, 0x0004b640, 0x0004b650, 0x0004b660: the factory's.
    bool createObject3D(SceneNode** out, void* mesh);
    bool createCamera(SceneNode** out);
    void createDirectionalLight(SceneNode** out);
    void createPointLight(SceneNode** out);
    // MA 0x0004b670 SceneMgr::AddToScene: SetDynamic on the tree, then a
    // child of the root. The second argument is not used.
    bool addToScene(SceneNode* node, std::uint32_t unused, bool dynamic);
    // MA 0x0004b6a0 SceneMgr::Update. OpenMA (frame rate): it ends the game
    // frame for the blending (SceneNode::finishGameFrame) unless the scene is
    // one that is updated in drawn frames (setEndsGameFrames).
    bool update(std::uint32_t dtMs);
    // OpenMA (frame rate): whether update() ends the game frame (true, the
    // World's scene). A scene updated while drawing (a menu's 3D model,
    // MAComponent3D) must not: the game-frame count is shared by every
    // scene's nodes, and counting a drawn frame as a game frame would stop
    // all of them blending.
    void setEndsGameFrames(bool ends) { m_endsGameFrames = ends; }
    // MA 0x0004b840 SceneMgr::Render
    void render();
    // OpenMA (frame rate): Render's game half for a game frame that is not
    // drawn: each active camera's view culled and its render items prepared
    // (SceneRenderer::prepareView), in RenderViews' order.
    void prepareViews();

    // MA 0x0004b6f0 SetShadowsEnabled, 0x0004b700 AreShadowsActive,
    // 0x0004b710 SetShadowMode, 0x0004b720 SetShadowDistances, 0x0004b730
    // SetShadowColor, 0x0004b740 (the SceneRenderer's +0x20, an angle in
    // radians from its caller), 0x0004b7e0 SetLightmapPassEnabled, 0x0004b830
    // SetSceneRendererHelper (the helper: a SceneShadowHandler the scene
    // renderer then owns): the scene renderer's settings.
    void setShadowsEnabled(bool enabled);
    bool areShadowsActive();
    bool setShadowMode(std::int32_t mode, bool flag);
    bool setShadowDistances(float a, float b);
    bool setShadowColor(const std::uint8_t* rgba);
    bool setShadowAngle(float radians);
    void setLightmapPassEnabled(bool enabled);
    void setSceneRendererHelper(void* helper);
    // MA 0x0004b750 SetGlobalLightColor, 0x0004b780 GetGlobalLightColor (the
    // global directional light's colour).
    void setGlobalLightColor(const std::uint32_t* color);
    std::uint32_t* getGlobalLightColor(std::uint32_t* color);
    // MA 0x0004b760 SetFogEnable, 0x0004b770 SetFog: the renderer's.
    void setFogEnable(bool enable);
    void setFog(const std::uint32_t* color, float start, float end);
    // MA 0x0004b7f0 SetGlobalParams, 0x0004b810 GetGlobalParams: two floats
    // (MA 0x00346138, 0x0034613c, 2048 at start) the lightmap pass reads
    // (the terrain's world size).
    static void setGlobalParams(float a, float b);
    static void getGlobalParams(float* a, float* b);

    // MA 0x0004b7a0, 0x0004b7b0: the collision query object's two entry
    // points (+0x18): a node against the nodes filed near it, a node against
    // another (engine/scene/SceneQueries.h). Returns the number of hits.
    std::int32_t collisionNearby(const SceneCollisionRequest& request, std::vector<SceneCollisionHit>& hits);
    std::int32_t collisionPair(const SceneCollisionRequest& request, std::vector<SceneCollisionHit>& hits);
    // The same with the arguments untyped, as the analysis's callers give
    // them: a SceneCollisionRequest and a std::vector<SceneCollisionHit>.
    std::int32_t queryA(void* a, void* b);
    std::int32_t queryB(void* a, void* b);
    // MA 0x0004b7c0 SceneMgr::RayQuery and MA 0x0004b7d0 (every hit): the
    // ray query object's (+0x1c).
    bool rayQuery(const SceneQuery& query, SceneQueryResult& result);
    bool sphereQuery(const SceneQuery& query, std::list<SceneQueryResult>& results);
    // MA 0x0004b890 SceneMgr::RayPick: a ray query of `length` from `ray`
    // (origin, direction) skipping `exclude`; on a hit *node (the hit
    // subtree's top) and *leaf (the node whose test hit), when given.
    // Answers whether the query hit (MAMech's sun-shadow and hit-side rays
    // read it, unit G05).
    bool rayPick(const Vec3 (&ray)[2], SceneNode** node, SceneNode** leaf, SceneNode* exclude, float length);
    // MA 0x0004bbd0 SceneMgr::CollectSegmentNodes: every hit of a query along
    // `ray` of `length` as (node, distance) pairs appended to `out`.
    bool collectSegmentNodes(const Vec3 (&ray)[2], float length,
                             std::list<std::pair<SceneNode*, float>>& out);

    // The observer's work.
    // MA 0x0004bb20 SceneMgr::AddNode
    bool addNode(SceneNode* node);
    // MA 0x0004ba00 SceneMgr::RemoveNode
    bool removeNode(SceneNode* node);
    // MA 0x0004b860 SceneMgr::UpdateNodeInSDS
    bool updateNodeInSds(SceneNode* node);
    // MA 0x0004b9c0 SceneMgr::UnregisterCamera
    bool unregisterCamera(SceneNode* camera);
    // MA 0x0004b900 (an /OPT:ICF STLport list<T*>::clear, DummySDS's too) on
    // the camera list
    void clearCameraList();
    // MA 0x0004c620 SceneMgr::ResetStats
    static void resetStats();

    // MA 0x000501b0 SceneRenderer::RenderViews: each active camera of the list drawn by the
    // scene renderer, then the renderer's world matrix back to identity.
    static bool renderViews(SceneRenderer* sceneRenderer, mgD3DRenderer* renderer, SceneNode* root, SDS* sds,
                            const std::list<SceneNode*>& cameras);

    bool initialised() const { return m_initialised; }
    bool rendered() const { return m_rendered; }
    mgD3DRenderer* renderer() const { return m_renderer; }
    SDS* sds() const { return m_sds; }
    AnimationMgr* animationMgr() const { return m_animationMgr; }
    SceneRenderer* sceneRenderer() const { return m_sceneRenderer; }
    SceneMgrObserver* observer() const { return m_observer.get(); }
    SceneNodeFactory* factory() const { return m_factory.get(); }
    const std::list<SceneNode*>& cameras() const { return m_cameras; }
    RootNode* root() const { return m_root; }
    D3DLight* globalLight() const { return m_globalLight; }
    std::int32_t updateMode() const { return m_updateMode; }
    void setUpdateMode(std::int32_t mode) { m_updateMode = mode; }

private:
    bool m_initialised = false;                                    // +0x00
    bool m_rendered = false;                                       // +0x01
    std::unique_ptr<std::map<std::uint32_t, std::uint32_t>> m_map; // +0x04 (no reader found)
    mgD3DRenderer* m_renderer = nullptr;                           // +0x08
    SDS* m_sds = nullptr;                                          // +0x0c
    bool m_ownsSds = false;                                        // +0x10
    AnimationMgr* m_animationMgr = nullptr;                        // +0x14
    SceneCollisionQuery* m_collisionQuery = nullptr;               // +0x18
    SceneRayQuery* m_rayQuery = nullptr;                           // +0x1c
    SceneRenderer* m_sceneRenderer = nullptr;                      // +0x20
    std::unique_ptr<SceneMgrObserver> m_observer;                  // +0x24
    std::unique_ptr<SceneNodeFactory> m_factory;                   // +0x28
    std::list<SceneNode*> m_cameras;                               // +0x2c
    RootNode* m_root = nullptr;                                    // +0x30
    D3DLight* m_globalLight = nullptr;                             // +0x34
    std::int32_t m_updateMode = kIncremental;                      // +0x38
    vfs::FileManager* m_files = nullptr;                           // OpenMA
    bool m_endsGameFrames = true;                                  // OpenMA (frame rate)
};

} // namespace ma::engine
