// The .gr2 container reader, the type tree, the walker and the typed views,
// on files built in memory (the retail files are covered by
// test_gr2_retail.cpp).
#include "TestFiles.h"
#include "model/FileInfo.h"
#include "model/Gr2File.h"

#include <gtest/gtest.h>

#include <cstring>

namespace ma::model {
namespace {

using test::Gr2Builder;
using test::makeTestFile;

TEST(Gr2File, ParsesHeaderSectionsAndRelocations) {
    const auto f = makeTestFile();
    std::string error;
    const auto file = Gr2File::parse(f.bytes, &error);
    ASSERT_TRUE(file) << error;
    EXPECT_EQ(file->header().version, 6u);
    EXPECT_EQ(file->header().typeTag, kGr2TypeTag);
    EXPECT_EQ(file->header().sectionCount, 6u);
    EXPECT_EQ(file->header().totalSize, f.bytes.size());
    EXPECT_TRUE(file->crcMatches());
    EXPECT_GT(file->relocationCount(), 0u);
    EXPECT_EQ(file->rootType(), (Gr2Ref{0, f.rootType}));
}

TEST(Gr2File, CrcMismatchIsNotAnError) {
    auto f = makeTestFile();
    f.bytes.back() ^= std::byte{0x40};
    const auto file = Gr2File::parse(f.bytes);
    ASSERT_TRUE(file);
    EXPECT_FALSE(file->crcMatches());
}

TEST(Gr2File, ReadsTheTypeTree) {
    const auto f = makeTestFile();
    const auto file = Gr2File::parse(f.bytes);
    ASSERT_TRUE(file);
    std::vector<Gr2Member> ms;
    ASSERT_TRUE(file->members(file->rootType(), ms));
    ASSERT_EQ(ms.size(), 5u);
    EXPECT_EQ(ms[0].type, MemberType::Reference);
    EXPECT_EQ(ms[0].name, "ArtToolInfo");
    EXPECT_TRUE(ms[0].referenceType);
    EXPECT_EQ(ms[4].type, MemberType::ArrayOfReferences);
    EXPECT_EQ(ms[4].name, "Animations");
    EXPECT_EQ(file->typeSize(file->rootType()), 32u);
    // A curve: Int32 + two ReferenceToArray.
    EXPECT_EQ(file->typeSize({0, f.curveType}), 20u);

    const auto fs = fields(*file, {file->rootObject(), file->rootType()});
    ASSERT_EQ(fs.size(), 5u);
    EXPECT_EQ(fs[2].at.offset - fs[0].at.offset, 8u);
    EXPECT_EQ(fs[4].at.offset - fs[0].at.offset, 24u);
    EXPECT_EQ(file->string(fs[1].at), "test.max");
    EXPECT_TRUE(findField(*file, {file->rootObject(), file->rootType()}, "Models"));
    EXPECT_FALSE(findField(*file, {file->rootObject(), file->rootType()}, "models"));
}

TEST(Gr2File, MemberTypeNamesAndSizes) {
    EXPECT_EQ(memberTypeName(MemberType::ReferenceToVariantArray), "ReferenceToVariantArrayMember");
    EXPECT_EQ(memberUnitSize(MemberType::Transform), 0x44u);
    EXPECT_EQ(memberUnitSize(MemberType::Inline), 0u);
    EXPECT_EQ(memberTypeName(static_cast<MemberType>(99)), "?");
}

TEST(Gr2File, WalkerVisitsEveryObjectOnce) {
    const auto f = makeTestFile();
    const auto file = Gr2File::parse(f.bytes);
    ASSERT_TRUE(file);
    struct Counter : Gr2Visitor {
        int members = 0;
        int objects = 0;
        int seen = 0;
        bool member(int, const Gr2Field&) override {
            ++members;
            return true;
        }
        void object(int, const Gr2Object&, std::size_t, bool wasSeen) override {
            ++objects;
            seen += wasSeen;
        }
    } counter;
    std::string error;
    ASSERT_TRUE(walk(*file, {file->rootObject(), file->rootType()}, counter, &error)) << error;
    EXPECT_GT(counter.members, 30);
    EXPECT_GT(counter.objects, 10);
    // The model's skeleton is the one the Skeletons array refers to.
    EXPECT_GE(counter.seen, 1);
}

TEST(Gr2File, DecodesTheFileInfo) {
    const auto f = makeTestFile();
    std::string error;
    const auto info = loadFileInfo(f.bytes, &error);
    ASSERT_TRUE(info) << error;
    ASSERT_TRUE(info->artToolInfo);
    EXPECT_EQ(info->artToolInfo->name, "3D Studio MAX");
    EXPECT_EQ(info->artToolInfo->majorRevision, 4);
    EXPECT_EQ(info->artToolInfo->upVector, (Vec3{0, 0, 1}));
    EXPECT_EQ(info->artToolInfo->backVector, (Vec3{0, -1, 0}));
    EXPECT_FALSE(info->exporterInfo);
    EXPECT_EQ(info->fromFileName, "test.max");

    ASSERT_EQ(info->skeletons.size(), 1u);
    const Skeleton& s = *info->skeletons[0];
    EXPECT_EQ(s.name, "skel");
    ASSERT_EQ(s.bones.size(), 2u);
    EXPECT_EQ(s.bones[0].parentIndex, -1);
    EXPECT_EQ(s.bones[0].transform.flags, 1u);
    EXPECT_EQ(s.bones[0].transform.position, (Vec3{1, 2, 3}));
    EXPECT_EQ(s.bones[1].name, "Arm");
    EXPECT_EQ(s.bones[1].inverseWorldTransform[12], -1.0f);

    ASSERT_EQ(info->models.size(), 1u);
    EXPECT_EQ(info->models[0]->name, "Mech");
    EXPECT_EQ(info->models[0]->skeleton, info->skeletons[0]);
    EXPECT_EQ(info->storage.skeletons.size(), 1u);

    ASSERT_EQ(info->animations.size(), 1u);
    const Animation& a = *info->animations[0];
    EXPECT_EQ(a.name, "walk");
    EXPECT_EQ(a.duration, 1.0f);
    EXPECT_EQ(a.oversampling, 1.0f);
    ASSERT_EQ(a.trackGroups.size(), 1u);
    const TrackGroup& g = *a.trackGroups[0];
    EXPECT_EQ(g.name, "MECH");
    ASSERT_EQ(g.transformTracks.size(), 2u);
    const TransformTrack& t = g.transformTracks[0];
    EXPECT_EQ(t.position.knots.size(), 1u);
    EXPECT_EQ(t.position.controls, (std::vector<float>{0.5f, 0.0f, 0.0f}));
    EXPECT_EQ(t.orientation.degree, 2);
    EXPECT_EQ(t.orientation.knots, test::testOrientationKnots());
    EXPECT_EQ(t.orientation.controls, test::testOrientationControls());
    EXPECT_TRUE(t.scaleShear.knots.empty());
}

TEST(Gr2File, FindsBonesAndTrackGroupsByNameWithoutCase) {
    const auto f = makeTestFile();
    const auto info = loadFileInfo(f.bytes);
    ASSERT_TRUE(info);
    int index = -7;
    EXPECT_TRUE(findBoneByName(info->skeletons[0], "ARM", index));
    EXPECT_EQ(index, 1);
    EXPECT_FALSE(findBoneByName(info->skeletons[0], "leg", index));
    EXPECT_EQ(index, 2); // the bone count, as the runtime leaves it
    index = -7;
    EXPECT_FALSE(findBoneByName(nullptr, "arm", index));
    EXPECT_EQ(index, -7);
    EXPECT_TRUE(findTrackGroupForModel(*info->animations[0], "mech", index));
    EXPECT_EQ(index, 0);
    EXPECT_TRUE(namesEqualNoCase("joint_WORLD", "JOINT_world"));
    EXPECT_FALSE(namesEqualNoCase("joint", "joint_"));
    // Only 'A'..'Z' fold: '@' and '`' differ.
    EXPECT_FALSE(namesEqualNoCase("@", "`"));
}

TEST(Gr2File, RejectsWhatTheRuntimeRejects) {
    const auto good = makeTestFile().bytes;
    std::string error;
    auto bad = good;
    bad[0] = std::byte{0};
    EXPECT_FALSE(Gr2File::parse(bad, &error));
    EXPECT_NE(error.find("magic"), std::string::npos);

    bad = good;
    bad[0x14] = std::byte{1}; // header format
    EXPECT_FALSE(Gr2File::parse(bad, &error));

    bad = good;
    bad[0x20] = std::byte{7}; // revision
    EXPECT_FALSE(Gr2File::parse(bad, &error));

    bad = good;
    bad[0x58] = std::byte{1}; // section 0 compressed
    EXPECT_FALSE(Gr2File::parse(bad, &error));
    EXPECT_NE(error.find("compressed"), std::string::npos);

    // The byte-swapped magic is recognised and refused.
    static constexpr std::uint8_t kSwapped[16] = {0xCA, 0xB0, 0x67, 0xB8, 0x0F, 0xB1, 0x6D, 0xF8,
                                                  0x7E, 0x8C, 0x72, 0x84, 0x1E, 0x00, 0x19, 0x5E};
    bad = good;
    std::memcpy(bad.data(), kSwapped, 16);
    EXPECT_FALSE(Gr2File::parse(bad, &error));
    EXPECT_NE(error.find("big-endian"), std::string::npos);
}

TEST(Gr2File, ATypeContainingItselfHasNoSize) {
    Gr2Builder b;
    const std::uint32_t t = b.alloc(64);
    b.u32(t, static_cast<std::uint32_t>(MemberType::Inline));
    b.stringMember(t + 4, "Self");
    b.pointer(t + 8, t);
    const std::uint32_t obj = b.alloc(16);
    const auto bytes = b.build(t, obj);
    const auto file = Gr2File::parse(bytes);
    ASSERT_TRUE(file);
    EXPECT_FALSE(file->typeSize({0, t}));
    std::string error;
    EXPECT_TRUE(fields(*file, {file->rootObject(), file->rootType()}, &error).empty());
    EXPECT_FALSE(error.empty());
    EXPECT_FALSE(readFileInfo(*file));
}

TEST(Gr2File, HugeArrayCountsAreRefused) {
    Gr2Builder b;
    using M = Gr2Builder::Member;
    const std::uint32_t empty = b.type({});
    const std::uint32_t root = b.type({M{MemberType::ReferenceToArray, "Things", empty, 0}});
    const std::uint32_t obj = b.alloc(8);
    b.i32(obj, 0x7FFFFFFF);
    b.pointer(obj + 4, obj);
    const auto file = Gr2File::parse(b.build(root, obj));
    ASSERT_TRUE(file);
    const auto fs = fields(*file, {file->rootObject(), file->rootType()});
    ASSERT_EQ(fs.size(), 1u);
    std::vector<Gr2Object> out;
    EXPECT_FALSE(referencedObjects(*file, fs[0], out));
    EXPECT_TRUE(out.empty());
}

TEST(Gr2File, NullEntriesOfReferenceArraysKeepTheirPlace) {
    Gr2Builder b;
    using M = Gr2Builder::Member;
    const std::uint32_t skel = b.type({M{MemberType::String, "Name", {}, 0}});
    const std::uint32_t root = b.type({M{MemberType::ArrayOfReferences, "Skeletons", skel, 0}});
    const std::uint32_t s = b.alloc(4);
    b.stringMember(s, "second");
    const std::uint32_t refs = b.alloc(8);
    b.pointer(refs + 4, s); // the first stays null
    const std::uint32_t obj = b.alloc(8);
    b.i32(obj, 2);
    b.pointer(obj + 4, refs);
    std::string error;
    const auto info = loadFileInfo(b.build(root, obj), &error);
    ASSERT_TRUE(info) << error;
    ASSERT_EQ(info->skeletons.size(), 2u);
    EXPECT_EQ(info->skeletons[0], nullptr);
    ASSERT_NE(info->skeletons[1], nullptr);
    EXPECT_EQ(info->skeletons[1]->name, "second");
}

// Every prefix and many corrupted copies of a valid file: the reader, the
// walker and the decoder must fail cleanly or succeed, never crash.
TEST(Gr2File, MalformedInputNeverCrashes) {
    const auto good = makeTestFile().bytes;
    struct Quiet : Gr2Visitor {};
    auto exercise = [](std::span<const std::byte> bytes) {
        std::string error;
        const auto file = Gr2File::parse(bytes, &error);
        if (!file)
            return;
        Quiet q;
        walk(*file, {file->rootObject(), file->rootType()}, q, &error);
        (void)readFileInfo(*file, &error);
    };
    for (std::size_t n = 0; n <= good.size(); ++n)
        exercise(std::span(good).first(n));
    std::uint32_t seed = 12345;
    auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    for (int round = 0; round < 3000; ++round) {
        auto bad = good;
        const int flips = 1 + static_cast<int>(next() % 4);
        for (int i = 0; i < flips; ++i)
            bad[next() % bad.size()] = static_cast<std::byte>(next());
        exercise(bad);
    }
}

} // namespace
} // namespace ma::model
