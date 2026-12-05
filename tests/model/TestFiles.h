#pragma once

// A small Granny file shaped like the retail ones (a granny_file_info with
// art tool info, a skeleton, a model and an animation), for the model tests.

#include "Gr2Builder.h"

#include <cmath>

namespace ma::test {

using model::MemberType;

// The animation's orientation track: degree 2, knots 0, 1/3, 2/3, 1 and
// rotations about +Z of 0, 30, 60 and 90 degrees.
inline std::vector<float> testOrientationKnots() {
    return {0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f};
}
inline std::vector<float> testOrientationControls() {
    std::vector<float> c;
    for (int i = 0; i < 4; ++i) {
        const double half = (static_cast<double>(i) * 30.0) * 3.14159265358979323846 / 360.0;
        c.insert(c.end(),
                 {0.0f, 0.0f, static_cast<float>(std::sin(half)), static_cast<float>(std::cos(half))});
    }
    return c;
}

struct TestFile {
    std::vector<std::byte> bytes;
    std::uint32_t rootType = 0;
    std::uint32_t curveType = 0; // the curve type, for tests that make more curves
};

inline TestFile makeTestFile() {
    Gr2Builder b;
    using M = Gr2Builder::Member;
    const std::uint32_t real32 = b.type({M{MemberType::Real32, "Real32", {}, 0}});
    const std::uint32_t curve =
        b.type({M{MemberType::Int32, "Degree", {}, 0}, M{MemberType::ReferenceToArray, "Knots", real32, 0},
                M{MemberType::ReferenceToArray, "Controls", real32, 0}});
    const std::uint32_t transformTrack =
        b.type({M{MemberType::String, "Name", {}, 0}, M{MemberType::Inline, "PositionCurve", curve, 0},
                M{MemberType::Inline, "OrientationCurve", curve, 0},
                M{MemberType::Inline, "ScaleShearCurve", curve, 0}});
    const std::uint32_t trackGroup = b.type(
        {M{MemberType::String, "Name", {}, 0},
         M{MemberType::ReferenceToArray, "TransformTracks", transformTrack, 0},
         M{MemberType::Transform, "InitialPlacement", {}, 0},
         M{MemberType::Int32, "AccumulationFlags", {}, 0}, M{MemberType::Real32, "LoopTranslation", {}, 3}});
    const std::uint32_t animation =
        b.type({M{MemberType::String, "Name", {}, 0}, M{MemberType::Real32, "Duration", {}, 0},
                M{MemberType::Real32, "TimeStep", {}, 0},
                M{MemberType::ArrayOfReferences, "TrackGroups", trackGroup, 0}});
    const std::uint32_t bone =
        b.type({M{MemberType::String, "Name", {}, 0}, M{MemberType::Int32, "ParentIndex", {}, 0},
                M{MemberType::Transform, "Transform", {}, 0},
                M{MemberType::Real32, "InverseWorldTransform", {}, 16}});
    const std::uint32_t skeleton =
        b.type({M{MemberType::String, "Name", {}, 0}, M{MemberType::ReferenceToArray, "Bones", bone, 0}});
    const std::uint32_t model =
        b.type({M{MemberType::String, "Name", {}, 0}, M{MemberType::Reference, "Skeleton", skeleton, 0},
                M{MemberType::Transform, "InitialPlacement", {}, 0}});
    const std::uint32_t artTool = b.type(
        {M{MemberType::String, "FromArtToolName", {}, 0}, M{MemberType::Int32, "ArtToolMajorRevision", {}, 0},
         M{MemberType::Int32, "ArtToolMinorRevision", {}, 0}, M{MemberType::Real32, "UnitsPerMeter", {}, 0},
         M{MemberType::Real32, "Origin", {}, 3}, M{MemberType::Real32, "RightVector", {}, 3},
         M{MemberType::Real32, "UpVector", {}, 3}, M{MemberType::Real32, "BackVector", {}, 3}});
    const std::uint32_t root = b.type({M{MemberType::Reference, "ArtToolInfo", artTool, 0},
                                       M{MemberType::String, "FromFileName", {}, 0},
                                       M{MemberType::ArrayOfReferences, "Skeletons", skeleton, 0},
                                       M{MemberType::ArrayOfReferences, "Models", model, 0},
                                       M{MemberType::ArrayOfReferences, "Animations", animation, 0}});

    // Transform: flags, position, orientation, scale/shear (68 bytes).
    auto transform = [&b](std::uint32_t at, std::uint32_t flags, std::initializer_list<float> pos,
                          std::initializer_list<float> quat) {
        b.u32(at, flags);
        b.floats(at + 4, pos);
        b.floats(at + 0x10, quat);
        b.floats(at + 0x20, {1, 0, 0, 0, 1, 0, 0, 0, 1});
    };

    const std::uint32_t art = b.alloc(0x40);
    b.stringMember(art, "3D Studio MAX");
    b.i32(art + 4, 4);
    b.f32(art + 0xC, 1.0f);
    b.floats(art + 0x1C, {1, 0, 0, 0, 0, 1, 0, -1, 0});

    // Skeleton "skel": "root" at (1, 2, 3), "arm" below it.
    const std::uint32_t bones = b.alloc(2 * 0x8C);
    b.stringMember(bones, "root");
    b.i32(bones + 4, -1);
    transform(bones + 8, 1, {1, 2, 3}, {0, 0, 0, 1});
    b.stringMember(bones + 0x8C, "Arm");
    b.i32(bones + 0x8C + 4, 0);
    transform(bones + 0x8C + 8, 0, {0, 0, 0}, {0, 0, 0, 1});
    for (std::uint32_t k = 0; k < 2; ++k)
        b.floats(bones + 0x8C * k + 0x4C, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -1, -2, -3, 1});
    const std::uint32_t skel = b.alloc(12);
    b.stringMember(skel, "skel");
    b.i32(skel + 4, 2);
    b.pointer(skel + 8, bones);

