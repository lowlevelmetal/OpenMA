#include "engine/scene/SceneNode.h"

#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "engine/core/Memory.h"
#include "engine/scene/Blend.h"
#include "engine/scene/SceneNodeFactory.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/Intersect.h"
#include "fmt/IniFile.h"
#include "fmt/Scan.h"

#include <cstring>
#include <optional>

namespace ma::engine {

using namespace node_flags;

namespace {

// The "SceneMgr\SceneNode" heap (MA 0x003683ac). The original also keeps
// the heap of the last allocation (MA 0x003683a8) for operator_new_heap.
mem::Heap* g_sceneNodeHeap = nullptr;
// OpenMA: the scene nodes made so far (SceneNode::serial).
std::uint64_t g_nodesMade = 0;

// The scene statistics (MA 0x0036839c..0x003683a4).
SceneNode::Stats g_stats;

// OpenMA (frame rate): the game frame whose world-matrix changes are being
// made (SceneNode::finishGameFrame, called after each game frame, counts
// them).
std::uint32_t g_gameFrame = 1;

// The ray of a query record (+0x04 origin, +0x10 direction), which the
// original passes by address as a Ray.
Ray queryRay(const SceneQuery& query) {
    Ray ray;
    ray.origin = query.origin;
    ray.dir = query.dir;
    return ray;
}

// The test of the query helpers after a hit at distance t (MA 0x0004cde0 and
// its copies): the hit counts unless it lies at or beyond the query's length
// (ordered) and the ray started outside (kind 1).
bool hitCounts(float length, float t, std::int32_t kind) {
    return !(length <= t) || kind != 1;
}

} // namespace

// --- SceneNodeBase -------------------------------------------------------------

// MA 0x0004e110 SceneNodeBase::~SceneNodeBase (the children are not freed)
SceneNodeBase::~SceneNodeBase() = default;

SceneNode* SceneNodeBase::self() {
    return static_cast<SceneNode*>(this);
}

// MA 0x0004c640 SceneNodeBase::AddChild
bool SceneNodeBase::addChild(SceneNode* child) {
    if (child->m_parent != nullptr)
        child->detach();
    insertChildRaw(child);
    static_cast<SceneNodeBase*>(child)->m_parent = self();
    return true;
}

// MA 0x0004c670 SceneNodeBase::Detach
bool SceneNodeBase::detach() {
    if (m_parent == nullptr)
        return true;
    const bool removed = m_parent->removeChildRaw(self());
    if (removed)
        m_parent = nullptr;
    return removed;
}

// MA 0x0004de80 SceneNode::UnlinkKeepChildren
bool SceneNodeBase::unlink() {
    SceneNode* parent = m_parent;
    const bool detached = detach();
    // OpenMA: the original hands the children to a null parent when this had
    // none (and crashes); they stay here instead.
    if (detached && parent != nullptr) {
        for (SceneNode* child : m_children) {
            parent->insertChildRaw(child);
            static_cast<SceneNodeBase*>(child)->m_parent = parent;
        }
        m_children.clear();
    }
    return detached;
}

// MA 0x0004e090 SceneNode::DestroyTree
bool SceneNodeBase::destroyTree() {
    for (auto n = static_cast<std::int32_t>(m_children.size()); n > 0; --n)
        m_children.front()->destroyTree();
    detach();
    delete this;
    return true;
}

// MA 0x0004e290 SceneNode::InsertChildRaw
bool SceneNodeBase::insertChildRaw(SceneNode* child) {
    m_children.push_back(child);
    return true;
}

// MA 0x0004e0d0 SceneNode::RemoveChildRaw: searched from the end.
bool SceneNodeBase::removeChildRaw(SceneNode* child) {
    for (auto it = m_children.end(); it != m_children.begin();) {
        --it;
        if (*it == child) {
            m_children.erase(it);
            return true;
        }
    }
    return false;
}

// --- SceneNode: construction ------------------------------------------------------

// MA 0x0004e440 SceneNode::SceneNode (the world sphere's volume is made by
// MA 0x001fa8d0 SphereVolume::SphereVolumeDefault)
SceneNode::SceneNode() : m_serial(++g_nodesMade) {
    m_rotation.setIdentityEuler();
    m_renderState.construct();      // MA 0x0003d530
    m_accumRenderState.construct(); // MA 0x0003d530
}

// MA 0x0004e180 SceneNode::~SceneNode
SceneNode::~SceneNode() {
    notifyObservers(static_cast<std::int32_t>(SceneEvent::Destroyed));
    m_volume.reset(); // its slot 0, the scalar deleting destructor
}

// MA 0x0004b5c0 SceneNode::operator new
void* SceneNode::operator new(std::size_t size) {
    mem::createHeapOnce(g_sceneNodeHeap, 0x7fffffff, "SceneMgr\\SceneNode", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void SceneNode::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0004e740
void SceneNode::setName(std::string_view name) {
    m_name.assign(name);
    m_nameHash = crc32::hashStringNoCase(name);
}

// --- SceneNode: tree --------------------------------------------------------------

// MA 0x0004cc10 SceneNode::AddChild
bool SceneNode::addChild(SceneNode* child) {
    markDirty();
    return SceneNodeBase::addChild(child);
}

// MA 0x0004cc40 SceneNode::Detach
bool SceneNode::detach() {
    markDirty();
    return SceneNodeBase::detach();
}

// MA 0x0004def0 SceneNode::Unlink
bool SceneNode::unlink() {
    markDirty();
    return SceneNodeBase::unlink();
}

// MA 0x0004c0f0 SceneNode::CloneTree
SceneNode* SceneNode::cloneTree() {
    SceneNode* copy = clone();
    if (copy != nullptr) {
        ChildIterator it = 0;
        childBegin(it, kAllChildren);
        for (SceneNode* child = childNext(it, kAllChildren); child != nullptr;
             child = childNext(it, kAllChildren)) {
            SceneNode* childCopy = child->cloneTree();
            if (childCopy == nullptr) {
                copy->destroyTree();
                return nullptr;
            }
            copy->addChild(childCopy);
        }
    }
    return copy;
}

// MA 0x0004e570 SceneNode::Clone
SceneNode* SceneNode::clone() {
    auto* node = new SceneNode();
    if (!node->copyFrom(*this)) {
        node->destroyTree();
        return nullptr;
    }
    return node;
}

// MA 0x0004e640 SceneNode::CopyFrom
bool SceneNode::copyFrom(const SceneNode& other) {
    if (this == &other)
        return true;
    if (&m_name != &other.m_name)
        m_name = other.m_name;
    m_position = other.m_position;
    // The original copies only the flags and the parameters when the source's
    // matrix is dirty (it is rebuilt before any read); the whole object here.
    if (&m_rotation != &other.m_rotation)
        m_rotation = other.m_rotation;
    m_scale = other.m_scale;
    m_flags = other.m_flags;
    m_nameHash = other.m_nameHash;
    m_renderState = other.m_renderState;
    // The volume's slot 1, the copy.
    setBoundingVolume(other.m_volume == nullptr ? nullptr : other.m_volume->clone(), false);
    m_owner = other.m_owner;
    m_flags |= kLocalDirty;
    return true;
}

// MA 0x0004cc70 SceneNode::GetChildCount
std::int32_t SceneNode::childCount(std::int32_t mode) const {
    (void)mode;
    return static_cast<std::int32_t>(m_children.size());
}

// MA 0x0004d2e0 SceneNode::ChildBegin
void SceneNode::childBegin(ChildIterator& it, std::int32_t mode) const {
    (void)mode;
    it = 0;
}

// MA 0x0004d2f0 SceneNode::ChildNext
SceneNode* SceneNode::childNext(ChildIterator& it, std::int32_t mode) const {
    (void)mode;
    if (it >= m_children.size())
        return nullptr;
    return m_children[it++];
}

// --- SceneNode: loading -----------------------------------------------------------

// MA 0x0004c5a0 SceneNode::Load
bool SceneNode::load(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNodeFactory* factory) {
    if (!loadTransform(ini, version))
        return false;
    if (!loadExtra(ini, version))
        return false;
    if (!loadChildren(ini, version, bv, factory))
        return false;
    if (bv != nullptr)
        loadBoundingVolume(*bv);
    return postLoad();
}

// MA 0x0004e780 SceneNode::LoadTransform. A missing or short key fails the
// node (the original's error report, MA 0x00011a10, is compiled out).
bool SceneNode::loadTransform(fmt::IniFile& ini, float version) {
    // Only a version below 2 (ordered) takes the name key: a NaN version
    // takes the section's name, as the original's comparison does.
    if (!(version < 2.0f)) {
        // The node's name is its section's, "[name]".
        if (const auto section = ini.currentSection()) {
            std::string name;
            fmt::scan(*section, " [%[^]]", &name);
            m_name = name;
            m_nameHash = crc32::hashStringNoCase(name);
        }
    } else {
        std::string name;
        if (ini.scan("name", " \"%[^\"]", &name) != 1)
            return false;
        m_name = name;
        m_nameHash = crc32::hashStringNoCase(name);
    }
    Vec3 v;
    if (ini.scan("position", " %f, %f, %f", &v.x, &v.y, &v.z) != 3)
        return false;
    setPosition(v);
    Vec3 axis;
    if (ini.scan("rot_axis", " %f, %f, %f", &axis.x, &axis.y, &axis.z) != 3)
        return false;
    float angle = 0.0f;
    if (ini.scan("rot_angle", " %f", &angle) == 0)
        return false;
    if (math::abs(angle) > 0.0002f) {
        Transform rotation;
        rotation.setAxisAngle(axis, angle);
        setRotation(rotation);
    }
    if (ini.scan("scale", " %f, %f, %f", &v.x, &v.y, &v.z) != 3)
        return false;
    setScale(v);
    return true;
}

// MA 0x0004cef0 SceneNode::LoadChildren: the `child = "x.node"` lines after
// num_children, each a file of its own, then (once no child line is left)
// the next sections of this file.
bool SceneNode::loadChildren(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNodeFactory* factory) {
    std::int32_t count = 0;
    if (ini.scan("num_children", " %i", &count) == 0)
        return false;
    bool childLines = true;
    for (std::int32_t i = 0; i < count; ++i) {
        SceneNode* child = nullptr;
        bool loaded = false;
        std::optional<std::string_view> line;
        if (childLines)
            line = ini.nextKey("child");
        if (line) {
            std::string path;
            fmt::scan(*line, " \"%[^\"]", &path);
            loaded = factory->loadNodeFile(path, &child);
        } else {
            childLines = false;
            loaded = factory->createAndLoad(ini, version, bv, &child);
        }
        if (!loaded)
            return false;
        addChild(child);
    }
    return true;
}

// MA 0x0004cff0 SceneNode::LoadBoundingVolume: the node's "[name]" section
// of the .bv, when there is one.
bool SceneNode::loadBoundingVolume(fmt::IniFile& bv) {
    if (bv.findSection("[" + m_name + "]")) {
        bool collidable = false;
        if (bv.getBool("collidable", collidable)) {
            const std::uint32_t bit = collidable ? 1u : 0u;
            m_flags = (bit << 2) | (m_flags & ~(kCollidable | kCollidableChildren)) | (bit << 3);
        }
        bool covers = false;
        if (bv.getBool("volumecoverschildren", covers))
            m_flags = (m_flags & ~kVolumeCoversChildren) | (covers ? kVolumeCoversChildren : 0u);
        if (std::unique_ptr<BoundingVolume> volume = parseBoundingVolume(bv))
            setBoundingVolume(std::move(volume), false);
    }
    return true;
}

// MA 0x0004db60 SceneNode::ParseBoundingVolume: each "bv = <kind>, ..." line
// of the section; two or more make a compound volume. A line that does not
// parse gives no volume at all.
std::unique_ptr<BoundingVolume> SceneNode::parseBoundingVolume(fmt::IniFile& bv) {
    std::unique_ptr<CompoundVolume> compound;
    std::unique_ptr<BoundingVolume> volume;
    // OpenMA: the volumes made before a bad line are freed (the original
    // leaks them).
    auto failed = [] { return std::unique_ptr<BoundingVolume>(); };
    std::optional<std::string_view> line = bv.findKey("bv");
    if (!line)
        return nullptr;
    while (line) {
        // strtok(", \t"): the first token is the kind; the numbers follow the
        // byte the tokenizer cut.
        const std::string_view value = *line;
        const auto start = value.find_first_not_of(", \t");
        if (start == std::string_view::npos)
            return failed();
        const auto end = value.find_first_of(", \t", start);
        const std::string_view kind = value.substr(start, end == std::string_view::npos ? end : end - start);
        const std::string_view rest =
            end == std::string_view::npos ? std::string_view{} : value.substr(end + 1);
        std::unique_ptr<BoundingVolume> part;
        if (str::iequals(kind, "sphere"))
            part = parseSphere(bv, rest);
        else if (str::iequals(kind, "obb"))
            part = parseObb(bv, rest);
        else
            return failed();
        if (part == nullptr)
            return failed();
        volume = std::move(part);
        line = bv.nextKey("bv");
        if (line && compound == nullptr)
            compound = std::make_unique<CompoundVolume>(); // MA 0x001f8a80
        if (compound != nullptr)
            compound->add(std::move(volume)); // MA 0x001f8bd0 CompoundVolume::Add
    }
    if (compound != nullptr)
        return compound;
    return volume;
}

// MA 0x0004d110 Volume::ParseSphere
std::unique_ptr<BoundingVolume> SceneNode::parseSphere(fmt::IniFile& ini, std::string_view text) {
    (void)ini; // the original's error report (MA 0x00011a10) is compiled out
    Sphere sphere;
    if (fmt::scan(text, " %f, %f, %f, %f", &sphere.center.x, &sphere.center.y, &sphere.center.z,
                  &sphere.radius) != 4)
        return nullptr;
    return std::make_unique<SphereVolume>(sphere); // MA 0x001fa7c0 SphereVolume::SphereVolume
}

// MA 0x0004d9c0 Volume::ParseOBB: the centre, the half extents, then the
// three axis rows, straight into an OBB.
std::unique_ptr<BoundingVolume> SceneNode::parseObb(fmt::IniFile& ini, std::string_view text) {
    (void)ini;
    Obb box;
    if (fmt::scan(text, " %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f", &box.center.x,
                  &box.center.y, &box.center.z, &box.extent.x, &box.extent.y, &box.extent.z, &box.axis[0].x,
                  &box.axis[0].y, &box.axis[0].z, &box.axis[1].x, &box.axis[1].y, &box.axis[1].z,
                  &box.axis[2].x, &box.axis[2].y, &box.axis[2].z) != 15)
        return nullptr;
    return std::make_unique<OBBVolume>(box); // MA 0x001fb320 OBBVolume::OBBVolume
}

// --- SceneNode: transform ----------------------------------------------------------

// MA 0x0004c7d0 SceneNode::SetPosition
void SceneNode::setPosition(const Vec3& position) {
    m_position = position;
    m_flags |= kTransformSet;
    markDirty();
}

// MA 0x0004c800 SceneNode::SetRotation
void SceneNode::setRotation(const Transform& rotation) {
    if (&m_rotation != &rotation)
        m_rotation = rotation;
    m_flags |= kTransformSet;
    markDirty();
}

// MA 0x0004c850 SceneNode::SetScale
void SceneNode::setScale(const Vec3& scale) {
    m_scale = scale;
    const bool unit = m_scale.nearlyEqual(Vec3{1.0f, 1.0f, 1.0f}, 0.0002f);
    m_flags = (m_flags & ~kUnitScale) | (unit ? kUnitScale : 0u);
    markDirty();
}

// MA 0x0004c8d0 SceneNode::SetRenderState
void SceneNode::setRenderState(const MaterialRenderState& state) {
    m_renderState = state;
    markDirty();
}

// MA 0x0004e220 SceneNode::SetPositionV
bool SceneNode::setPositionChecked(const Vec3& position) {
    setPosition(position);
    return true;
}

// MA 0x0004e250 SceneNode::SetRotationV
bool SceneNode::setRotationChecked(const Transform& rotation) {
    setRotation(rotation);
    return true;
}

// MA 0x0004e240 SceneNode::SetScaleV
bool SceneNode::setScaleChecked(const Vec3& scale) {
    setScale(scale);
    return true;
}

// MA 0x0004e230 SceneNode::SetRenderStateV
bool SceneNode::setRenderStateChecked(const MaterialRenderState& state) {
    setRenderState(state);
    return true;
}

// MA 0x0004c540 SceneNode::MarkDirty
void SceneNode::markDirty() {
    if ((m_flags & kLocalDirty) != 0)
        return;
    m_flags |= kLocalDirty;
    for (SceneNode* node = m_parent;
         node != nullptr && (node->m_flags & (kLocalDirty | kDescendantDirty)) == 0; node = node->m_parent)
        node->m_flags |= kDescendantDirty;
}

// MA 0x0004c910 SceneNode::UpdateTransforms
bool SceneNode::updateTransforms(bool force) {
    if ((m_flags & (kLocalDirty | kDescendantDirty)) == 0 && !force)
        return false;
    if (m_parent != nullptr && m_parent->m_parent == nullptr)
        ++g_stats.rootChildren;
    const bool recompute = (m_flags & kLocalDirty) != 0 || force;
    m_flags &= ~(kLocalDirty | kDescendantDirty | kTransformSet);
    if (recompute) {
        ++g_stats.recomputed;
        computeWorldMatrix();
    }
    if (childCount(kActiveChildren) > 0)
        updateChildren(recompute);
    ++g_stats.updated;
    updateBounds();
    if ((m_flags & kDynamic) != 0 && m_parent != nullptr && m_parent->type() == SceneNodeType::Root)
        notifyObservers(static_cast<std::int32_t>(SceneEvent::Moved));
    return true;
}

// MA 0x0004c2b0 SceneNode::UpdateChildren
bool SceneNode::updateChildren(bool force) {
    bool result = force;
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren))
        result = child->updateTransforms(force) || result;
    return result;
}

// MA 0x0004c9d0 SceneNode::ComputeWorldMatrix: world = local x parent world
// (row vectors), the root left out; the accumulated scale and render state.
bool SceneNode::computeWorldMatrix() {
    const Mat44 before = m_world; // OpenMA (frame rate): see keepPreviousWorld
    const bool hadWorld = m_worldComputed;
    const bool identity = (m_rotation.flags() & Transform::kIdentity) != 0;
    if (identity && (m_flags & kUnitScale) != 0) {
        // No rotation and a unit scale: only the position moves the parent's
        // frame.
        if (m_parent != nullptr && m_parent->type() != SceneNodeType::Root) {
            m_world = m_parent->m_world;
            m_world.setRow(3, m_parent->m_world.transformPoint(m_position));
            m_worldScale = m_parent->m_worldScale;
        } else {
            m_world = Mat44::identity();
            m_world.setRow(3, m_position);
            m_worldScale = m_scale;
        }
    } else {
        m_world = m_rotation.matrix();
        if ((m_flags & kUnitScale) == 0)
            m_world.scaleRows(m_scale);
        m_world.setRow(3, m_position);
        m_world.m[3][3] = 1.0f;
        if (m_parent != nullptr) {
            if (m_parent->type() != SceneNodeType::Root) {
                m_world *= m_parent->m_world;
                const Vec3& parentScale = m_parent->m_worldScale;
                m_worldScale = {static_cast<float>(static_cast<X87>(m_scale.x) * parentScale.x),
                                static_cast<float>(static_cast<X87>(m_scale.y) * parentScale.y),
                                static_cast<float>(static_cast<X87>(m_scale.z) * parentScale.z)};
            } else {
                m_worldScale = m_scale;
            }
        }
    }
    m_worldComputed = true;
    keepPreviousWorld(before, hadWorld);
    if (m_parent == nullptr) {
        m_accumRenderState = m_renderState;
        m_worldScale = m_scale;
        return true;
    }
    m_accumRenderState = m_parent->m_accumRenderState;
    m_accumRenderState.merge(m_renderState); // MA 0x0003d570
    return true;
}

// MA 0x0004d1f0 SceneNode::UpdateBounds: the world sphere of the node's own
// volume (or of its world position, radius 0.0002f, without one), then
// merged with the spheres of the active children that have bounds.
bool SceneNode::updateBounds() {
    if ((m_flags & kHasBounds) == 0)
        return true;
    if ((m_flags & kNoVolume) == 0) {
        m_volume->transform(m_world); // slot 2
        m_bounds.bounds() = m_volume->bounds();
    } else {
        m_bounds.bounds().set(worldPosition(), 0.0002f); // MA 0x001fac70 Sphere::Set
    }
    if (!m_children.empty()) {
        ChildIterator it = 0;
        childBegin(it, kActiveChildren);
        for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
             child = childNext(it, kActiveChildren)) {
            if ((child->m_flags & kHasBounds) != 0)
                m_bounds.mergeBounds(child->m_bounds); // MA 0x001fa7a0
        }
    }
    return true;
}

