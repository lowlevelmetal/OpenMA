// The NV2A vertex program decoder, encoder, disassembler, CPU reference and
// GLSL translation, on instruction words built by hand from the field layout
// (VertexProgram.h); no retail program is used here (test_retail_shaders.cpp
// reads those from the user's executable).

#include "ShaderCheck.h"
#include "xgfx/FixedFunction.h"
#include "xgfx/ShaderGen.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/VertexProgram.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstring>
#include <limits>

using namespace ma;
using namespace ma::xgfx;
using namespace ma::xgfx::nv2a;

namespace {

// Instruction words from (dword, lowest bit, width, value) fields.
struct WordBuilder {
    Words w{};
    WordBuilder& f(int dword, int bit, int width, std::uint32_t v) {
        w[static_cast<std::size_t>(dword)] |= (v & ((1u << width) - 1u)) << bit;
        return *this;
    }
    // Swizzle fields of a source, x first.
    WordBuilder& swizzle(int dword, const int bits[4], const char* s) {
        for (int c = 0; c < 4; ++c)
            f(dword, bits[c], 2, static_cast<std::uint32_t>(std::string_view("xyzw").find(s[c])));
        return *this;
    }
};

constexpr int kASwz[4] = {6, 4, 2, 0};
constexpr int kBSwz[4] = {23, 21, 19, 17};
constexpr int kCSwz[4] = {8, 6, 4, 2};

Source src(RegisterFile file, std::uint8_t temp = 0, const char* swz = "xyzw", bool negate = false) {
    Source s;
    s.file = file;
    s.temp = temp;
    for (int c = 0; c < 4; ++c)
        s.swizzle[static_cast<std::size_t>(c)] =
            static_cast<std::uint8_t>(std::string_view("xyzw").find(swz[c]));
    s.negate = negate;
    return s;
}

Instruction macOp(MacOp op, Source a, Source b = {}, Source c = {}) {
    Instruction i;
    i.mac = op;
    i.a = a;
    i.b = b;
    i.c = c;
    return i;
}
Instruction& toTemp(Instruction& i, std::uint8_t temp, std::uint8_t mask) {
    i.temp = temp;
    i.macMask = mask;
    return i;
}
Instruction& toOutput(Instruction& i, std::uint8_t address, std::uint8_t mask, bool fromIlu = false) {
    i.outIsResult = true;
    i.outAddress = address;
    i.outMask = mask;
    i.outFromIlu = fromIlu;
    return i;
}

VertexProgram programOf(std::vector<Instruction> instructions) {
    instructions.back().last = true;
    VertexProgram p;
    p.instructions = std::move(instructions);
    return p;
}

void expectNear4(const Float4& got, const Float4& want, float eps = 1e-5f) {
    for (std::size_t i = 0; i < 4; ++i)
        EXPECT_NEAR(got[i], want[i], eps) << "component " << i;
}

} // namespace

TEST(VertexProgramDecode, HandBuiltDp4) {
    // dp4 r0.x, v0, c[0]
    WordBuilder b;
    b.f(1, 21, 4, 7).f(1, 13, 8, 96).f(1, 9, 4, 0).swizzle(1, kASwz, "xyzw").f(2, 26, 2, 2);
    b.swizzle(2, kBSwz, "xyzw").f(2, 11, 2, 3);
    b.f(3, 24, 4, 8).f(3, 20, 4, 0).f(3, 11, 1, 1);
    std::string error;
    const auto i = decodeInstruction(b.w, &error);
    ASSERT_TRUE(i) << error;
    EXPECT_EQ(i->mac, MacOp::Dp4);
    EXPECT_EQ(i->ilu, IluOp::Nop);
    EXPECT_EQ(i->a.file, RegisterFile::Input);
    EXPECT_EQ(i->b.file, RegisterFile::Constant);
    EXPECT_EQ(i->constant, 96);
    EXPECT_EQ(i->macMask, 8);
    EXPECT_EQ(i->temp, 0);
    EXPECT_EQ(disassemble(*i), "dp4 r0.x, v0, c0");
    EXPECT_EQ(encodeInstruction(*i), b.w);
}

