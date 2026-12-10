#pragma once

// The scene's animation manager (vtable 0x2ebdbc, 5 slots, 0x68 bytes,
// constructor MA 0x00050f50; local/re/maps/render.md 8.3, scene.md 7): the
// client of the Granny runtime, which OpenMA replaces with ma::model. It is a
// resource cache (the engine's cache root, vtable 0x31a834) of two resource
// classes made from .gr2 files:
//
//   GrannyAnimationResource (vtable 0x2ec970, type 0): a file holding one
//                            animation (the [animationN] `animation` keys);
//   GrannyModelResource     (vtable 0x2ec950, type 1): a file holding one
//                            model and its skeleton (the `skeleton` key).
//
// Every file is converted on load into the game's coordinate system (right
// -X, up +Y, back +Z, one unit per metre), the conversion computed from the
// first file read (GrannyComputeBasisConversion, GrannyTransformFile). The
// manager also keeps the local pose every animation node samples into,
// grown to the largest skeleton asked for.
//
// The cache root's own functions are not ported yet: its load-by-name (slot
// 1, MA 0x001ff5f0) and removal (slot 3, MA 0x001ff630) are foundation
// functions the plan gives the fmt module, its FindOrLoadByCrc (slot 2, MA
// 0x001ff670) unit G27's, and the resource base (vtable 0x2e97d0, MA
// 0x00026880 ...) the vfs module's. Until they land the manager calls them
// through engine/scene/E10Pending.h; FindOrLoadByCrc finds nothing then, so
// no animation node gets its skeleton.

#include "engine/core/RefCountedResource.h"
#include "model/BasisConversion.h"
#include "model/FileInfo.h"
#include "model/LocalPose.h"

#include <cstdint>
#include <memory>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class AnimationMgr;

// The engine's file resource (vtable 0x2e97d0, 8 slots, slots 4-6 pure;
// MA 0x00026880 its constructor, MA 0x000268b0 its destructor, both the vfs
// module's in the plan): a reference-counted object its cache finds by the
// CRC of its file name. OpenMA keeps the base's fields here, with the Granny
// file both resource classes hold.
class GrannyResource : public RefCountedResource {
public:
    // MA 0x00026880 (the base): no CRC, the owner given, the flag clear.
    explicit GrannyResource(AnimationMgr* owner);
    // MA 0x000586e0 / 0x00058790 (the file freed, GrannyFreeFile), then the
    // base's MA 0x000268b0: the owner forgets the resource (its slot 3).
    ~GrannyResource() override;

    // slot 4: loads the named file (pure in the base).
    virtual bool load(std::string_view name) = 0;
    // slot 5 MA 0x001a9fa0 (an /OPT:ICF "return false")
    virtual bool slot5() { return false; }
    // slot 6 MA 0x0021cca0 (an /OPT:ICF "return false"): the copy the cache
    // asks for when slot 7 says so.
    virtual bool copy(GrannyResource** out) {
        (void)out;
        return false;
    }
    // slot 7 MA 0x00026910: the flag at +0x10 (the cache copies such a
    // resource instead of sharing it).
    virtual bool needsCopy() const { return m_needsCopy; }

    std::uint32_t crc() const { return m_crc; }
    void setCrc(std::uint32_t crc) { m_crc = crc; }
    AnimationMgr* owner() const { return m_owner; }
    const model::FileInfo* file() const { return m_file.get(); }

protected:
    std::uint32_t m_crc = 0;                 // +0x08 (set by the cache)
    AnimationMgr* m_owner = nullptr;         // +0x0c
    bool m_needsCopy = false;                // +0x10
    std::unique_ptr<model::FileInfo> m_file; // +0x14 the Granny file, +0x18 its file info
};

// vtable 0x2ec970 (type 0)
class GrannyAnimationResource : public GrannyResource {
public:
    // MA 0x00058770
    explicit GrannyAnimationResource(AnimationMgr* owner) : GrannyResource(owner) {}
    // slot 0 MA 0x000587b0 (deleting), MA 0x00058790
    ~GrannyAnimationResource() override;
    // slot 4 MA 0x000587d0: the file (AnimationMgr::LoadGrannyFile, converted);
    // true when it has exactly one animation, which it keeps.
    bool load(std::string_view name) override;

    const model::Animation* animation() const { return m_animation; }

private:
    const model::Animation* m_animation = nullptr; // +0x1c
};