// MA 0x0004c220 SceneNode::GetWorldTransform
Transform SceneNode::worldTransform() const {
    Transform t;
    t.setMatrix(m_world);
    return t;
}

// MA 0x0004c250 SceneNode::GetInverseWorldMatrix
Mat44 SceneNode::inverseWorldMatrix() const {
    Mat44 m = m_world;
    m.invert();
    return m;
}

// --- SceneNode: flags ------------------------------------------------------------------

// MA 0x0004c180 SceneNode::SetVisible
void SceneNode::setVisible(bool visible, std::int32_t both) {
    const std::uint32_t old = m_flags;
    const std::uint32_t bit = visible ? 1u : 0u;
    m_flags = (old & ~kVisible) | bit;
    if (both == 1)
        m_flags = (old & ~(kVisible | kTraverse)) | bit | (bit << 1);
}

// MA 0x0004c1c0 SceneNode::SetCollidable
void SceneNode::setCollidable(bool collidable, std::int32_t both) {
    const std::uint32_t old = m_flags;
    const std::uint32_t bit = collidable ? 1u : 0u;
    m_flags = (old & ~kCollidable) | (bit << 2);
    if (both == 1)
        m_flags = (old & ~(kCollidable | kCollidableChildren)) | (bit << 2) | (bit << 3);
}

