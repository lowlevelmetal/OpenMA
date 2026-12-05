// Adapted from OpenMM2 (GPL-3.0-or-later, same author): the test style.
#include "TestData.h"
#include "core/File.h"
#include "core/Ini.h"
#include "core/Log.h"
#include "core/Math.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "core/Version.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

using namespace ma;

TEST(Ini, KeepsOrderCommentsAndUnknownKeys) {
    IniFile ini;
    ini.parse("; settings\n[Display]\nWidth = 1280\nVSync=On\n\n[Other]\nKeep=me\n");
    EXPECT_EQ(ini.getInt("display", "width", 0), 1280); // case-insensitive
    EXPECT_EQ(ini.getString("DISPLAY", "VSYNC"), "On");
    ini.setInt("Display", "Width", 1600);
    ini.setBool("GameData", "New", true);
    const std::string text = ini.serialize();
    EXPECT_NE(text.find("; settings"), std::string::npos);
    EXPECT_NE(text.find("Keep=me"), std::string::npos);
    EXPECT_LT(text.find("[Display]"), text.find("[Other]"));
    IniFile back;
    back.parse(text);
    EXPECT_EQ(back.getInt("Display", "Width", 0), 1600);
    EXPECT_TRUE(back.getBool("GameData", "New", false));
    EXPECT_TRUE(back.remove("Other", "Keep"));
    EXPECT_FALSE(back.get("Other", "Keep"));
}

TEST(File, MemorySubFileAndLittleEndian) {
    std::vector<std::byte> bytes(16);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::byte>(i);
    auto mem = std::make_shared<MemoryFile>(bytes);
    SubFile sub(mem, 4, 8);
    EXPECT_EQ(sub.size(), 8u);
    std::array<std::byte, 4> four{};
    ASSERT_TRUE(sub.readExact(2, four));
    EXPECT_EQ(loadLE<std::uint32_t>(four.data()), 0x09080706u);
    // Reads stop at the window's end.
    std::array<std::byte, 8> eight{};
    EXPECT_EQ(sub.readAt(6, eight), 2u);
}

TEST(File, WritesAtomicallyAndReadsBack) {
    const test::TempDir dir("file");
    const auto path = dir.path() / "sub" / "a.txt";
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    ASSERT_TRUE(file::writeAtomic(path, std::string_view("hello")));
    EXPECT_EQ(file::readText(path).value_or(""), "hello");
    auto os = OsFile::open(path);
    ASSERT_TRUE(os);
    EXPECT_EQ(os->size(), 5u);
    EXPECT_FALSE(file::readBinary(dir.path() / "missing"));
}

TEST(Log, ParsesLevelsAndFeedsSinks) {
    log::Level l{};
    EXPECT_TRUE(log::parseLevel("WARN", l));
    EXPECT_EQ(l, log::Level::Warn);
    EXPECT_FALSE(log::parseLevel("loud", l));
    std::vector<std::string> lines;
    const int id = log::addSink([&](log::Level, std::string_view line) { lines.emplace_back(line); });
    log::error("test: {} {}", "sink", 42);
    log::removeSink(id);
    log::error("test: after removal");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NE(lines[0].find("test: sink 42"), std::string::npos);
}

TEST(Paths, UserFoldersAreOpenMAs) {
    const std::string config = str::lower(str::fromPath(paths::userConfigDir()));
    const std::string data = str::lower(str::fromPath(paths::userDataDir()));
    EXPECT_NE(config.find("openma"), std::string::npos);
    EXPECT_NE(data.find("openma"), std::string::npos);
    EXPECT_FALSE(paths::executableDir().empty());
}

TEST(Version, NamesTheProject) {
    EXPECT_STREQ(kProjectName, "OpenMA");
    EXPECT_EQ(std::string(kProjectVersion), std::to_string(kProjectVersionMajor) + "." +
                                                std::to_string(kProjectVersionMinor) + "." +
                                                std::to_string(kProjectVersionPatch));
}

// The placeholder math follows Direct3D's conventions (core/Math.h).
TEST(Math, RotationsAreLeftHanded) {
    // D3DXMatrixRotationY: +Z (forward) turns towards +X (right) for a positive angle.
    const Vec4 z = Mat44::rotationY(kHalfPi).transform({0, 0, 1, 0});
    EXPECT_NEAR(z.x, 1.0f, 1e-6f);
    EXPECT_NEAR(z.z, 0.0f, 1e-6f);
    // D3DXMatrixRotationX: +Y (up) turns towards +Z for a positive angle.
    const Vec4 y = Mat44::rotationX(kHalfPi).transform({0, 1, 0, 0});
    EXPECT_NEAR(y.z, 1.0f, 1e-6f);
    // Cross product of +X and +Y is +Z in either handedness's algebra.
    EXPECT_EQ(Vec3(1, 0, 0).cross({0, 1, 0}), Vec3(0, 0, 1));
    EXPECT_EQ(Vec3().normalized(), Vec3());
}
