#pragma once

// The scene graph's node classes (local/re/maps/scene.md 4; vtables.md 7.1):
// SceneNodeBase (the tree links, vtable 0x2ebb4c) and SceneNode (the
// transform group every drawable, light, camera and animation node derives
// from, vtable 0x2ebb78, 47 slots, 0x160 bytes, constructor MA 0x0004e440).
//
// A node keeps its local transform (position, a lazily built rotation,
// scale), a flag word (+0xac) and the results of the last transform update:
// the world matrix (+0x110, row vectors, world = local x parent world), the
// accumulated scale and render state, and the world bounding sphere. Changes
// mark the node dirty (bit 5) and its ancestors (bit 6); the scene manager's
// update recomputes only what is dirty, top down, then the bounds bottom up.
// Gameplay reads node world matrices (bone hardpoints), so the order and the
// laziness are the original's.
//
// The children of the root are in world space: a parent of type 1 (the
// RootNode) is left out of the matrix and scale composition.
//
// Frame rate (local/re/port/PLAN.md 4.11, docs/architecture.md "Frame
// rate"): the world matrix is the game frame's; each node also keeps the
// matrix it had before the first change in the current game frame, so that a
// drawn frame between game frames can blend the two (drawWorld). Nothing in
// the game reads the blend.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"
#include "engine/scene/Subject.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/SDS.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

struct Frustum;
class SceneNode;
class SceneNodeFactory;
struct SceneQuery;
struct SceneQueryResult;

// The flag word (SceneNode +0xac, scene.md 4.2).
namespace node_flags {
inline constexpr std::uint32_t kVisible = 1u << 0;
inline constexpr std::uint32_t kTraverse = 1u << 1;
inline constexpr std::uint32_t kCollidable = 1u << 2;
inline constexpr std::uint32_t kCollidableChildren = 1u << 3;
inline constexpr std::uint32_t kHasBounds = 1u << 4;
inline constexpr std::uint32_t kLocalDirty = 1u << 5;
inline constexpr std::uint32_t kDescendantDirty = 1u << 6;
inline constexpr std::uint32_t kDynamic = 1u << 7;
inline constexpr std::uint32_t kCastsShadow = 1u << 8;
inline constexpr std::uint32_t kBypassQueue = 1u << 9;
inline constexpr std::uint32_t kNoVolume = 1u << 10;
inline constexpr std::uint32_t kVolumeSet = 1u << 11;
inline constexpr std::uint32_t kVolumeCoversChildren = 1u << 12;
inline constexpr std::uint32_t kUnitScale = 1u << 13;
inline constexpr std::uint32_t kActiveInSwitch = 1u << 14;
inline constexpr std::uint32_t kTransformSet = 1u << 15;
// MA 0x0004e440: the constructor's word.
inline constexpr std::uint32_t kInitial = 0x653f;
} // namespace node_flags

// The node types (SceneNode +0x1c, scene.md 4.1).
enum class SceneNodeType : std::int32_t {
    Root = 1,
    Node = 2, // NODE and the camera
    Object3D = 3,
    Facing = 4,
    AnimNode = 5,
    Light = 6,
    SwitchBasic = 7,
    SwitchLod = 8,
    FxNode = 9,
    Terrain = 10,
};

// The child iteration modes (ChildBegin/ChildNext): the children that are
// active (a switch gives only its selected child) or all of them. The base
// node gives all its children in both.
enum ChildMode : std::int32_t { kActiveChildren = 1, kAllChildren = 2 };
// A child iterator (the original keeps a pointer into the child vector).
using ChildIterator = std::size_t;

// The name matches of Find and FindAll.
enum class FindMode : std::int32_t {
    Substring = 0, // the lower-cased query inside the node's name (strstr)
    Exact = 1,     // Find: without case (_stricmp); FindAll: with case (strcmp)
    Hash = 2,      // Find: the name's CRC-32 without case
};

// vtable 0x2ebb4c: the tree links.
class SceneNodeBase {
public:
    SceneNodeBase() = default;
    // slot 0 MA 0x0004e160 SceneNodeBase::`scalar deleting dtor', MA
    // 0x0004e110 SceneNodeBase::~SceneNodeBase
    virtual ~SceneNodeBase();
    SceneNodeBase(const SceneNodeBase&) = delete;
    SceneNodeBase& operator=(const SceneNodeBase&) = delete;