TEST(VertexProgramDecode, PairedInstructionWritesR1FromTheIlu) {
    // mul oPos.xyz, r12, c[-38] + rcc r1.x, r12.w (the XDK's screen-space epilogue)
    WordBuilder b;
    b.f(1, 25, 3, 3).f(1, 21, 4, 2).f(1, 13, 8, 96 - 38);
    b.swizzle(1, kASwz, "xyzw").f(2, 28, 4, 12).f(2, 26, 2, 1);
    b.swizzle(2, kBSwz, "xyzw").f(2, 11, 2, 3);
    b.swizzle(2, kCSwz, "wwww").f(2, 0, 2, 12 >> 2).f(3, 30, 2, 12 & 3).f(3, 28, 2, 1);
    b.f(3, 20, 4, 7).f(3, 16, 4, 8).f(3, 12, 4, 0xE).f(3, 11, 1, 1).f(3, 3, 8, Out::Pos);
    const auto i = decodeInstruction(b.w);
    ASSERT_TRUE(i);
    EXPECT_EQ(i->ilu, IluOp::Rcc);
    EXPECT_EQ(i->c.temp, 12);
    EXPECT_EQ(VertexProgram::iluTemp(*i), 1);
    EXPECT_EQ(disassemble(*i), "mul oPos.xyz, r12, c-38 + rcc r1.x, r12.wwww");
    EXPECT_EQ(encodeInstruction(*i), b.w);
}

TEST(VertexProgramDecode, RelativeNegatedSourcesAndConstantNames) {
    Instruction i = macOp(MacOp::Add, src(RegisterFile::Constant, 0, "xyzw", true), {},
                          src(RegisterFile::Temp, 3, "zzzz"));
    i.constant = 96 + 5;
    i.relative = true;
    toTemp(i, 4, 0xF);
    const auto d = decodeInstruction(encodeInstruction(i));
    ASSERT_TRUE(d);
    EXPECT_EQ(*d, i);
    EXPECT_EQ(disassemble(*d), "add r4.xyzw, -c[a0.x+5], r3.zzzz");
}

TEST(VertexProgramDecode, RejectsMalformedWords) {
    std::string error;
    EXPECT_FALSE(decodeInstruction(WordBuilder{}.f(1, 21, 4, 14).w, &error)); // MAC opcode 14
    EXPECT_NE(error.find("opcode"), std::string::npos);
    // mov with source A naming no register file.
    EXPECT_FALSE(decodeInstruction(WordBuilder{}.f(1, 21, 4, 1).f(3, 24, 4, 8).w));
    // A source reading r13.
    EXPECT_FALSE(
        decodeInstruction(WordBuilder{}.f(1, 21, 4, 1).f(2, 28, 4, 13).f(2, 26, 2, 1).f(3, 24, 4, 8).w));
    // An output to result register 1 (none).
    EXPECT_FALSE(decodeInstruction(
        WordBuilder{}.f(1, 21, 4, 1).f(2, 26, 2, 2).f(3, 12, 4, 0xF).f(3, 11, 1, 1).f(3, 3, 8, 1).w));
}

TEST(VertexProgramParse, HeaderAndLastFlag) {
    Instruction mov = macOp(MacOp::Mov, src(RegisterFile::Input));
    toOutput(mov, Out::Pos, 0xF);
    mov.last = true;
    const Words w = encodeInstruction(mov);
    std::vector<std::uint32_t> words = {kVertexProgramType | (1u << 16), w[0], w[1], w[2], w[3]};
    std::string error;
    auto p = parseVertexProgram(std::span<const std::uint32_t>(words), &error);
    ASSERT_TRUE(p) << error;
    EXPECT_EQ(p->instructions.size(), 1u);

    std::vector<std::byte> bytes(words.size() * 4);
    std::memcpy(bytes.data(), words.data(), bytes.size());
    EXPECT_TRUE(parseVertexProgram(std::span<const std::byte>(bytes)));
    EXPECT_FALSE(parseVertexProgram(std::span<const std::byte>(bytes).first(10))); // truncated

    auto bad = words;
    bad[0] = kVertexStateProgramType | (1u << 16);
    EXPECT_FALSE(parseVertexProgram(std::span<const std::uint32_t>(bad), &error));
    bad = words;
    bad[4] &= ~1u; // no last instruction
    EXPECT_FALSE(parseVertexProgram(std::span<const std::uint32_t>(bad), &error));
    bad = words;
    bad[0] = kVertexProgramType; // no instructions
    EXPECT_FALSE(parseVertexProgram(std::span<const std::uint32_t>(bad), &error));
}

