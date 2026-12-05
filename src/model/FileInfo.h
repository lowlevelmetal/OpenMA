#pragma once

// Typed views of a Granny file: granny_file_info and what MechAssault uses
// from it (art tool and exporter info, skeletons, models, track groups and
// animations), decoded from a Gr2File through its type tree. Members are
// found by name, as the runtime's type conversion does for a file whose type
// tag differs from its own (MA 0x725f0, 0x76670), so the decoding does not
// depend on the retail layout; a member a file lacks takes its default.
//
// The decoded objects own their data. Cross references (a model's skeleton,
// an animation's track groups) point at objects owned by the same FileInfo;
// an object referenced twice in the file is decoded once and referenced
// twice, as the runtime's pointers are. The root arrays keep the file's
// order and length: a null reference stays a nullptr entry.

#include "model/Gr2File.h"
#include "model/Transform.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::model {

struct ArtToolInfo {
    std::string name;
    std::int32_t majorRevision = 0;
    std::int32_t minorRevision = 0;
    float unitsPerMeter = 1.0f;
    Vec3 origin{};
    Vec3 rightVector{1.0f, 0.0f, 0.0f};
    Vec3 upVector{0.0f, 1.0f, 0.0f};
    Vec3 backVector{0.0f, 0.0f, 1.0f};
};

struct ExporterInfo {
    std::string name;
    std::int32_t majorRevision = 0;
    std::int32_t minorRevision = 0;
    std::int32_t customization = 0;
    std::int32_t buildNumber = 0;
};

struct Bone {
    std::string name;
    std::int32_t parentIndex = -1;                 // -1 for a root
    Transform transform;                           // local transform (relative to the parent)
    std::array<float, 16> inverseWorldTransform{}; // row-major, translation in row 3
};

struct Skeleton {
    std::string name;
    std::vector<Bone> bones;
};

struct Model {
    std::string name;
    Skeleton* skeleton = nullptr;
    Transform initialPlacement;
};

// granny_curve as this Granny version stores it: a B-spline of the given
// degree with one control per knot. Its dimension (3 for a position, 4 for
// an orientation quaternion, 9 for a scale/shear matrix, 1 for a scalar) is
// given by where it is used; controls hold knots.size() * dimension floats.
// No knots means the curve is absent (the sampler uses the identity); one
// knot means a constant.
struct Curve {
    std::int32_t degree = 0;
    std::vector<float> knots;
    std::vector<float> controls;
};

// The curve dimensions of a transform track's three curves.
inline constexpr int kPositionDimension = 3;
inline constexpr int kOrientationDimension = 4;
inline constexpr int kScaleShearDimension = 9;

struct TransformTrack {
    std::string name;  // the bone it animates
    Curve position;    // dimension 3
    Curve orientation; // dimension 4
    Curve scaleShear;  // dimension 9
};

struct ScalarTrack {
    std::string name;
    Curve valueCurve; // dimension 1
};

struct TextTrackEntry {
    float timeStamp = 0.0f;
    std::string text;
};

struct TextTrack {
    std::string name;
    std::vector<TextTrackEntry> entries;
};

struct PeriodicLoop {
    float radius = 0.0f;
    float dAngle = 0.0f;
    float dZ = 0.0f;
    Vec3 basisX{};
    Vec3 basisY{};
    Vec3 axis{};
};

struct TrackGroup {
    std::string name; // the model it animates
    std::vector<ScalarTrack> scalarTracks;
    std::vector<TransformTrack> transformTracks;
    std::vector<TextTrack> textTracks;
    Transform initialPlacement;
    std::int32_t accumulationFlags = 0;
    Vec3 loopTranslation{};
    std::optional<PeriodicLoop> periodicLoop;
};

struct Animation {
    std::string name;
    float duration = 0.0f;
    float timeStep = 0.0f;
    // Not a member of this Granny version's granny_animation (later versions
    // added it); 1 when the file has none, as in every retail file.
    float oversampling = 1.0f;
    std::vector<TrackGroup*> trackGroups; // nullptr for a null reference
};

struct FileInfo {
    FileInfo() = default;
    FileInfo(const FileInfo&) = delete;
    FileInfo& operator=(const FileInfo&) = delete;
    FileInfo(FileInfo&&) = default;
    FileInfo& operator=(FileInfo&&) = default;

    std::optional<ArtToolInfo> artToolInfo;
    std::optional<ExporterInfo> exporterInfo;
    std::string fromFileName;
    // Counted, not decoded: MechAssault uses Granny for animation only and
    // no retail file has any of these.
    std::int32_t textureCount = 0;
    std::int32_t materialCount = 0;
    std::int32_t vertexDataCount = 0;
    std::int32_t triTopologyCount = 0;
    std::int32_t meshCount = 0;

    // The root's arrays, in the file's order (nullptr for a null reference).
    std::vector<Skeleton*> skeletons;
    std::vector<Model*> models;
    std::vector<TrackGroup*> trackGroups;
    std::vector<Animation*> animations;

    // Every decoded object, including those reached only through another
    // (a skeleton only a model refers to, say).
    struct Storage {
        std::vector<std::unique_ptr<Skeleton>> skeletons;
        std::vector<std::unique_ptr<Model>> models;
        std::vector<std::unique_ptr<TrackGroup>> trackGroups;
        std::vector<std::unique_ptr<Animation>> animations;
    } storage;
};

// Decodes the root object (MA 0x71bb0 GrannyGetFileInfo -> 0x725f0). Fails
// when a member has an unexpected type, a reference leads outside the file,
// a curve's controls do not match its knots or a curve of more than one
// knot has a degree outside 0..3 (which the runtime's evaluators, MA
// 0x743e0, refuse).
std::optional<FileInfo> readFileInfo(const Gr2File& file, std::string* error = nullptr);

// Gr2File::parse then readFileInfo (GrannyReadEntireFile plus
// GrannyGetFileInfo).
std::optional<FileInfo> loadFileInfo(std::span<const std::byte> bytes, std::string* error = nullptr);

// MA 0x79170 Granny::granny_memory::fn_79170 (with 0x79160 lowering
// 'A'..'Z'): equality ignoring ASCII case, which is how the runtime matches
// bone, model and track group names. (The runtime also takes two null
// names as equal; decoded names are never null.)
bool namesEqualNoCase(std::string_view a, std::string_view b);

// MA 0x71ca0 GrannyFindBoneByName -> 0x72300 Granny::granny_misc::fn_72300:
// true with `index` set to the first bone of that name. When there is none,
// false with `index` set to the bone count (the runtime's loop leaves it
// there); a null skeleton returns false and leaves `index` alone.
bool findBoneByName(const Skeleton* skeleton, std::string_view name, int& index);

// MA 0x72810 Granny::granny_file_info::fn_72810: the first of the
// animation's track groups named after the model; false (index = the count)
// when there is none. A null track group does not match (the runtime would
// read through it).
bool findTrackGroupForModel(const Animation& animation, std::string_view modelName, int& index);

} // namespace ma::model