    // slot 1 MA 0x0004c640 SceneNodeBase::AddChild: detaches the child from
    // its parent, inserts it (slot 5) and becomes its parent.
    virtual bool addChild(SceneNode* child);
    // slot 2 MA 0x0004c670 SceneNodeBase::Detach: the parent removes this
    // (slot 6); true and no parent afterwards when that worked (or there was
    // no parent).
    virtual bool detach();
    // slot 3 MA 0x0004de80 SceneNode::UnlinkKeepChildren: detaches this and
    // gives its children to its former parent, in order.
    virtual bool unlink();
    // slot 4 MA 0x0004e090 SceneNode::DestroyTree: destroys the children
    // (each the first one in turn), detaches this and deletes it.
    virtual bool destroyTree();
    // slot 5 MA 0x0004e290 SceneNode::InsertChildRaw: appends the child.
    virtual bool insertChildRaw(SceneNode* child);
    // slot 6 MA 0x0004e0d0 SceneNode::RemoveChildRaw: erases the last entry
    // of the child; false when it is not a child.
    virtual bool removeChildRaw(SceneNode* child);

    SceneNode* parent() const { return m_parent; }
    const std::vector<SceneNode*>& children() const { return m_children; }

protected:
    SceneNode* self();

    SceneNode* m_parent = nullptr;      // +0x04
    std::vector<SceneNode*> m_children; // +0x08
};

// vtable 0x2ebb78 (47 slots), the Subject at +0x14 (vtable 0x2ebb68).
class SceneNode : public SceneNodeBase, public Subject {
public:
    // MA 0x0004e440 SceneNode::SceneNode
    SceneNode();
    // slot 0 MA 0x0004e2d0 SceneNode::`scalar deleting dtor', MA 0x0004e180
    // SceneNode::~SceneNode (the Subject's slot 0, MA 0x0004e260, is its
    // thunk). Tells the observers (Destroyed) and frees the volume; it
    // neither detaches the node nor destroys its children (destroyTree does).
    ~SceneNode() override;