TEST(VertexProgramExecute, MacOperations) {
    ExecutionState st;
    st.inputs[0] = {1, 2, 3, 4};
    st.inputs[1] = {5, -6, 7, 8};
    auto run = [&](MacOp op) {
        Instruction i =
            macOp(op, src(RegisterFile::Input), src(RegisterFile::Temp, 0), src(RegisterFile::Temp, 0));
        // Second operand: v1 through the shared input index needs one
        // register; use r0 = v1 loaded first.
        Instruction load = macOp(MacOp::Mov, src(RegisterFile::Input));
        load.input = 1;
        toTemp(load, 0, 0xF);
        toOutput(i, Out::D0, 0xF);
        execute(programOf({load, i}), st);
        return st.outputs[Out::D0];
    };
    expectNear4(run(MacOp::Mul), {5, -12, 21, 32});
    expectNear4(run(MacOp::Add), {6, -4, 10, 12});
    expectNear4(run(MacOp::Mad), {10, -18, 28, 40});
    expectNear4(run(MacOp::Dp3), {14, 14, 14, 14});
    expectNear4(run(MacOp::Dp4), {46, 46, 46, 46});
    expectNear4(run(MacOp::Dph), {22, 22, 22, 22});
    expectNear4(run(MacOp::Dst), {1, -12, 3, 8});
    expectNear4(run(MacOp::Min), {1, -6, 3, 4});
    expectNear4(run(MacOp::Max), {5, 2, 7, 8});
    expectNear4(run(MacOp::Slt), {1, 0, 1, 1});
    expectNear4(run(MacOp::Sge), {0, 1, 0, 0});
}

TEST(VertexProgramExecute, IluOperations) {
    ExecutionState st;
    auto run = [&](IluOp op, Float4 v) {
        st.inputs[0] = v;
        Instruction i;
        i.ilu = op;
        i.c = src(RegisterFile::Input);
        toOutput(i, Out::D1, 0xF, true);
        execute(programOf({i}), st);
        return st.outputs[Out::D1];
    };
    expectNear4(run(IluOp::Rcp, {4, 0, 0, 0}), {0.25f, 0.25f, 0.25f, 0.25f});
    EXPECT_TRUE(std::isinf(run(IluOp::Rcp, {0, 0, 0, 0})[0]));
    EXPECT_FLOAT_EQ(run(IluOp::Rcc, {0, 0, 0, 0})[0], 1.884467e+19f);
    EXPECT_FLOAT_EQ(run(IluOp::Rcc, {-1e30f, 0, 0, 0})[0], -5.42101e-20f);
    expectNear4(run(IluOp::Rsq, {-16, 0, 0, 0}), {0.25f, 0.25f, 0.25f, 0.25f});
    expectNear4(run(IluOp::Exp, {2.5f, 0, 0, 0}), {4.0f, 0.5f, std::exp2(2.5f), 1.0f});
    expectNear4(run(IluOp::Log, {-12.0f, 0, 0, 0}), {3.0f, 1.5f, std::log2(12.0f), 1.0f});
    EXPECT_EQ(run(IluOp::Log, {0, 0, 0, 0})[0], -std::numeric_limits<float>::infinity());
    expectNear4(run(IluOp::Lit, {0.5f, 0.25f, 0, 2}), {1.0f, 0.5f, 0.0625f, 1.0f});
    expectNear4(run(IluOp::Lit, {-0.5f, 0.25f, 0, 2}), {1.0f, 0.0f, 0.0f, 1.0f});
    expectNear4(run(IluOp::Mov, {1, 2, 3, 4}), {1, 2, 3, 4});
}

TEST(VertexProgramExecute, PairedWritesReadBeforeWritingAndMasks) {
    ExecutionState st;
    st.inputs[0] = {2, 4, 8, 16};
    // mov r1.xyzw, v0
    Instruction a = macOp(MacOp::Mov, src(RegisterFile::Input));
    toTemp(a, 1, 0xF);
    // add r1.x, r1, r1 + rcp r1.y, r1.w  (temp field 7: the ILU still writes r1)
    Instruction b = macOp(MacOp::Add, src(RegisterFile::Temp, 1), {}, src(RegisterFile::Temp, 1, "wwww"));
    toTemp(b, 1, 8);
    b.temp = 1;
    b.ilu = IluOp::Rcp;
    b.iluMask = 4;
    // The ILU reads C = r1.w as well; temp field says r1 for the MAC.
    // mov oD0.xz, -r1.yxwz
    Instruction c = macOp(MacOp::Mov, src(RegisterFile::Temp, 1, "yxwz", true));
    toOutput(c, Out::D0, 0xA);
    execute(programOf({a, b, c}), st);
    // r1 = (2 + 16, 1/16, 8, 16): both units read r1 before either wrote.
    expectNear4(st.outputs[Out::D0], {-0.0625f, 0.0f, -16.0f, 1.0f});
    EXPECT_EQ(st.outputsWritten, 1u << Out::D0);
}

