#include "TestData.h"
#include "app/CommandLine.h"
#include "app/Context.h"
#include "app/GameData.h"
#include "app/Settings.h"
#include "core/StringUtil.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/scene/SceneShaders.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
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

// MechAssault's executable header with one section, at 0x20000, holding
// `payload`.
std::vector<std::byte> xbeWithSection(std::string_view payload) {
    std::vector<std::byte> x = test::makeXbe(vfs::kMechAssaultTitleId, "MechAssault");
    const auto put = [&x](std::size_t at, std::uint32_t v) {
        for (std::size_t i = 0; i < 4; ++i)
            x[at + i] = static_cast<std::byte>(v >> (8 * i));
    };
    constexpr std::size_t kHeader = 0x400;
    constexpr std::size_t kData = 0x800;
    put(0x11C, 1);                 // the section count
    put(0x120, 0x10000 + kHeader); // the section headers' address
    put(kHeader + 4, 0x20000);     // the section's address
    put(kHeader + 8, static_cast<std::uint32_t>(payload.size()));
    put(kHeader + 12, kData); // its data in the file
    put(kHeader + 16, static_cast<std::uint32_t>(payload.size()));
    std::memcpy(x.data() + kData, payload.data(), payload.size());
    return x;
}

std::string sectionText(const xgfx::XbeImage& xbe, std::size_t size) {
    const auto bytes = xbe.read(0x20000, size);
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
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

// The vertex programs, declarations and pixel shaders the game's code points
// at in its own .data are read from the source's executable
// (engine/render/EmbeddedPrograms.h): taking a source gives it to the engine,
// default.bak (the original next to a media-patched copy) before
// default.xbe, from a folder and from the disc image alike.
TEST(GameData, TakingASourceGivesTheEngineItsExecutable) {
    const test::TempDir dir("gameexe");
    std::vector<test::DiscFile> files = test::minimalDiscFiles();
    for (test::DiscFile& f : files)
        if (f.path == "default.xbe")
            f.data = xbeWithSection("patched copy");
    files.push_back({"default.bak", xbeWithSection("the original")});
    const auto folder = dir.path() / "disc";
    for (const test::DiscFile& f : files)
        test::writeFile(folder / str::toPath(f.path), f.data);
    const auto image = dir.path() / "MechAssault.iso";
    test::writeFile(image, test::makeXdvdfsImage(files));
    for (const auto& path : {folder, image}) {
        SourceCheck check = checkGameSource(path);
        ASSERT_TRUE(check.ok) << check.message;
        engine::setGameExecutable(nullptr);
        {
            Context ctx;
            ctx.useGameSource(std::move(*check.source));
            const xgfx::XbeImage* xbe = engine::gameExecutable();
            ASSERT_NE(xbe, nullptr) << str::fromPath(path);
            EXPECT_EQ(sectionText(*xbe, 12), "the original");
        }
        engine::setGameExecutable(nullptr);
    }
}

// With the retail disc: once the source is taken, the programs the game
// passes by address are there, among them the shadow volumes' (MA
// 0x000592b0; without it their meshes drew with the previous mesh's FVF over
// their 24-byte vertices, past the end of their buffers) and the point
// sprites' declaration and program (MA 0x00041e90).
TEST(GameData, RetailSourceGivesTheEngineTheGamesPrograms) {
    MA_REQUIRE_GAME_DATA();
    engine::setGameExecutable(nullptr);
    {
        Context ctx;
        ctx.useGameSource(*test::gameSource());
        EXPECT_NE(engine::embeddedVertexProgram(engine::ShadowVolumeShader::kProgram), nullptr);
        EXPECT_NE(engine::embeddedDeclaration(0x00345d54), nullptr);
        EXPECT_NE(engine::embeddedVertexProgram(0x00345cb0), nullptr);
    }
    engine::setGameExecutable(nullptr);
}