    // MA 0x0004b5c0 SceneNode::operator new: from the "SceneMgr\SceneNode"
    // heap, created on first use with the flag 0x1000.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1 MA 0x0004cc10 SceneNode::AddChild: MarkDirty, then as the base.
    bool addChild(SceneNode* child) override;
    // slot 2 MA 0x0004cc40 SceneNode::Detach: MarkDirty, then as the base.
    bool detach() override;
    // slot 3 MA 0x0004def0 SceneNode::Unlink: MarkDirty, then the base's.
    bool unlink() override;
    // slot 7 MA 0x0004c0f0 SceneNode::CloneTree: clone (slot 8) of this,
    // then of each child (all children) added to the copy; a child that does
    // not clone destroys the copy and gives nullptr.
    virtual SceneNode* cloneTree();
    // slot 8 MA 0x0004e570 SceneNode::Clone: a new SceneNode, copyFrom this.
    virtual SceneNode* clone();
    // slot 9 MA 0x0004e640 SceneNode::CopyFrom
    virtual bool copyFrom(const SceneNode& other);
    // slot 10 MA 0x0006bd60 (an /OPT:ICF body): the base node has no
    // interface (ids: 1 render item, 2 light, 3 camera, 4 animation control).
    virtual bool getInterface(std::int32_t id, void** out) {
        (void)id;
        (void)out;
        return false;
    }
    // slot 11 MA 0x0004c5a0 SceneNode::Load: LoadTransform, LoadExtra,
    // LoadChildren, LoadBoundingVolume (with a .bv), PostLoad.
    virtual bool load(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNodeFactory* factory);
    // slot 12 MA 0x0004c7d0 SceneNode::SetPosition (bit 15, MarkDirty)
    virtual void setPosition(const Vec3& position);
    // slot 13 MA 0x0004c800 SceneNode::SetRotation (bit 15, MarkDirty)
    virtual void setRotation(const Transform& rotation);
    // slot 14 MA 0x0004c850 SceneNode::SetScale: bit 13 when every component
    // is within 0.0002f of 1 (Vector3::NearlyEqual), MarkDirty.
    virtual void setScale(const Vec3& scale);
    // slot 15 MA 0x0004c8d0 SceneNode::SetRenderState (MarkDirty)
    virtual void setRenderState(const MaterialRenderState& state);
    // slot 16 MA 0x0004cc70 SceneNode::GetChildCount
    virtual std::int32_t childCount(std::int32_t mode) const;
    // slot 17 MA 0x0004d2e0 SceneNode::ChildBegin
    virtual void childBegin(ChildIterator& it, std::int32_t mode) const;
    // slot 18 MA 0x0004d2f0 SceneNode::ChildNext: the child and a step, or
    // nullptr at the end.
    virtual SceneNode* childNext(ChildIterator& it, std::int32_t mode) const;
    // slot 19 MA 0x0004e270 SceneNode::TestFrustum: Frustum::ClassifySphere of
    // the world bounding sphere (a Containment: 0 outside, 1 intersects, 2
    // inside).
    virtual std::int32_t testFrustum(const Frustum& frustum);
    // slot 20 MA 0x0004c580 SceneNode::CullTest: 2 (inside) without bounds
    // (bit 4), else testFrustum.
    virtual std::int32_t cullTest(const Frustum& frustum);
    // slot 21 MA 0x0004d310 SceneNode::Find
    virtual SceneNode* find(std::string_view name, FindMode mode, std::int32_t childMode);
    // slot 22 MA 0x0004d3a0 SceneNode::FindByHash
    virtual SceneNode* findByHash(std::uint32_t hash, std::int32_t childMode);
    // slot 23 MA 0x0004e3e0 SceneNode::FindAll: appends the matches (this
    // first, pre-order) to `out`; returns their number.
    virtual std::int32_t findAll(std::string_view name, std::vector<SceneNode*>& out, std::int32_t childMode,
                                 FindMode mode);
    // slot 24 MA 0x0004cda0 SceneNode::ClearBoundingVolume
    virtual void clearBoundingVolume();
    // slot 25 MA 0x0004d620 SceneNode::RayIntersect: a ray query of
    // `*length` from `ray` (origin and direction) against this subtree; on a
    // hit, *length becomes the distance and *hit (when given) the node hit.
    virtual void rayIntersect(const Vec3 (&ray)[2], float* length, SceneNode** hit);
    // slot 26 MA 0x0004d890 SceneNode::Intersect
    virtual bool intersect(const SceneQuery& query, SceneQueryResult& result);
    // slot 27 MA 0x0004c400 SceneNode::SetShadowType: passed to every child
    // (all children); the base node keeps none.
    virtual bool setShadowType(std::int32_t type);
    // slot 28 MA 0x00105c20 (an /OPT:ICF body): no shadow.
    virtual std::int32_t shadowType() { return 0; }
    // slot 29 MA 0x0004c910 SceneNode::UpdateTransforms
    virtual bool updateTransforms(bool force);
    // slots 30-33 MA 0x0004e220, 0x0004e250, 0x0004e240, 0x0004e230: slots
    // 12-15 returning true.
    virtual bool setPositionChecked(const Vec3& position);
    virtual bool setRotationChecked(const Transform& rotation);
    virtual bool setScaleChecked(const Vec3& scale);
    virtual bool setRenderStateChecked(const MaterialRenderState& state);
    // slot 34 MA 0x0004c2b0 SceneNode::UpdateChildren: updateTransforms(force)
    // of each active child; returns force or any child's result.
    virtual bool updateChildren(bool force);
    // slot 35 MA 0x0004c9d0 SceneNode::ComputeWorldMatrix
    virtual bool computeWorldMatrix();
    // slot 36 MA 0x0004d1f0 SceneNode::UpdateBounds
    virtual bool updateBounds();
    // slot 37 MA 0x0004e780 SceneNode::LoadTransform
    virtual bool loadTransform(fmt::IniFile& ini, float version);
    // slot 38 MA 0x0004cef0 SceneNode::LoadChildren
    virtual bool loadChildren(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNodeFactory* factory);
    // slot 39 MA 0x002134c0 (an /OPT:ICF body): nothing more to load.
    virtual bool loadExtra(fmt::IniFile& ini, float version) {
        (void)ini;
        (void)version;
        return true;
    }
    // slot 40 MA 0x0004cff0 SceneNode::LoadBoundingVolume
    virtual bool loadBoundingVolume(fmt::IniFile& bv);
    // slot 41 MA 0x0004db60 SceneNode::ParseBoundingVolume
    virtual std::unique_ptr<BoundingVolume> parseBoundingVolume(fmt::IniFile& bv);
    // slot 42 MA 0x00011690 (an /OPT:ICF body): nothing to do after loading.
    virtual bool postLoad() { return true; }
    // slots 43-46 MA 0x0004d4e0, 0x0004c4c0, 0x0004d550, 0x0004d5c0: the
    // tests of the query types 0-3 (SceneNode::DispatchQuery). Each sets
    // *descend (whether the query may go on into the children) and returns
    // whether this node was hit.
    virtual bool queryType0(const SceneQuery& query, SceneQueryResult& result, bool* descend);
    virtual bool queryType1(const SceneQuery& query, SceneQueryResult& result, bool* descend);
    virtual bool queryType2(const SceneQuery& query, SceneQueryResult& result, bool* descend);
    virtual bool queryType3(const SceneQuery& query, SceneQueryResult& result, bool* descend);