// MA 0x0004c310 SceneNode::SetChildrenBoundsFlag
void SceneNode::setChildrenBoundsFlag(bool hasBounds) {
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren)) {
        child->m_flags = (child->m_flags & ~kHasBounds) | (hasBounds ? kHasBounds : 0u);
        child->setChildrenBoundsFlag(hasBounds);
    }
}

// MA 0x0004c390 SceneNode::SetCastShadow
bool SceneNode::setCastShadow(bool casts) {
    m_flags = (m_flags & ~kCastsShadow) | (casts ? kCastsShadow : 0u);
    ChildIterator it = 0;
    childBegin(it, kAllChildren);
    for (SceneNode* child = childNext(it, kAllChildren); child != nullptr;
         child = childNext(it, kAllChildren))
        child->setCastShadow(casts);
    return true;
}

// MA 0x0004c400 SceneNode::SetShadowType
bool SceneNode::setShadowType(std::int32_t type) {
    ChildIterator it = 0;
    childBegin(it, kAllChildren);
    for (SceneNode* child = childNext(it, kAllChildren); child != nullptr;
         child = childNext(it, kAllChildren))
        child->setShadowType(type);
    return true;
}

// MA 0x0004c460
std::int32_t SceneNode::findShadowType() {
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren)) {
        if (const std::int32_t type = child->shadowType(); type != 0)
            return type;
        if (const std::int32_t type = child->findShadowType(); type != 0)
            return type;
    }
    return 0;
}

