#include "engine/scene/AnimationMgr.h"

#include "engine/core/Memory.h"
#include "vfs/StreamIO.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

// MA 0x003683b8: the heap of the Granny runtime's allocations (MA
// 0x000512e0 allocates from it, MA 0x00051300 frees).
mem::Heap* g_animationHeap = nullptr;

// MA 0x00051330: the pose InitGranny makes.
constexpr int kInitialPoseBones = 0x40;

} // namespace

// --- GrannyResource -------------------------------------------------------------------------

// MA 0x00026880
GrannyResource::GrannyResource(AnimationMgr* owner) : CachedResource(owner) {}

// The base's MA 0x000268b0 tells the owner (slot 3).
GrannyResource::~GrannyResource() = default;

AnimationMgr* GrannyResource::manager() const {
    return static_cast<AnimationMgr*>(owner());
}

// MA 0x00058790 (MA 0x000587b0 deleting): the file is freed with the member.
GrannyAnimationResource::~GrannyAnimationResource() = default;

// MA 0x000587d0
bool GrannyAnimationResource::loadResource(const char* name) {
    m_file = manager()->loadGrannyFile(name, true);
    if (m_file == nullptr || m_file->animations.size() != 1)
        return false;
    m_animation = m_file->animations[0];
    return true;
}

// MA 0x000586e0 (MA 0x00058700 deleting)
GrannyModelResource::~GrannyModelResource() = default;

// MA 0x00058720. The original takes a model count below 2 and not 0 (a
// signed test): one model.
bool GrannyModelResource::loadResource(const char* name) {
    m_file = manager()->loadGrannyFile(name, true);
    if (m_file == nullptr || m_file->models.size() != 1)
        return false;
    m_model = m_file->models[0];
    return true;
}

// --- AnimationMgr -------------------------------------------------------------------------

// MA 0x00050f50 AnimationMgr::AnimationMgr
AnimationMgr::AnimationMgr() {
    g_animationHeap = nullptr;
    mem::createHeap(0x7fffffff, "SceneMgr\\Animation", &g_animationHeap);
}

// MA 0x00050fc0, MA 0x00051310 (slot 0)
AnimationMgr::~AnimationMgr() = default;

// MA 0x00051050 AnimationMgr::CreateResource (0x20-byte blocks)
CachedResource* AnimationMgr::createResource(const char* name, std::int32_t type) {
    (void)name;
    if (type == kAnimation)
        return new GrannyAnimationResource(this); // MA 0x00058770
    return new GrannyModelResource(this);         // MA 0x000586b0
}

// MA 0x00050fe0 AnimationMgr::GetAnimation
bool AnimationMgr::getAnimation(std::string_view name, float version, GrannyAnimationResource** out) {
    (void)version;
    bool cached = false;
    GrannyResource* resource =
        static_cast<GrannyResource*>(findOrLoad(std::string(name).c_str(), &cached, kAnimation)); // slot 2
    if (resource == nullptr)
        return false;
    *out = static_cast<GrannyAnimationResource*>(resource);
    return true;
}

// MA 0x00051010 AnimationMgr::GetSkeleton
bool AnimationMgr::getSkeleton(std::string_view name, float version, GrannyModelResource** out) {
    (void)version;
    bool cached = false;
    GrannyResource* resource =
        static_cast<GrannyResource*>(findOrLoad(std::string(name).c_str(), &cached, kModel)); // slot 2
    if (resource == nullptr)
        return false;
    *out = static_cast<GrannyModelResource*>(resource);
    return true;
}

// MA 0x000510f0 AnimationMgr::ComputeBasis (GrannyComputeBasisConversion MA
// 0x00071a00, replaced by ma::model)
void AnimationMgr::computeBasis(const model::FileInfo& info) {
    model::computeMechAssaultBasisConversion(info, m_basis);
    m_basisComputed = true;
}

// MA 0x00051190 AnimationMgr::GetLocalPose
model::LocalPose* AnimationMgr::localPose(int boneCount) {
    // OpenMA: a pose made on demand when InitGranny has not run (the
    // original's GrannyGetLocalPoseBoneCount of a null pose).
    if (m_pose == nullptr || m_pose->boneCount() < boneCount)
        m_pose = std::make_unique<model::LocalPose>(boneCount); // MA 0x00071c10
    return m_pose.get();
}

// MA 0x00051330 AnimationMgr::InitGranny. Granny's allocator (MA 0x000512e0,
// 0x00051300 on the "SceneMgr\Animation" heap) and file reader (MA
// 0x00051220, 0x000511f0, 0x000511c0) are the runtime's; ma::model reads
// through vfs and allocates as C++ does.
bool AnimationMgr::initGranny() {
    if (m_initialised)
        return false;
    m_pose = std::make_unique<model::LocalPose>(kInitialPoseBones);
    m_initialised = true;
    return true;
}

// MA 0x00051370 (named AnimationMgr::ShutdownGranny)
bool AnimationMgr::shutdownGranny() {
    if (!m_initialised)
        return false;
    m_initialised = false;
    return true;
}

// MA 0x00051390 AnimationMgr::LoadGrannyFile. GrannyReadEntireFile (MA
// 0x00071b90) through the file-open callback (MA 0x00051220: a StreamIO
// opened with flags 0x81; MA 0x000511f0 reads it from the start); then
// GrannyGetFileInfo (MA 0x00071bb0) and GrannyTransformFile (MA 0x00071a40).
// OpenMA: a file whose data do not decode fails like one that does not
// open.
std::unique_ptr<model::FileInfo> AnimationMgr::loadGrannyFile(std::string_view name, bool convert) {
    vfs::StreamIO stream;
    if (!stream.open(fileManager(), name, 0x81))
        return nullptr;
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    std::optional<model::FileInfo> info = model::loadFileInfo(bytes);
    if (!info)
        return nullptr;
    auto file = std::make_unique<model::FileInfo>(std::move(*info));
    if (convert) {
        if (!m_basisComputed)
            computeBasis(*file);
        model::transformFile(*file, m_basis);
    }
    return file;
}

} // namespace ma::engine