    // --- non-virtual ---------------------------------------------------------
    // MA 0x0004c160 SceneNode::SetOwner (+0x150)
    void setOwner(void* owner) { m_owner = owner; }
    void* owner() const { return m_owner; }
    // MA 0x0004c170 SceneNode::SetUserData154 (+0x154)
    void setUserData154(void* data) { m_userData154 = data; }
    void* userData154() const { return m_userData154; }
    // MA 0x0004e740: the name and its CRC-32 without case.
    void setName(std::string_view name);
    // MA 0x0004c180 SceneNode::SetVisible: bit 0, and bit 1 too when `both` is 1.
    void setVisible(bool visible, std::int32_t both);
    // MA 0x0004c1c0 SceneNode::SetCollidable: bit 2, and bit 3 too when `both` is 1.
    void setCollidable(bool collidable, std::int32_t both);
    // MA 0x0004c200 SceneNode::GetPosition
    const Vec3& position() const { return m_position; }
    // MA 0x0004c210 SceneNode::GetTransform
    Transform& rotation() { return m_rotation; }
    const Transform& rotation() const { return m_rotation; }
    // MA 0x0004c220 SceneNode::GetWorldTransform: a matrix-form Transform of
    // the world matrix.
    Transform worldTransform() const;
    // MA 0x0004c240 SceneNode::GetScale
    const Vec3& scale() const { return m_scale; }
    // MA 0x0004c250 SceneNode::GetInverseWorldMatrix (Matrix4::Invert of a copy)
    Mat44 inverseWorldMatrix() const;
    // MA 0x0004c290 SceneNode::GetRenderState
    const MaterialRenderState& renderState() const { return m_renderState; }
    // MA 0x0004c2a0 SceneNode::GetAccumRenderState
    const MaterialRenderState& accumRenderState() const { return m_accumRenderState; }
    // MA 0x0004c900 SceneNode::GetWorldPosition (the world matrix's row 3)
    Vec3 worldPosition() const { return m_world.row(3); }
    // MA 0x0004c310 SceneNode::SetChildrenBoundsFlag: bit 4 of every active
    // descendant.
    void setChildrenBoundsFlag(bool hasBounds);
    // MA 0x0004c390 SceneNode::SetCastShadow: bit 8 of this and every
    // descendant (all children).
    bool setCastShadow(bool casts);
    // MA 0x0004c460: the first non-zero shadowType() of the active
    // descendants, pre-order; 0 when none.
    std::int32_t findShadowType();
    // MA 0x0004c4d0 SceneNode::SetDynamic: bit 7 of this and every active
    // descendant.
    void setDynamic(bool dynamic);
    // MA 0x0004c540 SceneNode::MarkDirty
    void markDirty();
    // MA 0x0004cd30 SceneNode::SetBoundingVolume: takes the volume (freeing
    // the old one), sets bits 10 and 11, MarkDirty, and bit 4 of the active
    // descendants to !childrenHaveNoBounds.
    bool setBoundingVolume(std::unique_ptr<BoundingVolume> volume, bool childrenHaveNoBounds);
    // MA 0x0004cc80 SceneNode::FindRecursive
    SceneNode* findRecursive(std::string_view name, FindMode mode, std::uint32_t hash,
                             std::int32_t childMode);
    // MA 0x0004e2f0 SceneNode::CollectMatches
    std::int32_t collectMatches(std::string_view name, std::vector<SceneNode*>& out, std::int32_t childMode,
                                FindMode mode);
    // MA 0x0004d410 SceneNode::DispatchQuery
    bool dispatchQuery(const SceneQuery& query, SceneQueryResult& result, bool* descend);
    // MA 0x0004cde0 SceneNode::TestQuerySphere: the query's ray against the
    // world bounding sphere.
    bool testQuerySphere(const SceneQuery& query, bool fillResult, SceneQueryResult* result);
    // MA 0x0004ce40 SceneNode::TestQueryVolume: the query's ray against the
    // node's volume.
    bool testQueryVolume(const SceneQuery& query, bool fillResult, SceneQueryResult* result);
    // MA 0x0004dae0 SceneNode::AccumulateAABB: grows min/max by the volumes
    // of this subtree's collidable nodes (active children).
    void accumulateAabb(Vec3& min, Vec3& max);
    // MA 0x0004d680 Volume::ExpandAABB: grows min/max by one volume (a
    // sphere's box, an OBB's corners, each part of a compound).
    static void expandAabb(const BoundingVolume& volume, Vec3& min, Vec3& max);
    // MA 0x0004dd10 SceneNode::ComputeWorldOBB: the axis-aligned box around
    // accumulateAabb from the world position, as an oriented box.
    Obb computeWorldObb();
    // MA 0x0004d110 Volume::ParseSphere: "cx, cy, cz, r".
    static std::unique_ptr<BoundingVolume> parseSphere(fmt::IniFile& ini, std::string_view text);
    // MA 0x0004d9c0 Volume::ParseOBB: "cx, cy, cz, ex, ey, ez" and the
    // three axis rows.
    static std::unique_ptr<BoundingVolume> parseObb(fmt::IniFile& ini, std::string_view text);
    // MA 0x0004c0d0: true unless the node has bounds (bit 4) of its own
    // volume (bit 10 clear).
    bool lacksOwnBounds() const;

