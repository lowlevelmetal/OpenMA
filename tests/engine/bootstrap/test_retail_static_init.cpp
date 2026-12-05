// The static-initialiser table checked against the user's executable
// (OPENMA_GAME_DATA): every slot of the table at 0x33c850 points at the stub
// StaticInitTable.h names, and every class registration registers the class
// the table says, with its parent and its factory, in that slot. Nothing read
// from the executable is kept.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticInitTable.h"
#include "engine/bootstrap/StaticObjects.h"
#include "moe/ClassRegistry.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <cstring>
#include <map>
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
constexpr std::uint32_t kMgTimerCtor = 0x000241c0;          // mgTimer::mgTimer(start)
constexpr std::uint32_t kMTRandomCtor = 0x001f71c0;         // MTRandom::MTRandom()
constexpr std::uint32_t kMeasureCycles = 0x0002cff0;        // Cpu::MeasureCyclesPerSecond

// The address operand of the instruction at `at` if it begins with `opcode` and
// the ModRM byte `modrm` (an absolute address: mod 00, r/m 101).
std::optional<std::uint32_t> memOperand(const xgfx::XbeImage& xbe, std::uint32_t at, std::uint8_t opcode,
                                        std::uint8_t modrm) {
    const auto op = u8(xbe, at);
    const auto m = u8(xbe, at + 1);
    if (!op || *op != opcode || !m || *m != modrm)
        return std::nullopt;
    return u32(xbe, at + 2);
}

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

// Unit B01's own static initialisers (engine/bootstrap/StaticObjects.h)
// construct what StaticObjects says, at the addresses its comments cite: each
// stopwatch stub runs mgTimer::mgTimer(false) on its timer, each MT19937 stub
// MTRandom::MTRandom on its stream, slot 10 stores 1.0 / the measured rate as
// a double, slot 9 stores the time-stamp counter twice. Every initialiser
// registerB01 adds is checked.
TEST(RetailStaticInit, B01ObjectsMatch) {
    REQUIRE_XBE();
    const auto& xbe = *gameXbe();
    // The object each constructor slot constructs (MA addresses).
    std::map<int, std::uint32_t> object = {
        {28, 0x00367510}, {29, 0x00367548},  {30, 0x00367578},  {31, 0x003675a8},  {32, 0x003675d8},
        {34, 0x003679c8}, {296, 0x003893a0}, {297, 0x003893d0}, {377, 0x005254c8},
    };
    for (int i = 0; i < 7; ++i)
        object[11 + i] = 0x003663a8u + 0x30u * static_cast<std::uint32_t>(i);

    Registry r;
    statics::addStaticInitialisers(r);
    int checked = 0;
    for (const StaticInitialiser& init : r.staticInitialisers()) {
        const std::uint32_t stub = init.stub;
        if (init.slot == 9) {
            // RDTSC; push the atexit routine; the counter into 0x33d8e0 and 0x33d900.
            EXPECT_EQ(u8(xbe, stub), 0x0F);
            EXPECT_EQ(u8(xbe, stub + 1), 0x31);
            EXPECT_EQ(operand(xbe, stub + 7, 0xA3), 0x0033d8e0u);
            EXPECT_EQ(memOperand(xbe, stub + 12, 0x89, 0x15), 0x0033d8e4u);
            EXPECT_EQ(operand(xbe, stub + 18, 0xA3), 0x0033d900u);
            EXPECT_EQ(memOperand(xbe, stub + 23, 0x89, 0x15), 0x0033d904u);
        } else if (init.slot == 10) {
            // call Cpu::MeasureCyclesPerSecond; FDIVR m64 [1.0]; FSTP m64 [0x365388].
            EXPECT_EQ(callTarget(xbe, stub), kMeasureCycles);
            const auto one = memOperand(xbe, stub + 5, 0xDC, 0x3D);
            ASSERT_TRUE(one);
            const auto bytes = xbe.read(*one, 8);
            ASSERT_EQ(bytes.size(), 8u);
            double value = 0.0;
            std::memcpy(&value, bytes.data(), 8);
            EXPECT_EQ(value, 1.0);
            EXPECT_EQ(memOperand(xbe, stub + 11, 0xDD, 0x1D), 0x00365388u);
        } else if (init.slot == 34 || init.slot == 377) {
            // mov ecx, stream; call MTRandom::MTRandom.
            ASSERT_TRUE(object.contains(init.slot));
            EXPECT_EQ(operand(xbe, stub, 0xB9), object[init.slot]) << init.slot;
            EXPECT_EQ(callTarget(xbe, stub + 5), kMTRandomCtor) << init.slot;
        } else {
            // push 0; mov ecx, timer; call mgTimer::mgTimer.
            ASSERT_TRUE(object.contains(init.slot)) << "no expectation for slot " << init.slot;
            EXPECT_EQ(u8(xbe, stub), 0x6A) << init.slot;
            EXPECT_EQ(u8(xbe, stub + 1), 0x00) << init.slot;
            EXPECT_EQ(operand(xbe, stub + 2, 0xB9), object[init.slot]) << init.slot;
            EXPECT_EQ(callTarget(xbe, stub + 7), kMgTimerCtor) << init.slot;
        }
        ++checked;
    }
    EXPECT_EQ(checked, 18);
}