    const std::uint32_t mdl = b.alloc(8 + 0x44);
    b.stringMember(mdl, "Mech");
    b.pointer(mdl + 4, skel);
    transform(mdl + 8, 0, {0, 0, 0}, {0, 0, 0, 1});

    // Track group "MECH" (names match without regard to case): "arm" with a
    // constant position and the degree-2 orientation, and "nobone", whose
    // bone the skeleton lacks.
    const std::uint32_t tracks = b.alloc(2 * 64);
    b.stringMember(tracks, "arm");
    b.floatArray(tracks + 4 + 4, {0.0f});
    b.floatArray(tracks + 4 + 12, {0.5f, 0.0f, 0.0f});
    b.i32(tracks + 24, 2);
    b.floatArray(tracks + 24 + 4, testOrientationKnots());
    b.floatArray(tracks + 24 + 12, testOrientationControls());
    b.stringMember(tracks + 64, "nobone");
    b.floatArray(tracks + 64 + 4 + 4, {0.0f});
    b.floatArray(tracks + 64 + 4 + 12, {9.0f, 9.0f, 9.0f});
    const std::uint32_t group = b.alloc(12 + 0x44 + 4 + 12);
    b.stringMember(group, "MECH");
    b.i32(group + 4, 2);
    b.pointer(group + 8, tracks);
    transform(group + 12, 0, {0, 0, 0}, {0, 0, 0, 1});
    const std::uint32_t groupRefs = b.alloc(4);
    b.pointer(groupRefs, group);

    const std::uint32_t anim = b.alloc(20);
    b.stringMember(anim, "walk");
    b.f32(anim + 4, 1.0f);
    b.f32(anim + 8, 1.0f / 30.0f);
    b.i32(anim + 12, 1);
    b.pointer(anim + 16, groupRefs);

    auto refs = [&b](std::uint32_t target) {
        const std::uint32_t at = b.alloc(4);
        b.pointer(at, target);
        return at;
    };
    const std::uint32_t obj = b.alloc(4 + 4 + 8 + 8 + 8);
    b.pointer(obj, art);
    b.stringMember(obj + 4, "test.max");
    b.i32(obj + 8, 1);
    b.pointer(obj + 12, refs(skel));
    b.i32(obj + 16, 1);
    b.pointer(obj + 20, refs(mdl));
    b.i32(obj + 24, 1);
    b.pointer(obj + 28, refs(anim));
    return {b.build(root, obj), root, curve};
}

} // namespace ma::test