    // --- fields ------------------------------------------------------------------
    SceneNodeType type() const { return static_cast<SceneNodeType>(m_type); }
    const std::string& name() const { return m_name; }
    std::uint32_t nameHash() const { return m_nameHash; }
    std::uint32_t flags() const { return m_flags; }
    void setFlags(std::uint32_t flags) { m_flags = flags; }
    BoundingVolume* volume() const { return m_volume.get(); }
    const SphereVolume& boundsVolume() const { return m_bounds; }
    const Sphere& worldSphere() const { return m_bounds.bounds(); }
    SdsHandle* sdsHandle() const { return m_sdsHandle; }
    void setSdsHandle(SdsHandle* handle) { m_sdsHandle = handle; }
    const Vec3& worldScale() const { return m_worldScale; }
    const Mat44& world() const { return m_world; }

    // OpenMA (frame rate): the world matrix to draw at `alpha` between the
    // end of the previous game frame (0) and of the last one (1). A node whose
    // matrix did not change in the last game frame is drawn as it is. One
    // whose change is a jump (isJump, its distance limit raised by twice the
    // node's move in the game frame before, so that what keeps moving fast
    // stays blended), or that has no matrix to blend from (computed for the
    // first time, or a switch's child selected again), is drawn on its
    // parent: its place relative to the parent as the game frame left it, on
    // the parent's drawn matrix. A part that turns too far in a game frame to
    // be blended (a fan, a propeller), a muzzle flash or an effect attached
    // to a moving hardpoint so stays with what carries it instead of being
    // drawn a game frame ahead of it; under the root (or under a parent that
    // is itself drawn as it is: a teleport moves the whole subtree) that is
    // the node as it is.
    Mat44 drawWorld(float alpha) const;
    // Whether drawWorld blends (the node moved in the last game frame, not by
    // a jump).
    bool drawsBlended() const;
    // Whether drawWorld draws the node on its parent (see drawWorld).
    bool drawsOnParent() const;
    // OpenMA: a game frame is done (the frame driver calls it after each
    // whole game frame, App::gameFrame); the world-matrix changes from now on
    // are the next game frame's. A node's first change in a game frame keeps
    // its matrix as it was for drawWorld. Everything the game frame moves
    // counts, not only the scene's update: the effects after it (the node
    // particles, which follow their particles in the effects' update), the
    // Execute pass, the cull pass's preparing. A game frame in which nothing
    // moves (the game paused) ends too, so the last moves are not blended
    // again.
    static void finishGameFrame();
    static std::uint32_t gameFrame();
    const Mat44& previousWorld() const { return m_previousWorld; }
    // Whether the world matrix changed in the last game frame (from
    // previousWorld(), which drawWorld blends from unless the move is a jump).
    bool movedLastGameFrame() const { return m_previousFrame + 1 == gameFrame() && m_previousValid; }
    // OpenMA (frame rate): the current world matrix is where the node starts,
    // not a move to blend: the node is drawn on its parent for the game frame
    // the changes now belong to (drawWorld), as a node computed for the first
    // time. For a node that was not kept up to date while it was not drawn
    // (the subtree of a switch's newly selected child), whose previous matrix
    // is that of its last update.
    void settlePreviousWorld();

