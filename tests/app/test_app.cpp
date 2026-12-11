#include "TestData.h"
#include "app/CommandLine.h"
#include "app/Context.h"
#include "app/GameData.h"
#include "app/Settings.h"
#include "engine/render/EmbeddedPrograms.h"
#include "xgfx/XboxD3D.h"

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

namespace {
void putU32(std::vector<std::byte>& out, std::size_t offset, std::uint32_t v) {
    for (std::size_t i = 0; i < 4; ++i)
        out[offset + i] = static_cast<std::byte>(v >> (8 * i));
}
} // namespace

// The game screen's renderer makes the shaders the original passes by
// address from the source's executable: using a source gives the engine its
// executable (without it the particles' program is never made and their
// point sprites draw through the previous FVF, as white squares).
TEST(GameData, UsingASourceGivesTheEngineItsExecutable) {
    const test::TempDir dir("gameexe");
    test::writeMinimalDisc(dir.path());
    // The minimal disc's executable, with one section holding the particle
    // point list's declaration at its address (position, size, colour).
    std::vector<std::byte> xbe = test::makeXbe(vfs::kMechAssaultTitleId, "MechAssault");
    constexpr std::uint32_t kSectionVa = 0x00345000, kDeclaration = 0x00345d54;
    const std::size_t raw = xbe.size();
    xbe.resize(raw + 0x1000);
    putU32(xbe, 0x11C, 1);               // one section
    putU32(xbe, 0x120, 0x10000 + 0x400); // its header, in the mapped headers (after the certificate)
    putU32(xbe, 0x400 + 4, kSectionVa);  // virtual address
    putU32(xbe, 0x400 + 8, 0x1000);      // virtual size
    putU32(xbe, 0x400 + 12, static_cast<std::uint32_t>(raw)); // file offset
    putU32(xbe, 0x400 + 16, 0x1000);                          // file size
    const std::uint32_t tokens[] = {xgfx::D3DVSD_STREAM(0), xgfx::D3DVSD_REG(0, xgfx::D3DVSDT_FLOAT3),
                                    xgfx::D3DVSD_REG(1, xgfx::D3DVSDT_FLOAT1),
                                    xgfx::D3DVSD_REG(2, xgfx::D3DVSDT_D3DCOLOR), xgfx::D3DVSD_END};
    for (std::size_t i = 0; i < std::size(tokens); ++i)
        putU32(xbe, raw + (kDeclaration - kSectionVa) + i * 4, tokens[i]);
    test::writeFile(dir.path() / "default.xbe", xbe);

    SourceCheck r = checkGameSource(dir.path());
    ASSERT_TRUE(r.ok) << r.message;
    engine::setGameExecutable(nullptr);
    {
        Context ctx;
        ctx.useGameSource(std::move(*r.source));
        ASSERT_NE(engine::gameExecutable(), nullptr);
        const std::uint32_t* declaration = engine::embeddedDeclaration(kDeclaration);
        ASSERT_NE(declaration, nullptr);
        EXPECT_EQ(declaration[3], xgfx::D3DVSD_REG(2, xgfx::D3DVSDT_D3DCOLOR));
    }
    // An executable that does not parse leaves the engine without one.
    test::writeFile(dir.path() / "default.xbe", test::makeXbe(vfs::kMechAssaultTitleId, "MechAssault"));
    SourceCheck bad = checkGameSource(dir.path());
    ASSERT_TRUE(bad.ok) << bad.message;
    vfs::Vfs disc;
    ASSERT_TRUE(vfs::mountGameSource(disc, *bad.source));
    std::string error;
    EXPECT_FALSE(useGameExecutable(disc, *bad.source, &error));
    EXPECT_NE(error.find("default.xbe"), std::string::npos) << error;
    EXPECT_EQ(engine::gameExecutable(), nullptr);
}

TEST(GameData, RetailSourceGivesTheEngineTheParticleProgram) {
    MA_REQUIRE_GAME_DATA();
    SourceCheck r = checkGameSource(test::gameSource()->path);
    ASSERT_TRUE(r.ok) << r.message;
    engine::setGameExecutable(nullptr);
    {
        Context ctx;
        ctx.useGameSource(std::move(*r.source));
        // MA 0x00041e90 PointSpriteMesh's program and declaration.
        EXPECT_NE(engine::embeddedVertexProgram(0x00345cb0), nullptr);
        EXPECT_NE(engine::embeddedDeclaration(0x00345d54), nullptr);
    }
    engine::setGameExecutable(nullptr);
}
