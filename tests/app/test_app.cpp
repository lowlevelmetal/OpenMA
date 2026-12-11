#include "TestData.h"
#include "app/CommandLine.h"
#include "app/Context.h"
#include "app/GameData.h"
#include "app/Settings.h"
#include "engine/render/EmbeddedPrograms.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <fstream>
#include <vector>

using namespace ma;
using namespace ma::app;

namespace {
CommandLine parse(std::vector<const char*> args) {
    args.insert(args.begin(), "openma");
    return parseCommandLine(static_cast<int>(args.size()), const_cast<char**>(args.data()));
}
void touch(const std::filesystem::path& p) {
    std::ofstream(p) << "x";
}
} // namespace

TEST(CommandLine, ParsesOpenMAOptions) {
    const CommandLine cl = parse({"--backend", "opengl", "--windowed", "--width", "800", "--frames", "3",
                                  "--screenshot", "a.png", "--source", "/x"});
    EXPECT_TRUE(cl.error.empty()) << cl.error;
    EXPECT_EQ(cl.backend.value_or(""), "opengl");
    EXPECT_EQ(cl.fullscreen, false);
    EXPECT_EQ(cl.width, 800);
    EXPECT_EQ(cl.frames, 3);
    EXPECT_EQ(cl.screenshot.value_or(""), "a.png");
    EXPECT_EQ(cl.source.value_or(""), "/x");
    EXPECT_EQ(parse({"--check-source", "/y"}).action, CommandLine::Action::CheckSource);
}

TEST(CommandLine, RejectsBadInput) {
    EXPECT_FALSE(parse({"--backend", "d3d"}).error.empty());
    EXPECT_FALSE(parse({"--width", "-3"}).error.empty());
    EXPECT_FALSE(parse({"--frames"}).error.empty());
    EXPECT_FALSE(parse({"--no-such-option"}).error.empty());
}

// The original's own switches (one dash) go to the game's command line, in
// order (the launch data's "cmd", boot.md 5).
TEST(CommandLine, PassesTheOriginalsSwitchesToTheGame) {
    const CommandLine cl = parse({"-m:\"Mission01\"", "--windowed", "-timelimit:90"});
    EXPECT_TRUE(cl.error.empty()) << cl.error;
    EXPECT_EQ(cl.gameArgs, (std::vector<std::string>{"-m:\"Mission01\"", "-timelimit:90"}));
    EXPECT_EQ(cl.gameArguments(), "-m:\"Mission01\" -timelimit:90");
    EXPECT_EQ(cl.fullscreen, false);
}

TEST(GameData, AcceptsAFolderOfTheDiscsFiles) {
    const test::TempDir dir("gamedata");
    EXPECT_FALSE(checkGameSource(dir.path()).ok);
    test::writeMinimalDisc(dir.path());
    // The Xbox matches names without regard to case.
    std::filesystem::rename(dir.path() / "default.xbe", dir.path() / "DEFAULT.XBE");
    std::filesystem::rename(dir.path() / "Common.mgf", dir.path() / "Common.bak");
    const SourceCheck partial = checkGameSource(dir.path());
    EXPECT_FALSE(partial.ok);
    ASSERT_TRUE(partial.source);
    EXPECT_EQ(partial.source->missing, std::vector<std::string>{"Common.mgf"});
    std::filesystem::rename(dir.path() / "Common.bak", dir.path() / "COMMON.MGF");
    const SourceCheck full = checkGameSource(dir.path());
    EXPECT_TRUE(full.ok) << full.message;
    EXPECT_EQ(full.source->kind, GameSource::Kind::DiscFolder);
    ASSERT_TRUE(full.source->files);
    EXPECT_TRUE(full.source->files->exists("audio/sfx.d1bank"));
    EXPECT_FALSE(checkGameSource(dir.path() / "missing").ok);
}

// The setup screen and --source take the disc image itself.
TEST(GameData, AcceptsTheDiscImage) {
    const test::TempDir dir("gameimage");
    test::writeFile(dir.path() / "MechAssault.iso", test::makeXdvdfsImage(test::minimalDiscFiles()));
    const SourceCheck r = checkGameSource(dir.path() / "MechAssault.iso");
    EXPECT_TRUE(r.ok) << r.message;
    ASSERT_TRUE(r.source);
    EXPECT_EQ(r.source->kind, GameSource::Kind::DiscImage);
    ASSERT_TRUE(r.source->files);
    EXPECT_TRUE(r.source->files->exists("Audio/SFX.d1Bank"));
}