// MA 0x0004c4d0 SceneNode::SetDynamic
void SceneNode::setDynamic(bool dynamic) {
    m_flags = (m_flags & ~kDynamic) | (dynamic ? kDynamic : 0u);
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren))
        child->setDynamic(dynamic);
}

// MA 0x0004c0d0
bool SceneNode::lacksOwnBounds() const {
    return !((m_flags & kNoVolume) == 0 && (m_flags & kHasBounds) != 0);
}

// --- SceneNode: volumes ----------------------------------------------------------------

// MA 0x0004cd30 SceneNode::SetBoundingVolume
bool SceneNode::setBoundingVolume(std::unique_ptr<BoundingVolume> volume, bool childrenHaveNoBounds) {
    // A different volume replaces the old one, which is deleted.
    if (volume != m_volume)
        m_volume = std::move(volume);
    const std::uint32_t noVolume = m_volume == nullptr ? 1u : 0u;
    m_flags = ((noVolume | 2u) << 10) | (m_flags & ~kNoVolume);
    markDirty();
    setChildrenBoundsFlag(!childrenHaveNoBounds);
    return true;
}

// MA 0x0004cda0 SceneNode::ClearBoundingVolume
void SceneNode::clearBoundingVolume() {
    m_volume.reset();
    m_flags = (m_flags & ~kVolumeSet) | kNoVolume;
    markDirty();
}