    // OpenMA: the order the scene nodes were made in (1 for the first one of
    // the process). The render queue's sorts break a tie by it where the
    // original compares the nodes' addresses (RenderQueue.h): the console's
    // heap gave the same addresses in every run, the host's allocator does
    // not, so the order of the effects drawn at the same distance changed
    // from run to run.
    std::uint64_t serial() const { return m_serial; }

    // The scene statistics (MA 0x0036839c, 0x003683a0, 0x003683a4), reset by
    // SceneMgr::ResetStats (MA 0x0004c620).
    struct Stats {
        std::int32_t updated = 0;      // 0x36839c: nodes that went through UpdateTransforms
        std::int32_t recomputed = 0;   // 0x3683a0: world matrices computed
        std::int32_t rootChildren = 0; // 0x3683a4: root children updated
    };
    static Stats& stats();

protected:
    // OpenMA: the world matrix was computed again and was `before` (no
    // matrix yet without `hadWorld`): unless it is the same, the matrix
    // before its first change in the game frame is kept as the previous one.
    // A computation that changes nothing (a dirty flag a camera's controller
    // keeps set, a view hook updating the camera's subtree) keeps the blend
    // the last game frame's change started.
    void keepPreviousWorld(const Mat44& before, bool hadWorld);

    std::int32_t m_type = static_cast<std::int32_t>(SceneNodeType::Node); // +0x1c
    std::string m_name;                                                   // +0x20
    std::uint32_t m_nameHash = 0;                                         // +0x2c
    Vec3 m_position;                                                      // +0x30
    Transform m_rotation;                                                 // +0x40 (its matrix at +0x60)
    Vec3 m_scale{1.0f, 1.0f, 1.0f};                                       // +0xa0
    std::uint32_t m_flags = node_flags::kInitial;                         // +0xac
    MaterialRenderState m_renderState;                                    // +0xb0
    MaterialRenderState m_accumRenderState;                               // +0xc0
    std::unique_ptr<BoundingVolume> m_volume;                             // +0xd0
    SphereVolume m_bounds;                                                // +0xd4 (world sphere at +0xd8)
    SdsHandle* m_sdsHandle = nullptr;                                     // +0xf8
    Vec3 m_worldScale{1.0f, 1.0f, 1.0f};                                  // +0xfc
    Mat44 m_world;                                                        // +0x110
    void* m_owner = nullptr;                                              // +0x150
    void* m_userData154 = nullptr;                                        // +0x154

    // OpenMA (frame rate)
    Mat44 m_previousWorld;
    std::uint32_t m_previousFrame = 0;
    float m_previousMove = 0.0f; // the distance moved in the game frame before the one m_previousWorld starts
    bool m_previousValid = false;
    bool m_worldComputed = false;
    // OpenMA (serial())
    std::uint64_t m_serial = 0;
};

} // namespace ma::engine