TEST(VertexProgramExecute, IluTemporaryIsR1WhenTheMacRuns) {
    ExecutionState st;
    st.inputs[0] = {4, 0, 0, 0};
    Instruction i = macOp(MacOp::Mov, src(RegisterFile::Input));
    toOutput(i, Out::D0, 0xF);
    i.ilu = IluOp::Rcp;
    i.c = src(RegisterFile::Input);
    i.temp = 7;
    i.iluMask = 8;
    Instruction o = macOp(MacOp::Mov, src(RegisterFile::Temp, 1));
    toOutput(o, Out::D1, 0xF);
    Instruction o7 = macOp(MacOp::Mov, src(RegisterFile::Temp, 7));
    toOutput(o7, Out::T0, 0xF);
    execute(programOf({i, o, o7}), st);
    EXPECT_FLOAT_EQ(st.outputs[Out::D1][0], 0.25f);
    EXPECT_FLOAT_EQ(st.outputs[Out::T0][0], 0.0f);
}

TEST(VertexProgramExecute, RelativeAddressingAndR12IsOPos) {
    ExecutionState st;
    st.inputs[0] = {2.75f, 0, 0, 0};
    for (std::size_t n = 0; n < kConstantCount; ++n)
        st.constants[n] = {static_cast<float>(n), 0, 0, 1};
    Instruction arl = macOp(MacOp::Arl, src(RegisterFile::Input));
    Instruction mov = macOp(MacOp::Mov, src(RegisterFile::Constant));
    mov.constant = 96 + 10;
    mov.relative = true;
    toOutput(mov, Out::Pos, 0xF);
    // add oD0, r12, c[0]: reads oPos back.
    Instruction add = macOp(MacOp::Add, src(RegisterFile::Temp, 12), {}, src(RegisterFile::Constant));
    add.constant = 96;
    toOutput(add, Out::D0, 0xF);
    // Outside the window reads zero.
    Instruction far = macOp(MacOp::Mov, src(RegisterFile::Constant));
    far.constant = 191;
    far.relative = true;
    toOutput(far, Out::D1, 0xF);
    execute(programOf({arl, mov, add, far}), st);
    EXPECT_EQ(st.a0, 2);
    expectNear4(st.outputs[Out::Pos], {108, 0, 0, 1});
    expectNear4(st.outputs[Out::D0], {204, 0, 0, 2});
    expectNear4(st.outputs[Out::D1], {0, 0, 0, 0});
}

TEST(VertexProgramExecute, ScreenSpaceEpilogueInvertsToClipSpace) {
    // dp4 r0.{x,y,z,w}, v0, c[0..3]; mov oPos, r0; the XDK epilogue. The
    // translated shader maps the result back with the same constants.
    std::vector<Instruction> code;
    for (std::uint8_t row = 0; row < 4; ++row) {
        Instruction d = macOp(MacOp::Dp4, src(RegisterFile::Input), src(RegisterFile::Constant));
        d.constant = static_cast<std::uint8_t>(96 + row);
        toTemp(d, 0, static_cast<std::uint8_t>(8 >> row));
        code.push_back(d);
    }
    Instruction m = macOp(MacOp::Mov, src(RegisterFile::Temp, 0));
    toOutput(m, Out::Pos, 0xF);
    code.push_back(m);
    Instruction e1 = macOp(MacOp::Mul, src(RegisterFile::Temp, 12), src(RegisterFile::Constant));
    e1.constant = 96 - 38;
    toOutput(e1, Out::Pos, 0xE);
    e1.ilu = IluOp::Rcc;
    e1.c = src(RegisterFile::Temp, 12, "wwww");
    e1.iluMask = 8;
    code.push_back(e1);
    Instruction e2 = macOp(MacOp::Mad, src(RegisterFile::Temp, 12), src(RegisterFile::Temp, 1, "xxxx"),
                           src(RegisterFile::Constant));
    e2.constant = 96 - 37;
    toOutput(e2, Out::Pos, 0xE);
    code.push_back(e2);

    ExecutionState st;
    st.inputs[0] = {0.5f, -0.25f, 3.0f, 1.0f};
    // A projection-like matrix (rows are the dp4 constants: the transpose).
    const float rows[4][4] = {{1.2f, 0, 0.1f, 0}, {0, 1.6f, -0.2f, 0}, {0, 0, 1.01f, -1.01f}, {0, 0, 1, 0}};
    for (int r = 0; r < 4; ++r)
        st.constants[static_cast<std::size_t>(96 + r)] = {rows[r][0], rows[r][1], rows[r][2], rows[r][3]};
    st.constants[96 - 38] = {320, -240, 16777215.0f, 1};
    st.constants[96 - 37] = {320, 240, 0, 0};
    execute(programOf(code), st);
    const Float4 clip = {1.2f * 0.5f + 0.1f * 3.0f, 1.6f * -0.25f - 0.2f * 3.0f, 1.01f * 3.0f - 1.01f, 3.0f};
    const Float4& s = st.outputs[Out::Pos];
    EXPECT_FLOAT_EQ(s[3], clip[3]);
    for (std::size_t c = 0; c < 3; ++c) {
        const float back = (s[c] - st.constants[96 - 37][c]) / st.constants[96 - 38][c] * s[3];
        EXPECT_NEAR(back, clip[c], 1e-4f) << c;
    }
}