// MA 0x0004d680 Volume::ExpandAABB (a SceneNode method in the original that
// does not use its object).
void SceneNode::expandAabb(const BoundingVolume& volume, Vec3& min, Vec3& max) {
    switch (volume.kind()) {
    case VolumeKind::Sphere: {
        const Sphere& s = volume.bounds();
        // The low corner is compared unrounded and stored rounded; the high
        // corner is rounded before the comparison.
        for (int i = 0; i < 3; ++i) {
            const X87 low = static_cast<X87>(s.center[i]) - s.radius;
            if (low < min[i])
                min[i] = static_cast<float>(low);
        }
        for (int i = 0; i < 3; ++i) {
            const float high = static_cast<float>(static_cast<X87>(s.radius) + s.center[i]);
            if (max[i] < high)
                max[i] = high;
        }
        break;
    }
    case VolumeKind::Obb: {
        Vec3 corners[8];
        static_cast<const OBBVolume&>(volume).world().corners(
            corners); // its +0x14 box's slot 0, MA 0x001f71e0
        for (const Vec3& c : corners) {
            for (int i = 0; i < 3; ++i)
                if (c[i] < min[i])
                    min[i] = c[i];
            for (int i = 0; i < 3; ++i)
                if (max[i] < c[i])
                    max[i] = c[i];
        }
        break;
    }
    case VolumeKind::Compound: {
        const auto& compound = static_cast<const CompoundVolume&>(volume);
        const int count = compound.partCount();
        for (int i = 0; i < count; ++i)
            expandAabb(*compound.part(i), min, max); // MA 0x001f8830
        break;
    }
    }
}

