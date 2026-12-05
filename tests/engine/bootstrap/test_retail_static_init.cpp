// The static-initialiser table checked against the user's executable
// (OPENMA_GAME_DATA): every slot of the table at 0x33c850 points at the stub
// StaticInitTable.h names, and every class registration registers the class
// the table says, with its parent and its factory, in that slot. Nothing read
// from the executable is kept.
#include "TestData.h"
#include "engine/bootstrap/StaticInitTable.h"
#include "moe/ClassRegistry.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <cstring>
#include <optional>
#include <string>

using namespace ma;
using namespace ma::engine;

namespace {

// The game source's unpatched executable (default.bak when the disc has it).
const xgfx::XbeImage* gameXbe() {
    static const std::optional<xgfx::XbeImage> xbe = []() -> std::optional<xgfx::XbeImage> {
        const auto* disc = test::gameData();
        const auto* source = test::gameSource();
        if (!disc || !source || source->identityFile.empty())
            return std::nullopt;
        auto bytes = disc->readAll(source->identityFile);
        if (!bytes)
            return std::nullopt;
        return xgfx::XbeImage::parse(std::move(*bytes));
    }();
    return xbe ? &*xbe : nullptr;
}

std::optional<std::uint32_t> u32(const xgfx::XbeImage& xbe, std::uint32_t va) {
    const auto b = xbe.read(va, 4);
    if (b.size() != 4)
        return std::nullopt;
    std::uint32_t v = 0;
    std::memcpy(&v, b.data(), 4); // the Xbox and the test hosts are little-endian
    return v;
}

std::optional<std::uint8_t> u8(const xgfx::XbeImage& xbe, std::uint32_t va) {
    const auto b = xbe.read(va, 1);
    if (b.size() != 1)
        return std::nullopt;
    return static_cast<std::uint8_t>(b[0]);
}

// The NUL-terminated string at va ("" for a null pointer).
std::optional<std::string> cString(const xgfx::XbeImage& xbe, std::uint32_t va) {
    std::string s;
    if (va == 0)
        return s;
    for (std::uint32_t at = va; at < va + 256; ++at) {
        const auto c = u8(xbe, at);
        if (!c)
            return std::nullopt;
        if (*c == 0)
            return s;
        s.push_back(static_cast<char>(*c));
    }
    return std::nullopt;
}

// Where the call instruction at `at` (opcode 0xE8, then a 32-bit displacement
// from the next instruction) goes.
std::optional<std::uint32_t> callTarget(const xgfx::XbeImage& xbe, std::uint32_t at) {
    const auto op = u8(xbe, at);
    const auto rel = u32(xbe, at + 1);
    if (!op || *op != 0xE8 || !rel)
        return std::nullopt;
    return at + 5 + *rel;
}

// The 32-bit operand of the instruction at `at` if its opcode is `opcode`
// (0x68 push of an address, 0xA1 load from one, 0xA3 store to one).
std::optional<std::uint32_t> operand(const xgfx::XbeImage& xbe, std::uint32_t at, std::uint8_t opcode) {
    const auto op = u8(xbe, at);
    if (!op || *op != opcode)
        return std::nullopt;
    return u32(xbe, at + 1);
}

constexpr std::uint32_t kRuntimeClassRegister = 0x0001d670; // RuntimeClass::Register(desc, &idGlobal)
constexpr std::uint32_t kEntityTypeRegister = 0x0006d060;   // EntityType::RegisterThunk(info)

} // namespace

#define REQUIRE_XBE()                                                                                        \
    MA_REQUIRE_GAME_DATA();                                                                                  \
    ASSERT_TRUE(gameXbe()) << "the game source's executable does not read"

TEST(RetailStaticInit, SlotsPointAtTheStubs) {
    REQUIRE_XBE();
    const auto& xbe = *gameXbe();
    for (const StaticInitSlot& s : staticInitTable()) {
        const auto entry = u32(xbe, kStaticInitTableAddress + 4 * static_cast<std::uint32_t>(s.slot));
        ASSERT_TRUE(entry) << s.slot;
        EXPECT_EQ(*entry, s.stub) << "slot " << s.slot;
    }
    // The table ends with slot 378.
    EXPECT_EQ(kStaticInitTableAddress + 4 * kStaticInitSlots, 0x0033ce3cu);
}

// A RuntimeClass stub pushes the id global and the descriptor and calls
// RuntimeClass::Register; the descriptor holds the name (+0), the parent's
// name (+4) and the factory (+8). A MoeClassInfo stub pushes the class info,
// calls EntityType::RegisterThunk, then copies the info's id (+0) into the id
// global; the info holds the name (+0x18), the parent's name (+0x1c) and the
// factory (+0x20). (Object map 2.1, 2.2.)
TEST(RetailStaticInit, ClassRegistrationsMatch) {
    REQUIRE_XBE();
    const auto& xbe = *gameXbe();
    int checked = 0;
    for (const StaticInitSlot& s : staticInitTable()) {
        if (s.kind != SlotKind::RuntimeClass && s.kind != SlotKind::MoeClass)
            continue;
        const moe::ClassInfo* info = moe::findClassByName(familyOf(s.kind), s.name);
        ASSERT_NE(info, nullptr) << s.name;
        std::uint32_t nameAt = 0, parentAt = 0, factoryAt = 0;
        if (s.kind == SlotKind::RuntimeClass) {
            EXPECT_EQ(operand(xbe, s.stub, 0x68), s.idGlobal) << s.name;
            EXPECT_EQ(operand(xbe, s.stub + 5, 0x68), s.desc) << s.name;
            EXPECT_EQ(callTarget(xbe, s.stub + 10), kRuntimeClassRegister) << s.name;
            nameAt = s.desc;
            parentAt = s.desc + 4;
            factoryAt = s.desc + 8;
        } else {
            EXPECT_EQ(operand(xbe, s.stub, 0x68), s.desc) << s.name;
            EXPECT_EQ(callTarget(xbe, s.stub + 5), kEntityTypeRegister) << s.name;
            EXPECT_EQ(operand(xbe, s.stub + 10, 0xA1), s.desc) << s.name;
            EXPECT_EQ(operand(xbe, s.stub + 18, 0xA3), s.idGlobal) << s.name;
            nameAt = s.desc + 0x18;
            parentAt = s.desc + 0x1c;
            factoryAt = s.desc + 0x20;
        }
        const auto namePtr = u32(xbe, nameAt), parentPtr = u32(xbe, parentAt), factory = u32(xbe, factoryAt);
        ASSERT_TRUE(namePtr && parentPtr && factory) << s.name;
        EXPECT_EQ(cString(xbe, *namePtr), std::string(s.name)) << "slot " << s.slot;
        EXPECT_EQ(cString(xbe, *parentPtr), std::string(s.parentName)) << s.name;
        EXPECT_EQ(*factory, info->factory) << s.name;
        ++checked;
    }
    EXPECT_EQ(checked, 246);
}