TEST(VertexProgramGlsl, TranslationCompilesForBothBackends) {
    // Every operation once, a relative read, a paired write and every output.
    std::vector<Instruction> code;
    for (MacOp op : {MacOp::Mov, MacOp::Mul, MacOp::Add, MacOp::Mad, MacOp::Dp3, MacOp::Dph, MacOp::Dp4,
                     MacOp::Dst, MacOp::Min, MacOp::Max, MacOp::Slt, MacOp::Sge}) {
        Instruction i = macOp(op, src(RegisterFile::Input), src(RegisterFile::Temp, 2, "wzyx", true),
                              src(RegisterFile::Constant));
        i.constant = 100;
        toTemp(i, 2, 0xF);
        code.push_back(i);
    }
    Instruction arl = macOp(MacOp::Arl, src(RegisterFile::Temp, 2));
    code.push_back(arl);
    for (IluOp op : {IluOp::Mov, IluOp::Rcp, IluOp::Rcc, IluOp::Rsq, IluOp::Exp, IluOp::Log, IluOp::Lit}) {
        Instruction i = macOp(MacOp::Mov, src(RegisterFile::Constant));
        i.constant = 3;
        i.relative = true;
        toTemp(i, 3, 0x5);
        i.ilu = op;
        i.c = src(RegisterFile::Temp, 2, "yyyy");
        i.iluMask = 0xA;
        code.push_back(i);
    }
    for (std::uint8_t out : {0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) { // every result register
        Instruction i = macOp(MacOp::Mov, src(RegisterFile::Temp, out == Out::Pos ? 3 : 12));
        toOutput(i, out, 0xF);
        code.push_back(i);
    }
    std::string error;
    const auto glsl = translateToGlsl(programOf(code), &error);
    ASSERT_TRUE(glsl) << error;
    EXPECT_EQ(glsl->inputsRead, 1u);
    EXPECT_NE(glsl->outputsWritten & (1u << Out::Pts), 0u);
    const auto decl = parseVertexDeclaration(
        std::array<std::uint32_t, 3>{D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3), D3DVSD_END});
    ASSERT_TRUE(decl);
    const auto binding = bindDeclaration(*decl);
    ASSERT_TRUE(binding);
    FixedPixelKey pk;
    pk.stages[0].colorOp = D3DTOP_SELECTARG1;
    pk.stages[0].colorArg1 = D3DTA_DIFFUSE;
    pk.stages[0].alphaOp = D3DTOP_SELECTARG1;
    pk.stages[0].alphaArg1 = D3DTA_DIFFUSE;
    const auto desc = buildShader(vertexProgramPart(*glsl, *binding), fixedPixelPart(pk), {}, false, "test");
    EXPECT_TRUE(ma::test::compilesForBothBackends(desc));
}

TEST(VertexProgramGlsl, ConstantWritesAreNotTranslated) {
    Instruction i = macOp(MacOp::Mov, src(RegisterFile::Input));
    i.outIsResult = false;
    i.outAddress = 100;
    i.outMask = 0xF;
    std::string error;
    EXPECT_FALSE(translateToGlsl(programOf({i}), &error));
    EXPECT_NE(error.find("constant"), std::string::npos);
}