// MA 0x0004dae0 SceneNode::AccumulateAABB
void SceneNode::accumulateAabb(Vec3& min, Vec3& max) {
    if ((m_flags & kNoVolume) == 0 && (m_flags & kHasBounds) != 0 && (m_flags & kCollidable) != 0)
        expandAabb(*m_volume, min, max);
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren))
        child->accumulateAabb(min, max);
}

// MA 0x0004dd10 SceneNode::ComputeWorldOBB
Obb SceneNode::computeWorldObb() {
    Vec3 min = worldPosition();
    Vec3 max = worldPosition();
    accumulateAabb(min, max);
    const X87 dx = static_cast<X87>(max.x) - min.x;
    const X87 dy = static_cast<X87>(max.y) - min.y;
    const float dz = static_cast<float>(static_cast<X87>(max.z) - min.z);
    const float ex = static_cast<float>(dx * 0.5f);
    const float ey = static_cast<float>(dy * 0.5f);
    const float ez = static_cast<float>(static_cast<X87>(dz) * 0.5f);
    const Vec3 center{static_cast<float>(static_cast<X87>(min.x) + ex),
                      static_cast<float>(static_cast<X87>(min.y) + ey),
                      static_cast<float>(static_cast<X87>(min.z) + ez)};
    Obb box;
    box.setAxisAligned(center, ex, ey, ez);
    return box;
}

// --- SceneNode: search ----------------------------------------------------------------

// MA 0x0004d310 SceneNode::Find: the query lower-cased (_strlwr) except for
// the hash.
SceneNode* SceneNode::find(std::string_view name, FindMode mode, std::int32_t childMode) {
    if (mode == FindMode::Hash)
        return findRecursive(name, FindMode::Hash, crc32::hashStringNoCase(name), childMode);
    const std::string lower = str::lower(name);
    return findRecursive(lower, mode, 0, childMode);
}

// MA 0x0004cc80 SceneNode::FindRecursive: this, then the children depth
// first.
SceneNode* SceneNode::findRecursive(std::string_view name, FindMode mode, std::uint32_t hash,
                                    std::int32_t childMode) {
    switch (mode) {
    case FindMode::Substring:
        if (m_name.find(name) != std::string::npos)
            return this;
        break;
    case FindMode::Exact:
        if (str::iequals(m_name, name))
            return this;
        break;
    case FindMode::Hash:
        if (hash == m_nameHash)
            return this;
        break;
    }
    ChildIterator it = 0;
    childBegin(it, childMode);
    for (SceneNode* child = childNext(it, childMode); child != nullptr; child = childNext(it, childMode))
        if (SceneNode* found = child->findRecursive(name, mode, hash, childMode))
            return found;
    return nullptr;
}