TEST(GameData, RefusesAFileThatIsNoDiscImage) {
    const test::TempDir dir("gameimage");
    touch(dir.path() / "MechAssault.iso");
    const SourceCheck r = checkGameSource(dir.path() / "MechAssault.iso");
    EXPECT_FALSE(r.ok);
    EXPECT_NE(r.message.find("disc image"), std::string::npos) << r.message;
}

TEST(Settings, RoundTripsAndKeepsOtherSections) {
    const test::TempDir dir("settings");
    const auto path = dir.path() / "openma.ini";
    {
        std::ofstream(path) << "[Controls]\nKey.A=Space\n";
    }
    Settings s;
    s.load(path);
    s.gameSource = "/games/ma";
    ASSERT_TRUE(s.save(path));
    Settings back;
    back.load(path);
    EXPECT_EQ(back.gameSource, "/games/ma");
    EXPECT_EQ(back.ini.getString("Controls", "Key.A"), "Space");
}

// The retail data, when OPENMA_GAME_DATA names it (the disc image or a folder).
TEST(GameData, RetailSourceChecks) {
    MA_REQUIRE_GAME_DATA();
    const SourceCheck r = checkGameSource(test::gameSource()->path);
    EXPECT_TRUE(r.ok) << r.message;
}

// The original's renderer points at vertex programs and pixel shaders in its
// own .data; the ported one reads them from the source's executable by
// address. Taking a game source hands the engine that executable, read as
// data from the source (default.bak first, as the source was identified):
// without it the terrain's DETAIL_BLENDED material has no pixel shader and
// draws black, and the particles and shadows have no vertex programs.
TEST(GameData, TakingASourceGivesTheEngineItsExecutable) {
    const test::TempDir dir("gameexe");
    test::writeMinimalDisc(dir.path());
    auto bak = test::makeXbe(vfs::kMechAssaultTitleId, "MechAssault");
    bak[test::kXbeDataOffset] = std::byte{0xab};
    test::writeFile(dir.path() / "default.bak", bak);
    SourceCheck check = checkGameSource(dir.path());
    ASSERT_TRUE(check.ok) << check.message;
    ASSERT_EQ(check.source->identityFile, "default.bak");

    engine::setGameExecutable(nullptr);
    {
        Context ctx;
        ctx.useGameSource(std::move(*check.source));
        const xgfx::XbeImage* xbe = engine::gameExecutable();
        ASSERT_NE(xbe, nullptr);
        const auto data = xbe->read(test::kXbeDataAddress, 1);
        ASSERT_EQ(data.size(), 1u);
        EXPECT_EQ(data[0], std::byte{0xab}) << "read from default.bak, not default.xbe";

        // The disc image alike; a source that names no executable leaves the
        // engine without one (not with the previous source's).
        const test::TempDir imageDir("gameexeimage");
        test::writeFile(imageDir.path() / "MechAssault.iso", test::makeXdvdfsImage(test::minimalDiscFiles()));
        SourceCheck image = checkGameSource(imageDir.path() / "MechAssault.iso");
        ASSERT_TRUE(image.ok) << image.message;
        ctx.useGameSource(std::move(*image.source));
        ASSERT_NE(engine::gameExecutable(), nullptr);
        EXPECT_EQ(engine::gameExecutable()->read(test::kXbeDataAddress, 1)[0], std::byte{0});

        GameSource none;
        std::string error;
        EXPECT_EQ(readGameExecutable(ctx.disc, none, &error), nullptr);
        EXPECT_FALSE(error.empty());
        ctx.useGameSource(none);
        EXPECT_EQ(engine::gameExecutable(), nullptr);
    }
    engine::setGameExecutable(nullptr);
}

// On the retail source the engine finds every program the game embeds.
TEST(GameData, RetailExecutableHoldsTheGamesPrograms) {
    MA_REQUIRE_GAME_DATA();
    engine::setGameExecutable(nullptr);
    {
        Context ctx;
        ctx.useGameSource(*test::gameSource());
        const xgfx::XbeImage* xbe = engine::gameExecutable();
        ASSERT_NE(xbe, nullptr);
        for (const auto& p : xgfx::kEmbeddedVertexPrograms)
            EXPECT_NE(engine::embeddedVertexProgram(p.address), nullptr) << std::hex << p.address;
        for (const std::uint32_t d : xgfx::kEmbeddedDeclarations)
            EXPECT_NE(engine::embeddedDeclaration(d), nullptr) << std::hex << d;
        for (const auto& p : xgfx::kEmbeddedPixelShaders) {
            std::string error;
            EXPECT_TRUE(xgfx::loadEmbeddedPixelShader(*xbe, p.address, &error)) << error;
        }
    }
    engine::setGameExecutable(nullptr);
}
