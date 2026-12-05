#pragma once

// NV2A vertex programs: the Xbox's vertex shader microcode, as the game
// passes it to D3DDevice_CreateVertexShader (0x00263710): a header (u16 type
// 0x2078 "x ", u16 instruction count) and 16-byte instructions. The game
// embeds 14 such programs in .data (EmbeddedShaders.h); none come from the
// game data (census.md 4.12).
//
// Instruction layout (four little-endian dwords; the first is always 0). A
// field is (dword, lowest bit, width):
//
//   ILU opcode (1,25,3)  MAC opcode (1,21,4)  constant index (1,13,8)
//   input index (1,9,4)
//   A: negate (1,8,1)  swizzle x,y,z,w (1,6,2)(1,4,2)(1,2,2)(1,0,2)
//      temp index (2,28,4)  register file (2,26,2)
//   B: negate (2,25,1)  swizzle (2,23,2)(2,21,2)(2,19,2)(2,17,2)
//      temp index (2,13,4)  register file (2,11,2)
//   C: negate (2,10,1)  swizzle (2,8,2)(2,6,2)(2,4,2)(2,2,2)
//      temp index high (2,0,2) low (3,30,2)  register file (3,28,2)
//   MAC temp mask (3,24,4)  temp index (3,20,4)  ILU temp mask (3,16,4)
//   output mask (3,12,4)  output is a result register, not a constant (3,11,1)
//   output address (3,3,8)  output takes the ILU result (3,2,1)
//   relative constant addressing by a0.x (3,1,1)  last instruction (3,0,1)
//
// Register files: 1 temporary (r0..r11; r12 is oPos), 2 input (v0..v15),
// 3 constant (hardware index 0..191 = D3D's c[-96]..c[95]). The three sources
// share one input index and one constant index. Masks have x in bit 3.
// Result registers: 0 oPos, 3 oD0, 4 oD1, 5 oFog, 6 oPts, 7 oB0, 8 oB1,
// 9..12 oT0..oT3. The MAC (multiply-add unit) and the ILU (inverse/log unit)
// run in parallel: both read their sources before either writes; when both
// are used the ILU's temporary destination is r1 whatever the temp index
// says.
//
// This layout is the NV2A's (the vertex program format of NVIDIA's NV20
// family, as publicly documented); it was confirmed by decoding all 14
// retail programs, which decode to the expected transforms, lighting terms
// and the XDK's screen-space epilogue (mul oPos.xyz, r12, c[-38] + rcc r1.x,
// r12.w; mad oPos.xyz, r12, r1.x, c[-37]). The operations follow the
// NV_vertex_program specification (the same ISA on the GeForce3) and the
// XDK's documentation for RCC (inferred where noted).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::xgfx::nv2a {

enum class MacOp : std::uint8_t { Nop, Mov, Mul, Add, Mad, Dp3, Dph, Dp4, Dst, Min, Max, Slt, Sge, Arl };
enum class IluOp : std::uint8_t { Nop, Mov, Rcp, Rcc, Rsq, Exp, Log, Lit };
enum class RegisterFile : std::uint8_t { None, Temp, Input, Constant };

// Result register addresses.
namespace Out {
inline constexpr std::uint8_t Pos = 0;
inline constexpr std::uint8_t D0 = 3;
inline constexpr std::uint8_t D1 = 4;
inline constexpr std::uint8_t Fog = 5;
inline constexpr std::uint8_t Pts = 6;
inline constexpr std::uint8_t B0 = 7;
inline constexpr std::uint8_t B1 = 8;
inline constexpr std::uint8_t T0 = 9; // .. T3 = 12
inline constexpr std::uint8_t Count = 13;
} // namespace Out

inline constexpr std::uint32_t kTempCount = 12;      // r0..r11 (r12 = oPos)
inline constexpr std::uint32_t kInputCount = 16;     // v0..v15
inline constexpr std::uint32_t kConstantCount = 192; // c[-96]..c[95]
inline constexpr int kConstantBias = 96;             // hardware index = D3D index + 96
inline constexpr std::uint32_t kMaxInstructions = 136;

struct Source {
    RegisterFile file = RegisterFile::None;
    std::uint8_t temp = 0;                           // temporary index (RegisterFile::Temp)
    std::array<std::uint8_t, 4> swizzle{0, 1, 2, 3}; // component read for x, y, z, w
    bool negate = false;