// MA 0x0004d3a0 SceneNode::FindByHash
SceneNode* SceneNode::findByHash(std::uint32_t hash, std::int32_t childMode) {
    if (hash == m_nameHash)
        return this;
    ChildIterator it = 0;
    childBegin(it, childMode);
    for (SceneNode* child = childNext(it, childMode); child != nullptr; child = childNext(it, childMode))
        if (SceneNode* found = child->findRecursive("", FindMode::Hash, hash, childMode))
            return found;
    return nullptr;
}

// MA 0x0004e3e0 SceneNode::FindAll
std::int32_t SceneNode::findAll(std::string_view name, std::vector<SceneNode*>& out, std::int32_t childMode,
                                FindMode mode) {
    const std::string lower = str::lower(name);
    return collectMatches(lower, out, childMode, mode);
}

// MA 0x0004e2f0 SceneNode::CollectMatches: Exact compares with case here
// (an inline strcmp), the hash mode matches nothing.
std::int32_t SceneNode::collectMatches(std::string_view name, std::vector<SceneNode*>& out,
                                       std::int32_t childMode, FindMode mode) {
    std::int32_t count = 0;
    bool match = false;
    if (mode == FindMode::Substring)
        match = m_name.find(name) != std::string::npos;
    else if (mode == FindMode::Exact)
        match = m_name == name;
    if (match) {
        out.push_back(this);
        count = 1;
    }
    ChildIterator it = 0;
    childBegin(it, childMode);
    for (SceneNode* child = childNext(it, childMode); child != nullptr; child = childNext(it, childMode))
        count += child->collectMatches(name, out, childMode, mode);
    return count;
}

// --- SceneNode: culling and queries ------------------------------------------------------

// MA 0x0004e270 SceneNode::TestFrustum
std::int32_t SceneNode::testFrustum(const Frustum& frustum) {
    return static_cast<std::int32_t>(classifySphere(m_bounds.bounds(), frustum));
}

// MA 0x0004c580 SceneNode::CullTest
std::int32_t SceneNode::cullTest(const Frustum& frustum) {
    if ((m_flags & kHasBounds) == 0)
        return 2;
    return testFrustum(frustum);
}

// MA 0x0004cde0 SceneNode::TestQuerySphere
bool SceneNode::testQuerySphere(const SceneQuery& query, bool fillResult, SceneQueryResult* result) {
    float t = 0.0f;
    const std::int32_t kind = raySphere(queryRay(query), m_bounds.bounds(), &t, nullptr);
    if (kind == 0 || !hitCounts(query.length, t, kind))
        return false;
    if (fillResult) {
        result->leaf = this;
        result->distance = t;
    }
    return true;
}

// MA 0x0004ce40 SceneNode::TestQueryVolume
bool SceneNode::testQueryVolume(const SceneQuery& query, bool fillResult, SceneQueryResult* result) {
    if ((m_flags & kNoVolume) != 0 || (m_flags & kHasBounds) == 0)
        return false;
    Vec3 point;
    Vec3* detail = query.wantDetails && fillResult ? &point : nullptr;
    float t = 0.0f;
    const std::int32_t kind = m_volume->intersectRay(queryRay(query), &t, detail); // slot 5
    if (kind == 0 || !hitCounts(query.length, t, kind))
        return false;
    if (fillResult) {
        result->leaf = this;
        result->distance = t;
        if (query.wantDetails)
            result->point = point;
    }
    return true;
}

// MA 0x0004d410 SceneNode::DispatchQuery: a node that is not collidable
// itself, under a query for collidables, is only a way to its children (its
// sphere decides).
bool SceneNode::dispatchQuery(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    if ((m_flags & kCollidable) == 0 && query.collidablesOnly) {
        if (m_children.empty()) {
            *descend = false;
            return false;
        }
        *descend = testQuerySphere(query, false, &result);
        return false;
    }
    switch (query.type) {
    case 0:
        return queryType0(query, result, descend);
    case 1:
        return queryType1(query, result, descend);
    case 2:
        return queryType2(query, result, descend);
    case 3:
        return queryType3(query, result, descend);
    default:
        return false;
    }
}

// MA 0x0004d4e0 SceneNode::QueryType0: the bounding sphere is the hit.
bool SceneNode::queryType0(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    float t = 0.0f;
    const std::int32_t kind = raySphere(queryRay(query), m_bounds.bounds(), &t, nullptr);
    if (kind == 0 || !hitCounts(query.length, t, kind)) {
        *descend = false;
        return false;
    }
    result.leaf = this;
    result.distance = t;
    *descend = true;
    return true;
}

// MA 0x0004c4c0 SceneNode::QueryType1: as slot 43.
bool SceneNode::queryType1(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    return queryType0(query, result, descend);
}

// MA 0x0004d550 SceneNode::QueryType2: the bounding sphere lets the query
// in, the volume is the hit.
bool SceneNode::queryType2(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    float t = 0.0f;
    const std::int32_t kind = raySphere(queryRay(query), m_bounds.bounds(), &t, nullptr);
    const bool inside = kind != 0 && hitCounts(query.length, t, kind);
    *descend = inside;
    if (!inside)
        return false;
    return testQueryVolume(query, true, &result);
}

