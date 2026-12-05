// The model module on every retail .gr2 file (OPENMA_GAME_DATA): each
// distinct file parses with a matching CRC and decodes; every animation
// samples without NaN at many times; samples at the knots equal the spline
// through the controls (the end controls exactly at the clamped ends, a
// constant curve's control always); the game's pipeline (basis conversion,
// model instance, controls, local pose) runs on every skeleton with every
// animation made for it.
#include "RetailArchives.h"
#include "SplineReference.h"
#include "model/BasisConversion.h"
#include "model/Curve.h"
#include "model/FileInfo.h"
#include "model/ModelInstance.h"

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <set>

namespace ma::model {
namespace {

struct Loaded {
    std::string where;
    Gr2File file;
    FileInfo info;
};

// Every distinct retail .gr2, parsed and decoded once per test process.
const std::vector<Loaded>& retail() {
    static const std::vector<Loaded> files = [] {
        std::vector<Loaded> out;
        std::string error;
        auto raw = test::distinctRetailFiles(".gr2", error);
        EXPECT_TRUE(error.empty()) << error;
        for (auto& f : raw) {
            auto file = Gr2File::parse(f.bytes, &error);
            EXPECT_TRUE(file) << f.where << ": " << error;
            if (!file)
                continue;
            auto info = readFileInfo(*file, &error);
            EXPECT_TRUE(info) << f.where << ": " << error;
            if (info)
                out.push_back({f.where, std::move(*file), std::move(*info)});
        }
        return out;
    }();
    return files;
}

bool finite(std::span<const float> v) {
    return std::ranges::all_of(v, [](float f) { return std::isfinite(f); });
}

TEST(Gr2Retail, EveryDistinctFileParsesWithAMatchingCrc) {
    MA_REQUIRE_GAME_DATA_FOLDER();
    std::string error;
    const auto raw = test::distinctRetailFiles(".gr2", error);
    ASSERT_TRUE(error.empty()) << error;
    EXPECT_EQ(raw.size(), 325u);
    int animationFiles = 0;
    int skeletonFiles = 0;
    std::map<std::string, int> exporters;
    for (const auto& f : raw) {
        const auto file = Gr2File::parse(f.bytes, &error);
        ASSERT_TRUE(file) << f.where << ": " << error;
        EXPECT_TRUE(file->crcMatches()) << f.where;
        const Gr2Header& h = file->header();
        EXPECT_EQ(h.version, 6u) << f.where;
        EXPECT_EQ(h.typeTag, kGr2TypeTag) << f.where;
        EXPECT_EQ(h.headerSize, 0x160u) << f.where;
        EXPECT_EQ(h.totalSize, f.bytes.size()) << f.where;
        ASSERT_EQ(h.sectionCount, 6u) << f.where;
        for (const Gr2Section& s : file->sections()) {
            EXPECT_EQ(s.compression, 0u) << f.where;
            EXPECT_EQ(s.expandedSize, s.dataSize) << f.where;
        }
        const auto info = readFileInfo(*file, &error);
        ASSERT_TRUE(info) << f.where << ": " << error;
        ASSERT_TRUE(info->artToolInfo) << f.where;
        EXPECT_EQ(info->artToolInfo->name, "3D Studio MAX") << f.where;
        ASSERT_TRUE(info->exporterInfo) << f.where;
        ++exporters[info->exporterInfo->name];
        EXPECT_EQ(info->meshCount + info->textureCount + info->materialCount, 0) << f.where;
        if (info->animations.size() == 1 && info->skeletons.empty())
            ++animationFiles;
        else if (info->skeletons.size() == 1 && info->models.size() == 1 && info->animations.empty())
            ++skeletonFiles;
        else
            ADD_FAILURE() << f.where << ": neither one animation nor one skeleton and model";
    }
    EXPECT_EQ(animationFiles, 309);
    EXPECT_EQ(skeletonFiles, 16);
    EXPECT_EQ(exporters["Granny Standard Exporter, SDK version 2.1.0.3"], 241);
    EXPECT_EQ(exporters["Granny Standard Exporter, SDK version 2.1.0.5"], 84);
}

// The curve formats the retail animations use: none, constant (one knot) and
// degree 2 with one control per knot, knots from 0 to the duration.
TEST(Gr2Retail, CurveFormats) {
    MA_REQUIRE_GAME_DATA_FOLDER();
    std::map<std::string, int> formats;
    std::size_t fewestKnots = 1000;
    for (const Loaded& l : retail()) {
        for (const Animation* a : l.info.animations) {
            ASSERT_TRUE(a);
            for (const TrackGroup* g : a->trackGroups) {
                ASSERT_TRUE(g);
                EXPECT_TRUE(g->scalarTracks.empty());
                EXPECT_FALSE(g->periodicLoop);
                EXPECT_EQ(g->accumulationFlags, 0);
                for (const TransformTrack& t : g->transformTracks) {
                    for (const auto& [kind, c] :
                         {std::pair<const char*, const Curve*>{"position", &t.position},
                          {"orientation", &t.orientation},
                          {"scale/shear", &t.scaleShear}}) {
                        std::string f = std::string(kind) + " ";
                        if (c->knots.empty()) {
                            EXPECT_TRUE(c->controls.empty()) << l.where;
                            f += "none";
                        } else if (c->knots.size() == 1) {
                            f += "constant";
                        } else {
                            f += "degree " + std::to_string(c->degree);
                            fewestKnots = std::min(fewestKnots, c->knots.size());
                            EXPECT_EQ(c->knots.front(), 0.0f) << l.where;
                            EXPECT_EQ(c->knots.back(), a->duration) << l.where;
                            EXPECT_TRUE(std::ranges::is_sorted(c->knots)) << l.where;
                        }
                        ++formats[f];
                    }
                }
            }
        }
    }
    for (const auto& [f, n] : formats)
        std::printf("  %-24s %d\n", f.c_str(), n);
    std::set<std::string> kinds;
    for (const auto& [f, n] : formats)
        kinds.insert(f);
    EXPECT_EQ(kinds, (std::set<std::string>{"orientation constant", "orientation degree 2",
                                            "orientation none", "position constant", "position degree 2",
                                            "position none", "scale/shear constant", "scale/shear none"}));
    EXPECT_GE(fewestKnots, 3u);
}

void checkCurve(const std::string& where, const Curve& c, int dim, float duration, int& checked) {
    if (c.knots.empty())
        return;
    std::array<float, 9> out{};
    if (c.knots.size() == 1) {
        for (float t : {0.0f, duration * 0.5f, duration}) {
            ASSERT_TRUE(sampleCurve(c, dim, false, false, t, out)) << where;
            for (int k = 0; k < dim; ++k)
                EXPECT_EQ(out[static_cast<std::size_t>(k)], c.controls[static_cast<std::size_t>(k)]) << where;
        }
        ++checked;
        return;
    }
    // Many times, every loop pattern: finite and the spline. (Orientations
    // are not all of unit length: the exported controls are not, and the
    // runtime renormalises with one Newton step only.)
    for (int pattern = 0; pattern < 4; ++pattern) {
        const bool before = pattern & 1;
        const bool after = pattern & 2;
        for (int s = 0; s <= 16; ++s) {
            const float t = duration * static_cast<float>(s) / 16.0f;
            ASSERT_TRUE(sampleCurve(c, dim, before, after, t, out)) << where;
            ASSERT_TRUE(finite(std::span(out).first(static_cast<std::size_t>(dim)))) << where << " at " << t;
            const auto want = test::splineReference(c, dim, before, after, t);
            for (int k = 0; k < dim; ++k)
                EXPECT_NEAR(out[static_cast<std::size_t>(k)], want[static_cast<std::size_t>(k)],
                            1e-5 * std::max(1.0, std::abs(want[static_cast<std::size_t>(k)])))
                    << where << " at " << t;
        }
        // At every knot: the spline through the controls.
        for (float t : c.knots) {
            ASSERT_TRUE(sampleCurve(c, dim, before, after, t, out)) << where;
            const auto want = test::splineReference(c, dim, before, after, t);
            for (int k = 0; k < dim; ++k)
                EXPECT_NEAR(out[static_cast<std::size_t>(k)], want[static_cast<std::size_t>(k)],
                            1e-5 * std::max(1.0, std::abs(want[static_cast<std::size_t>(k)])))
                    << where << " at knot " << t;
        }
    }
    // The clamped ends are exactly the end controls; orientations after the
    // renormalisation step q (3 - |q|^2) / 2, which the exported
    // quaternions (not all of unit length) do go through.
    auto endControl = [&c, dim](std::size_t first) {
        std::array<float, 9> e{};
        const float* p = c.controls.data() + first;
        double s = 1.0;
        if (dim == 4)
            s = (3.0 - (((double{p[0]} * p[0] + double{p[1]} * p[1]) + double{p[2]} * p[2]) +
                        double{p[3]} * p[3])) *
                0.5;
        for (std::size_t k = 0; k < static_cast<std::size_t>(dim); ++k)
            e[k] = dim == 4 ? static_cast<float>(s * p[k]) : p[k];
        return e;
    };
    ASSERT_TRUE(sampleCurve(c, dim, false, false, c.knots.front(), out));
    EXPECT_EQ(out, endControl(0)) << where;
    ASSERT_TRUE(sampleCurve(c, dim, false, false, c.knots.back(), out));
    EXPECT_EQ(out, endControl(c.controls.size() - static_cast<std::size_t>(dim))) << where;
    ++checked;
}

TEST(Gr2Retail, EveryAnimationSamplesAndMatchesItsKeys) {
    MA_REQUIRE_GAME_DATA_FOLDER();
    int checked = 0;
    for (const Loaded& l : retail()) {
        for (const Animation* a : l.info.animations) {
            EXPECT_GT(a->duration, 0.0f) << l.where;
            for (const TrackGroup* g : a->trackGroups)
                for (const TransformTrack& t : g->transformTracks) {
                    const std::string where = l.where + " " + g->name + "/" + t.name;
                    checkCurve(where + " position", t.position, kPositionDimension, a->duration, checked);
                    checkCurve(where + " orientation", t.orientation, kOrientationDimension, a->duration,
                               checked);
                    checkCurve(where + " scale/shear", t.scaleShear, kScaleShearDimension, a->duration,
                               checked);
                }
        }
    }
    EXPECT_GT(checked, 9000);
}

// As the game does it (AnimationMgr, AnimNode): the basis conversion from
// the first file loaded, applied to every file; an instance of each
// skeleton's model; every animation with a track group for that model
// played looping, its clock advanced, the pose sampled.
TEST(Gr2Retail, TheGamePipelineRunsOnEverySkeleton) {
    MA_REQUIRE_GAME_DATA_FOLDER();
    std::string error;
    auto raw = test::distinctRetailFiles(".gr2", error);
    ASSERT_TRUE(error.empty()) << error;
    std::vector<FileInfo> infos;
    std::vector<std::string> names;
    BasisConversion conversion;
    for (const auto& f : raw) {
        auto info = loadFileInfo(f.bytes, &error);
        ASSERT_TRUE(info) << error;
        if (infos.empty()) {
            ASSERT_TRUE(computeMechAssaultBasisConversion(*info, conversion));
        }
        transformFile(*info, conversion);
        infos.push_back(std::move(*info));
        names.push_back(f.where);
    }
    EXPECT_EQ(conversion.linear, (Mat3{-1, 0, 0, 0, 0, 1, 0, -1, 0}));

    int played = 0;
    for (std::size_t s = 0; s < infos.size(); ++s) {
        if (infos[s].models.size() != 1)
            continue;
        const Model& model = *infos[s].models[0];
        ASSERT_TRUE(model.skeleton);
        const int bones = static_cast<int>(model.skeleton->bones.size());
        for (const Bone& b : model.skeleton->bones) {
            EXPECT_TRUE(finite(b.transform.position) && finite(b.transform.orientation)) << names[s];
            EXPECT_TRUE(finite(b.inverseWorldTransform)) << names[s];
        }
        for (std::size_t a = 0; a < infos.size(); ++a) {
            if (infos[a].animations.size() != 1)
                continue;
            const Animation& anim = *infos[a].animations[0];
            ModelInstance instance(model);
            auto control = playControlledAnimation(1.0f, anim, instance);
            if (!control)
                continue;
            control->setLoopCount(0);
            control->easeIn(0.1f, false);
            LocalPose pose(bones);
            const AnimationBinding& binding = instance.bindings().front();
            for (int step = 0; step <= 12; ++step) {
                const float clock = 1.0f + static_cast<float>(step) * anim.duration / 5.0f;
                instance.setClock(clock);
                instance.sampleAnimations(0, bones, pose);
                for (int b = 0; b < bones; ++b) {
                    const Transform* t = pose.transform(b);
                    ASSERT_TRUE(t);
                    ASSERT_TRUE(finite(t->position) && finite(t->orientation))
                        << names[a] << " on " << names[s] << " bone " << b << " at " << clock;
                }
                if (control->effectiveWeight() != 1.0)
                    continue; // still easing in
                // At full weight, a bone one track drives holds that track's
                // sample exactly.
                bool before = false, after = false;
                control->loopState(before, after);
                const auto& tracks = binding.trackGroup->transformTracks;
                for (std::size_t i = 0; i < tracks.size(); ++i) {
                    const int bone = binding.trackBones[i];
                    if (bone < 0 || bone >= bones || pose.entry(bone).count != 1)
                        continue;
                    ASSERT_EQ(pose.entry(bone).weight, 1.0f);
                    Transform want;
                    const float local = control->clampedLocalClock();
                    if (!tracks[i].position.knots.empty())
                        sampleCurve(tracks[i].position, 3, before, after, local, want.position);
                    if (!tracks[i].orientation.knots.empty())
                        sampleCurve(tracks[i].orientation, 4, before, after, local, want.orientation);
                    EXPECT_EQ(pose.transform(bone)->position, want.position)
                        << names[a] << " " << tracks[i].name;
                    EXPECT_EQ(pose.transform(bone)->orientation, want.orientation)
                        << names[a] << " " << tracks[i].name;
                }
            }
            ++played;
        }
    }
    EXPECT_GE(played, 309);
}

} // namespace
} // namespace ma::model