// vtable 0x2ec950 (type 1)
class GrannyModelResource : public GrannyResource {
public:
    // MA 0x000586b0
    explicit GrannyModelResource(AnimationMgr* owner) : GrannyResource(owner) {}
    // slot 0 MA 0x00058700 (deleting), MA 0x000586e0
    ~GrannyModelResource() override;
    // slot 4 MA 0x00058720 (MA 0x0005871e is the padding before it): the
    // file, converted; true when it has exactly one model, which it keeps.
    bool load(std::string_view name) override;

    const model::Model* model() const { return m_model; }

private:
    const model::Model* m_model = nullptr; // +0x1c
};

class AnimationMgr {
public:
    // The resource types (CreateResource).
    static constexpr std::int32_t kAnimation = 0;
    static constexpr std::int32_t kModel = 1;

    // MA 0x00050f50 AnimationMgr::AnimationMgr: not initialised, no pose, no
    // conversion yet; the "SceneMgr\Animation" heap made (MA 0x003683b8).
    AnimationMgr();
    // slot 0 MA 0x00051310 (the scalar deleting destructor), MA 0x00050fc0
    // (named AnimationMgr::~AnimationMgr): the pose freed (GrannyFreeLocalPose).
    virtual ~AnimationMgr();
    AnimationMgr(const AnimationMgr&) = delete;
    AnimationMgr& operator=(const AnimationMgr&) = delete;

    // slots 1-3 are the cache root's (MA 0x001ff5f0, 0x001ff670,
    // 0x001ff630), pending (see the file comment).
    // slot 4 MA 0x00051050 AnimationMgr::CreateResource: an animation
    // resource for type 0, a model resource for any other.
    virtual GrannyResource* createResource(std::string_view name, std::int32_t type);

    // MA 0x00050fe0 AnimationMgr::GetAnimation: the cache's resource of type
    // 0 for the name (FindOrLoadByCrc); false when there is none. The
    // version is not used.
    bool getAnimation(std::string_view name, float version, GrannyAnimationResource** out);
    // MA 0x00051010 AnimationMgr::GetSkeleton: the same with type 1.
    bool getSkeleton(std::string_view name, float version, GrannyModelResource** out);
    // MA 0x000510f0 AnimationMgr::ComputeBasis: the conversion from the
    // file's art tool basis to the game's (GrannyComputeBasisConversion with
    // 1 unit per metre, origin 0, right (-1, 0, 0), up (0, 1, 0), back (0,
    // 0, 1)); computed from then on.
    void computeBasis(const model::FileInfo& info);
    // MA 0x00051190 AnimationMgr::GetLocalPose: the shared pose, made anew
    // (GrannyNewLocalPose) when it has fewer bones than asked for.
    model::LocalPose* localPose(int boneCount);
    // MA 0x00051330 AnimationMgr::InitGranny: the first time, Granny's
    // allocator and file reader (OpenMA: none to set) and a pose of 64 bones;
    // false when it was initialised already.
    bool initGranny();
    // MA 0x00051370 (named AnimationMgr::ShutdownGranny): false when it was
    // not initialised; the pose stays.
    bool shutdownGranny();
    // MA 0x00051390 AnimationMgr::LoadGrannyFile: the whole file (the
    // file-reader callbacks MA 0x00051220 ... open it with StreamIO flags
    // 0x81) and its file info; with `convert`, transformed into the game's
    // basis (computed from this file when it is the first).
    std::unique_ptr<model::FileInfo> loadGrannyFile(std::string_view name, bool convert);

    // OpenMA: the file manager the Granny files are read through (the
    // original's FileManager singleton); the scene manager gives it.
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

    bool initialised() const { return m_initialised; }
    std::uint32_t unknown08() const { return m_unknown08; }
    bool basisComputed() const { return m_basisComputed; }
    const model::BasisConversion& basis() const { return m_basis; }

private:
    bool m_initialised = false;               // +0x04
    std::uint32_t m_unknown08 = 0;            // +0x08 (only the constructor writes it)
    std::unique_ptr<model::LocalPose> m_pose; // +0x0c
    bool m_basisComputed = false;             // +0x10
    model::BasisConversion m_basis;           // +0x14 affine, +0x20 linear, +0x44 inverse
    vfs::FileManager* m_files = nullptr;      // OpenMA
};

} // namespace ma::engine