// MA 0x0004d5c0 SceneNode::QueryType3: the bounding sphere lets the query
// in; the node itself is never the hit.
bool SceneNode::queryType3(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    (void)result;
    float t = 0.0f;
    const std::int32_t kind = raySphere(queryRay(query), m_bounds.bounds(), &t, nullptr);
    *descend = kind != 0 && hitCounts(query.length, t, kind);
    return false;
}

// MA 0x0004d890 SceneNode::Intersect: this node's test, then (for query
// types above 0 that got in, unless the volume covers the children for types
// below 3) the active children with the query shortened to the nearest hit.
bool SceneNode::intersect(const SceneQuery& query, SceneQueryResult& result) {
    if (!((m_flags & kCollidableChildren) != 0 && (m_flags & kHasBounds) != 0) && query.collidablesOnly)
        return false;
    bool descend = false;
    bool hit = dispatchQuery(query, result, &descend);
    const bool canDescend = descend && query.type > 0;
    const bool done = hit && query.findNearest == 0;
    const bool covered = (m_flags & kVolumeCoversChildren) != 0 && query.type < 3;
    if (!done && !covered && canDescend) {
        SceneQuery shortened = query;
        if (childCount(kActiveChildren) > 0) {
            ChildIterator it = 0;
            childBegin(it, kActiveChildren);
            for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
                 child = childNext(it, kActiveChildren)) {
                if (child->intersect(shortened, result)) {
                    hit = true;
                    if (query.findNearest == 0) {
                        result.node = this;
                        return true;
                    }
                    shortened.length = result.distance;
                }
            }
        }
    }
    if (hit)
        result.node = this;
    return hit;
}

// MA 0x0004d620 SceneNode::RayIntersect
void SceneNode::rayIntersect(const Vec3 (&ray)[2], float* length, SceneNode** hit) {
    SceneQuery query;
    query.initRay(ray, *length); // MA 0x00051f70 SceneQuery::InitRay
    SceneQueryResult result;
    if (intersect(query, result)) {
        if (hit != nullptr)
            *hit = result.leaf;
        *length = result.distance;
    }
}

// --- SceneNode: statistics and frame rate -------------------------------------------------------

SceneNode::Stats& SceneNode::stats() {
    return g_stats;
}

void SceneNode::finishGameFrame() {
    ++g_gameFrame;
}

std::uint32_t SceneNode::gameFrame() {
    return g_gameFrame;
}

void SceneNode::keepPreviousWorld(const Mat44& before, bool hadWorld) {
    if (m_previousFrame == g_gameFrame || (hadWorld && std::memcmp(&before, &m_world, sizeof before) == 0))
        return;
    // The move of the game frame before, when the node moved in it.
    m_previousMove = m_previousFrame + 1 == g_gameFrame && m_previousValid
                         ? (before.row(3) - m_previousWorld.row(3)).length()
                         : 0.0f;
    m_previousFrame = g_gameFrame;
    m_previousWorld = before;
    // A node computed for the first time has no previous matrix to blend
    // from: it is drawn where it is.
    m_previousValid = hadWorld;
}

bool SceneNode::drawsBlended() const {
    if (m_previousFrame + 1 != g_gameFrame || !m_previousValid)
        return false;
    // A projectile gains a few units a frame on 10 to 50 (300 to 1500 units a
    // second); a teleport, a respawn or a node taken again from a pool moves
    // far more than it did the frame before.
    JumpLimits limits;
    limits.distance += kJumpSpeedFactor * m_previousMove;
    return !isJump(m_previousWorld, m_world, limits);
}

bool SceneNode::drawsOnParent() const {
    return m_previousFrame + 1 == g_gameFrame && m_parent != nullptr &&
           m_parent->type() != SceneNodeType::Root && !drawsBlended();
}

void SceneNode::settlePreviousWorld() {
    m_previousFrame = g_gameFrame;
    m_previousWorld = m_world;
    m_previousMove = 0.0f;   // a start, not a move: nothing raises the jump limit
    m_previousValid = false; // nothing to blend from: drawn on its parent
}

Mat44 SceneNode::drawWorld(float alpha) const {
    if (drawsBlended())
        return blendTransform(m_previousWorld, m_world, alpha);
    if (!drawsOnParent())
        return m_world;
    // world = local x parent world (computeWorldMatrix): the local matrix
    // the game frame left, on the parent's drawn matrix. A parent drawn as
    // it is (or one whose matrix has no inverse) leaves the node as it is.
    const Mat44 parentDrawn = m_parent->drawWorld(alpha);
    if (std::memcmp(&parentDrawn, &m_parent->m_world, sizeof parentDrawn) == 0)
        return m_world;
    Mat44 toParent = m_parent->m_world;
    if (toParent.invert() == 0.0)
        return m_world;
    return (m_world * toParent) * parentDrawn;
}

} // namespace ma::engine