    bool operator==(const Source&) const = default;
};

struct Instruction {
    MacOp mac = MacOp::Nop;
    IluOp ilu = IluOp::Nop;
    Source a, b, c;
    std::uint8_t input = 0;    // v index for every input source
    std::uint8_t constant = 0; // hardware constant index for every constant source
    bool relative = false;     // constant sources read c[a0.x + constant]
    std::uint8_t temp = 0;     // temporary destination
    std::uint8_t macMask = 0;  // temporary write mask of the MAC result (x = 8)
    std::uint8_t iluMask = 0;  // temporary write mask of the ILU result
    std::uint8_t outMask = 0;  // result/constant register write mask
    bool outIsResult = true;   // false: the output writes constant `outAddress`
    std::uint8_t outAddress = 0;
    bool outFromIlu = false;
    bool last = false;

    bool operator==(const Instruction&) const = default;
};

using Words = std::array<std::uint32_t, 4>;

// Decodes one instruction. Fails for an unknown opcode or a source the
// operation reads that names no register file or a temporary above r12.
std::optional<Instruction> decodeInstruction(const Words& words, std::string* error = nullptr);
// The instruction's words (fields the instruction does not use are 0).
Words encodeInstruction(const Instruction& instruction);

struct VertexProgram {
    std::vector<Instruction> instructions;
    // The temporary the ILU writes: r1 when the MAC is used too.
    static std::uint8_t iluTemp(const Instruction& i) { return i.mac != MacOp::Nop ? 1 : i.temp; }
};

// Parses a program (header type 0x2078, count, instructions) from bytes.
// Execution stops at the first instruction with the last flag; a program
// without one, a count of 0 or above kMaxInstructions, or data shorter than
// the header says fails.
std::optional<VertexProgram> parseVertexProgram(std::span<const std::byte> bytes,
                                                std::string* error = nullptr);
// The same from a header and instruction words.
std::optional<VertexProgram> parseVertexProgram(std::span<const std::uint32_t> dwords,
                                                std::string* error = nullptr);

// Disassembly in the XDK's assembler syntax ("dp4 r0.x, v0, c0",
// "mul oPos.xyz, r12, c-38 + rcc r1.x, r12.w"), one line per instruction.
std::string disassemble(const Instruction& instruction);
std::string disassemble(const VertexProgram& program);

// --- CPU reference ----------------------------------------------------------------------

using Float4 = std::array<float, 4>;

struct ExecutionState {
    std::array<Float4, kInputCount> inputs{};
    std::array<Float4, kConstantCount> constants{}; // hardware order (index 0 = c[-96])
    std::array<Float4, Out::Count> outputs{};       // (0, 0, 0, 1) before execution
    std::array<Float4, kTempCount> temps{};         // (0, 0, 0, 0) before execution
    int a0 = 0;
    std::uint16_t outputsWritten = 0; // bit n: result register n written
};

// Runs a program on one vertex, in the same operation order and with the
// same special cases as the GLSL translation (32-bit floats). Resets the
// outputs and temporaries first.
void execute(const VertexProgram& program, ExecutionState& state);

// --- GLSL -------------------------------------------------------------------------------

// A program as GLSL statements. The statements read `vec4 v<n>` (inputs),
// `xC(int)` (a constant by hardware index, 0 outside 0..191) and the
// temporaries `vec4 r0..r11`, `int xA0`, and write the results `vec4 xOPos,
// xOD0, xOD1, xOFog, xOPts, xOB0, xOB1, xOT0..xOT3` (all declared by the
// caller, see ShaderGen). The helper functions xRcp/xRcc/xRsq/xExpp/xLogp/
// xLit come from vertexProgramHelpersGlsl().
struct GlslProgram {
    std::string statements;
    std::uint16_t inputsRead = 0;     // bit n: reads v<n>
    std::uint16_t outputsWritten = 0; // bit n: writes result register n
};

// Fails for programs that write constant registers (state programs; no
// game program does).
std::optional<GlslProgram> translateToGlsl(const VertexProgram& program, std::string* error = nullptr);

// GLSL helper functions the statements call (scalar ILU operations).
const char* vertexProgramHelpersGlsl();

} // namespace ma::xgfx::nv2a
