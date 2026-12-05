#include "xgfx/VertexProgram.h"

#include "core/File.h"
#include "xgfx/XboxD3D.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>

namespace ma::xgfx::nv2a {

namespace {

// --- Fields ---------------------------------------------------------------------------

struct Field {
    std::uint8_t dword, bit, width;
};

constexpr Field kIlu{1, 25, 3};
constexpr Field kMac{1, 21, 4};
constexpr Field kConst{1, 13, 8};
constexpr Field kInput{1, 9, 4};
constexpr Field kANeg{1, 8, 1};
constexpr Field kASwz[4] = {{1, 6, 2}, {1, 4, 2}, {1, 2, 2}, {1, 0, 2}};
constexpr Field kATemp{2, 28, 4};
constexpr Field kAFile{2, 26, 2};
constexpr Field kBNeg{2, 25, 1};
constexpr Field kBSwz[4] = {{2, 23, 2}, {2, 21, 2}, {2, 19, 2}, {2, 17, 2}};
constexpr Field kBTemp{2, 13, 4};
constexpr Field kBFile{2, 11, 2};
constexpr Field kCNeg{2, 10, 1};
constexpr Field kCSwz[4] = {{2, 8, 2}, {2, 6, 2}, {2, 4, 2}, {2, 2, 2}};
constexpr Field kCTempHigh{2, 0, 2};
constexpr Field kCTempLow{3, 30, 2};
constexpr Field kCFile{3, 28, 2};
constexpr Field kMacMask{3, 24, 4};
constexpr Field kTemp{3, 20, 4};
constexpr Field kIluMask{3, 16, 4};
constexpr Field kOutMask{3, 12, 4};
constexpr Field kOutIsResult{3, 11, 1};
constexpr Field kOutAddress{3, 3, 8};
constexpr Field kOutFromIlu{3, 2, 1};
constexpr Field kRelative{3, 1, 1};
constexpr Field kLast{3, 0, 1};

std::uint32_t get(const Words& w, Field f) {
    return (w[f.dword] >> f.bit) & ((1u << f.width) - 1u);
}
void put(Words& w, Field f, std::uint32_t v) {
    w[f.dword] |= (v & ((1u << f.width) - 1u)) << f.bit;
}

bool macReads(MacOp op, int source) {
    switch (op) {
    case MacOp::Nop:
        return false;
    case MacOp::Mov:
    case MacOp::Arl:
        return source == 0;
    case MacOp::Add:
        return source == 0 || source == 2;
    case MacOp::Mad:
        return true;
    default:
        return source <= 1; // Mul, Dp3, Dph, Dp4, Dst, Min, Max, Slt, Sge
    }
}
bool reads(const Instruction& i, int source) {
    return macReads(i.mac, source) || (source == 2 && i.ilu != IluOp::Nop);
}
const Source& sourceOf(const Instruction& i, int source) {
    return source == 0 ? i.a : source == 1 ? i.b : i.c;
}

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

bool validResult(std::uint8_t address) {
    return address == Out::Pos || (address >= Out::D0 && address < Out::Count);
}

const char* const kMacNames[] = {"nop", "mov", "mul", "add", "mad", "dp3", "dph",
                                 "dp4", "dst", "min", "max", "slt", "sge", "arl"};
const char* const kIluNames[] = {"nop", "imv", "rcp", "rcc", "rsq", "expp", "logp", "lit"};
const char* const kResultNames[] = {"oPos", "o1",  "o2",  "oD0", "oD1", "oFog", "oPts",
                                    "oB0",  "oB1", "oT0", "oT1", "oT2", "oT3"};
const char* const kResultGlsl[] = {"xOPos", "",     "",     "xOD0", "xOD1", "xOFog", "xOPts",
                                   "xOB0",  "xOB1", "xOT0", "xOT1", "xOT2", "xOT3"};

std::string maskText(std::uint8_t mask) {
    std::string s;
    for (int c = 0; c < 4; ++c)
        if (mask & (8 >> c))
            s += "xyzw"[c];
    return s;
}

std::string swizzleText(const Source& s) {
    if (s.swizzle == std::array<std::uint8_t, 4>{0, 1, 2, 3})
        return "";
    std::string t = ".";
    for (std::uint8_t c : s.swizzle)
        t += "xyzw"[c & 3];
    return t;
}

std::string sourceText(const Instruction& i, const Source& s) {
    std::string r = s.negate ? "-" : "";
    switch (s.file) {
    case RegisterFile::Temp:
        r += std::format("r{}", s.temp);
        break;
    case RegisterFile::Input:
        r += std::format("v{}", i.input);
        break;
    case RegisterFile::Constant: {
        const int c = static_cast<int>(i.constant) - kConstantBias;
        r += i.relative ? std::format("c[a0.x{:+}]", c) : std::format("c{}", c);
        break;
    }
    case RegisterFile::None:
        r += "?";
        break;
    }
    return r + swizzleText(s);
}

std::string outputText(const Instruction& i) {
    if (!i.outIsResult)
        return std::format("c{}.{}", static_cast<int>(i.outAddress) - kConstantBias, maskText(i.outMask));
    return std::format("{}.{}", validResult(i.outAddress) ? kResultNames[i.outAddress] : "o?",
                       maskText(i.outMask));
}

// --- Scalar operations (shared by the CPU reference; the GLSL helpers below
// compute the same) -------------------------------------------------------------------

constexpr float kInf = std::numeric_limits<float>::infinity();
// RCC's range (XDK documentation of the rcc instruction; inferred).
constexpr float kRccMax = 1.884467e+19f;
constexpr float kRccMin = 5.42101e-20f;
// LIT's power limit: (-128, 128) exclusive (NV_vertex_program).
constexpr float kLitPowerLimit = 127.99609375f;

float rcp(float s) {
    return s == 0.0f ? kInf : 1.0f / s;
}
float rcc(float s) {
    const float r = s == 0.0f ? kRccMax : 1.0f / s;
    return r > 0.0f ? std::clamp(r, kRccMin, kRccMax) : std::clamp(r, -kRccMax, -kRccMin);
}
float rsq(float s) {
    const float t = std::fabs(s);
    return t == 0.0f ? kInf : 1.0f / std::sqrt(t);
}
Float4 expp(float s) {
    const float f = std::floor(s);
    return {std::exp2(f), s - f, std::exp2(s), 1.0f};
}
Float4 logp(float s) {
    const float t = std::fabs(s);
    if (t == 0.0f)
        return {-kInf, 1.0f, -kInf, 1.0f};
    if (std::isinf(t))
        return {kInf, 1.0f, kInf, 1.0f};
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(t);
    const float e = static_cast<float>(static_cast<int>((bits >> 23) & 0xFFu) - 127);
    const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u);
    return {e, m, std::log2(t), 1.0f};
}
// ARL: a0.x = floor(x). An address below -256 or above 192 reaches no
// constant whatever index (0..255) the instruction adds (such reads give 0),
// so it is held there, a NaN at -256: the same reads, and no float-to-int
// overflow (OpenMA; the translation clamps the same way).
int arl(float x) {
    const float f = std::floor(x);
    if (!(f >= -256.0f))
        return -256;
    return f > 192.0f ? 192 : static_cast<int>(f);
}

Float4 lit(const Float4& c) {
    const float x = std::max(c[0], 0.0f);
    const float y = std::max(c[1], 0.0f);
    const float w = std::clamp(c[3], -kLitPowerLimit, kLitPowerLimit);
    float z = 0.0f;
    if (x > 0.0f)
        z = y > 0.0f ? std::exp2(w * std::log2(y)) : (w == 0.0f ? 1.0f : 0.0f);
    return {1.0f, x, z, 1.0f};
}

} // namespace

// --- Decoding ----------------------------------------------------------------------------

std::optional<Instruction> decodeInstruction(const Words& w, std::string* error) {
    Instruction i;
    const std::uint32_t mac = get(w, kMac);
    if (mac > static_cast<std::uint32_t>(MacOp::Arl)) {
        fail(error, std::format("unknown MAC opcode {}", mac));
        return std::nullopt;
    }
    i.mac = static_cast<MacOp>(mac);
    i.ilu = static_cast<IluOp>(get(w, kIlu));
    i.constant = static_cast<std::uint8_t>(get(w, kConst));
    i.input = static_cast<std::uint8_t>(get(w, kInput));
    auto source = [&](Source& s, Field neg, const Field* swz, std::uint32_t temp, Field file) {
        s.negate = get(w, neg) != 0;
        for (int c = 0; c < 4; ++c)
            s.swizzle[static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(get(w, swz[c]));
        s.temp = static_cast<std::uint8_t>(temp);
        s.file = static_cast<RegisterFile>(get(w, file));
    };
    source(i.a, kANeg, kASwz, get(w, kATemp), kAFile);
    source(i.b, kBNeg, kBSwz, get(w, kBTemp), kBFile);
    source(i.c, kCNeg, kCSwz, (get(w, kCTempHigh) << 2) | get(w, kCTempLow), kCFile);
    i.macMask = static_cast<std::uint8_t>(get(w, kMacMask));
    i.temp = static_cast<std::uint8_t>(get(w, kTemp));
    i.iluMask = static_cast<std::uint8_t>(get(w, kIluMask));
    i.outMask = static_cast<std::uint8_t>(get(w, kOutMask));
    i.outIsResult = get(w, kOutIsResult) != 0;
    i.outAddress = static_cast<std::uint8_t>(get(w, kOutAddress));
    i.outFromIlu = get(w, kOutFromIlu) != 0;
    i.relative = get(w, kRelative) != 0;
    i.last = get(w, kLast) != 0;

    for (int s = 0; s < 3; ++s) {
        if (!reads(i, s))
            continue;
        const Source& src = sourceOf(i, s);
        if (src.file == RegisterFile::None) {
            fail(error, std::format("source {} names no register file", "ABC"[s]));
            return std::nullopt;
        }
        if (src.file == RegisterFile::Temp && src.temp > kTempCount) {
            fail(error, std::format("source {} reads r{}", "ABC"[s], src.temp));
            return std::nullopt;
        }
    }
    const bool writesTemp =
        (i.mac != MacOp::Nop && i.mac != MacOp::Arl && i.macMask) || (i.ilu != IluOp::Nop && i.iluMask);
    if (writesTemp && i.temp > kTempCount) {
        fail(error, std::format("writes r{}", i.temp));
        return std::nullopt;
    }
    if (i.outMask && i.outIsResult && !validResult(i.outAddress)) {
        fail(error, std::format("writes result register {}", i.outAddress));
        return std::nullopt;
    }
    if (i.outMask && !i.outIsResult && i.outAddress >= kConstantCount) {
        fail(error, std::format("writes constant {}", i.outAddress));
        return std::nullopt;
    }
    return i;
}

Words encodeInstruction(const Instruction& i) {
    Words w{};
    put(w, kIlu, static_cast<std::uint32_t>(i.ilu));
    put(w, kMac, static_cast<std::uint32_t>(i.mac));
    put(w, kConst, i.constant);
    put(w, kInput, i.input);
    auto source = [&](const Source& s, Field neg, const Field* swz, Field file) {
        put(w, neg, s.negate ? 1 : 0);
        for (int c = 0; c < 4; ++c)
            put(w, swz[c], s.swizzle[static_cast<std::size_t>(c)]);
        put(w, file, static_cast<std::uint32_t>(s.file));
    };
    source(i.a, kANeg, kASwz, kAFile);
    put(w, kATemp, i.a.temp);
    source(i.b, kBNeg, kBSwz, kBFile);
    put(w, kBTemp, i.b.temp);
    source(i.c, kCNeg, kCSwz, kCFile);
    put(w, kCTempHigh, static_cast<std::uint32_t>(i.c.temp) >> 2);
    put(w, kCTempLow, i.c.temp & 3u);
    put(w, kMacMask, i.macMask);
    put(w, kTemp, i.temp);
    put(w, kIluMask, i.iluMask);
    put(w, kOutMask, i.outMask);
    put(w, kOutIsResult, i.outIsResult ? 1 : 0);
    put(w, kOutAddress, i.outAddress);
    put(w, kOutFromIlu, i.outFromIlu ? 1 : 0);
    put(w, kRelative, i.relative ? 1 : 0);
    put(w, kLast, i.last ? 1 : 0);
    return w;
}

std::optional<VertexProgram> parseVertexProgram(std::span<const std::uint32_t> dwords, std::string* error) {
    if (dwords.empty()) {
        fail(error, "empty vertex program");
        return std::nullopt;
    }
    const auto type = static_cast<std::uint16_t>(dwords[0] & 0xFFFF);
    const std::uint32_t count = dwords[0] >> 16;
    if (type != kVertexProgramType) {
        fail(error,
             std::format("vertex program header type 0x{:04x}, expected 0x{:04x}", type, kVertexProgramType));
        return std::nullopt;
    }
    if (count == 0 || count > kMaxInstructions) {
        fail(error, std::format("vertex program with {} instructions", count));
        return std::nullopt;
    }
    if (dwords.size() < 1 + std::size_t{count} * 4) {
        fail(error, std::format("vertex program of {} instructions truncated", count));
        return std::nullopt;
    }
    VertexProgram p;
    for (std::uint32_t n = 0; n < count; ++n) {
        const Words w{dwords[1 + n * 4], dwords[2 + n * 4], dwords[3 + n * 4], dwords[4 + n * 4]};
        std::string e;
        auto i = decodeInstruction(w, &e);
        if (!i) {
            fail(error, std::format("instruction {}: {}", n, e));
            return std::nullopt;
        }
        p.instructions.push_back(*i);
        if (i->last)
            return p;
    }
    fail(error, "vertex program without a last instruction");
    return std::nullopt;
}

std::optional<VertexProgram> parseVertexProgram(std::span<const std::byte> bytes, std::string* error) {
    if (bytes.size() < 4) {
        fail(error, "vertex program shorter than its header");
        return std::nullopt;
    }
    std::vector<std::uint32_t> dwords(bytes.size() / 4);
    for (std::size_t n = 0; n < dwords.size(); ++n)
        dwords[n] = loadLE<std::uint32_t>(bytes.data() + n * 4);
    return parseVertexProgram(std::span<const std::uint32_t>(dwords), error);
}

// --- Disassembly ------------------------------------------------------------------------

std::string disassemble(const Instruction& i) {
    std::string macPart;
    if (i.mac != MacOp::Nop) {
        std::string dst;
        if (i.mac == MacOp::Arl) {
            dst = "a0.x";
        } else {
            if (i.macMask)
                dst = std::format("r{}.{}", i.temp, maskText(i.macMask));
            if (i.outMask && !i.outFromIlu)
                dst += (dst.empty() ? "" : " & ") + outputText(i);
        }
        macPart = std::format("{} {}", kMacNames[static_cast<int>(i.mac)], dst.empty() ? "(none)" : dst);
        for (int s = 0; s < 3; ++s)
            if (macReads(i.mac, s))
                macPart += ", " + sourceText(i, sourceOf(i, s));
    }
    std::string iluPart;
    if (i.ilu != IluOp::Nop) {
        std::string dst;
        if (i.iluMask)
            dst = std::format("r{}.{}", VertexProgram::iluTemp(i), maskText(i.iluMask));
        if (i.outMask && i.outFromIlu)
            dst += (dst.empty() ? "" : " & ") + outputText(i);
        iluPart = std::format("{} {}, {}", kIluNames[static_cast<int>(i.ilu)], dst.empty() ? "(none)" : dst,
                              sourceText(i, i.c));
    }
    if (macPart.empty() && iluPart.empty())
        return "nop";
    if (macPart.empty())
        return iluPart;
    return iluPart.empty() ? macPart : macPart + " + " + iluPart;
}

std::string disassemble(const VertexProgram& program) {
    std::string s;
    for (const Instruction& i : program.instructions)
        s += disassemble(i) + '\n';
    return s;
}

// --- CPU reference -----------------------------------------------------------------------

void execute(const VertexProgram& program, ExecutionState& st) {
    st.outputs.fill({0.0f, 0.0f, 0.0f, 1.0f});
    st.temps.fill({0.0f, 0.0f, 0.0f, 0.0f});
    st.a0 = 0;
    st.outputsWritten = 0;
    auto temp = [&](std::uint8_t n) -> Float4& {
        return n == kTempCount ? st.outputs[Out::Pos] : st.temps[n];
    };
    for (const Instruction& i : program.instructions) {
        auto read = [&](const Source& s) {
            Float4 v{};
            switch (s.file) {
            case RegisterFile::Temp:
                v = temp(s.temp);
                break;
            case RegisterFile::Input:
                v = st.inputs[i.input];
                break;
            case RegisterFile::Constant: {
                const int n = (i.relative ? st.a0 : 0) + i.constant;
                if (n >= 0 && n < static_cast<int>(kConstantCount))
                    v = st.constants[static_cast<std::size_t>(n)];
                break;
            }
            case RegisterFile::None:
                break;
            }
            Float4 r;
            for (int c = 0; c < 4; ++c)
                r[static_cast<std::size_t>(c)] =
                    (s.negate ? -1.0f : 1.0f) * v[s.swizzle[static_cast<std::size_t>(c)] & 3];
            return r;
        };
        // Only the sources the operations read (the others' fields can hold anything).
        const Float4 a = reads(i, 0) ? read(i.a) : Float4{};
        const Float4 b = reads(i, 1) ? read(i.b) : Float4{};
        const Float4 c = reads(i, 2) ? read(i.c) : Float4{};
        Float4 m{};
        int newA0 = st.a0;
        auto dot3 = [](const Float4& x, const Float4& y) { return x[0] * y[0] + x[1] * y[1] + x[2] * y[2]; };
        auto splat = [](float v) { return Float4{v, v, v, v}; };
        auto each = [](const Float4& x, const Float4& y, auto f) {
            return Float4{f(x[0], y[0]), f(x[1], y[1]), f(x[2], y[2]), f(x[3], y[3])};
        };
        switch (i.mac) {
        case MacOp::Nop:
            break;
        case MacOp::Mov:
            m = a;
            break;
        case MacOp::Mul:
            m = each(a, b, [](float x, float y) { return x * y; });
            break;
        case MacOp::Add:
            m = each(a, c, [](float x, float y) { return x + y; });
            break;
        case MacOp::Mad:
            m = each(each(a, b, [](float x, float y) { return x * y; }), c,
                     [](float x, float y) { return x + y; });
            break;
        case MacOp::Dp3:
            m = splat(dot3(a, b));
            break;
        case MacOp::Dph:
            m = splat(dot3(a, b) + b[3]);
            break;
        case MacOp::Dp4:
            m = splat(dot3(a, b) + a[3] * b[3]);
            break;
        case MacOp::Dst:
            m = {1.0f, a[1] * b[1], a[2], b[3]};
            break;
        case MacOp::Min:
            m = each(a, b, [](float x, float y) { return std::min(x, y); });
            break;
        case MacOp::Max:
            m = each(a, b, [](float x, float y) { return std::max(x, y); });
            break;
        case MacOp::Slt:
            m = each(a, b, [](float x, float y) { return x < y ? 1.0f : 0.0f; });
            break;
        case MacOp::Sge:
            m = each(a, b, [](float x, float y) { return x >= y ? 1.0f : 0.0f; });
            break;
        case MacOp::Arl:
            newA0 = arl(a[0]);
            break;
        }
        Float4 u{};
        switch (i.ilu) {
        case IluOp::Nop:
            break;
        case IluOp::Mov:
            u = c;
            break;
        case IluOp::Rcp:
            u = splat(rcp(c[0]));
            break;
        case IluOp::Rcc:
            u = splat(rcc(c[0]));
            break;
        case IluOp::Rsq:
            u = splat(rsq(c[0]));
            break;
        case IluOp::Exp:
            u = expp(c[0]);
            break;
        case IluOp::Log:
            u = logp(c[0]);
            break;
        case IluOp::Lit:
            u = lit(c);
            break;
        }
        auto write = [](Float4& dst, const Float4& v, std::uint8_t mask) {
            for (int k = 0; k < 4; ++k)
                if (mask & (8 >> k))
                    dst[static_cast<std::size_t>(k)] = v[static_cast<std::size_t>(k)];
        };
        auto writeOut = [&](const Float4& v) {
            if (!i.outMask)
                return;
            if (i.outIsResult) {
                write(st.outputs[i.outAddress], v, i.outMask);
                st.outputsWritten |= static_cast<std::uint16_t>(1u << i.outAddress);
            } else {
                write(st.constants[i.outAddress], v, i.outMask);
            }
        };
        if (i.mac == MacOp::Arl) {
            st.a0 = newA0;
        } else if (i.mac != MacOp::Nop) {
            if (i.macMask) {
                write(temp(i.temp), m, i.macMask);
                if (i.temp == kTempCount)
                    st.outputsWritten |= 1u << Out::Pos;
            }
            if (!i.outFromIlu)
                writeOut(m);
        }
        if (i.ilu != IluOp::Nop) {
            if (i.iluMask) {
                const std::uint8_t t = VertexProgram::iluTemp(i);
                write(temp(t), u, i.iluMask);
                if (t == kTempCount)
                    st.outputsWritten |= 1u << Out::Pos;
            }
            if (i.outFromIlu)
                writeOut(u);
        }
    }
}

// --- GLSL ----------------------------------------------------------------------------------

const char* vertexProgramHelpersGlsl() {
    return R"(float xInf() { return uintBitsToFloat(0x7F800000u); }
float xRcp(float s) { return s == 0.0 ? xInf() : 1.0 / s; }
float xRcc(float s) {
    float r = s == 0.0 ? 1.884467e+19 : 1.0 / s;
    return r > 0.0 ? clamp(r, 5.42101e-20, 1.884467e+19) : clamp(r, -1.884467e+19, -5.42101e-20);
}
float xRsq(float s) { float t = abs(s); return t == 0.0 ? xInf() : 1.0 / sqrt(t); }
vec4 xExpp(float s) { float f = floor(s); return vec4(exp2(f), s - f, exp2(s), 1.0); }
vec4 xLogp(float s) {
    float t = abs(s);
    if (t == 0.0) return vec4(-xInf(), 1.0, -xInf(), 1.0);
    if (isinf(t)) return vec4(xInf(), 1.0, xInf(), 1.0);
    uint bits = floatBitsToUint(t);
    float e = float(int((bits >> 23) & 0xFFu) - 127);
    float m = uintBitsToFloat((bits & 0x007FFFFFu) | 0x3F800000u);
    return vec4(e, m, log2(t), 1.0);
}
vec4 xLit(vec4 c) {
    float x = max(c.x, 0.0);
    float y = max(c.y, 0.0);
    float w = clamp(c.w, -127.99609375, 127.99609375);
    float z = 0.0;
    if (x > 0.0) z = y > 0.0 ? exp2(w * log2(y)) : (w == 0.0 ? 1.0 : 0.0);
    return vec4(1.0, x, z, 1.0);
}
)";
}

std::optional<GlslProgram> translateToGlsl(const VertexProgram& program, std::string* error) {
    GlslProgram g;
    std::string& s = g.statements;
    auto tempName = [](std::uint8_t n) {
        return n == kTempCount ? std::string("xOPos") : std::format("r{}", n);
    };
    for (const Instruction& i : program.instructions) {
        if (i.outMask && !i.outIsResult) {
            fail(error, "the program writes constant registers");
            return std::nullopt;
        }
        auto expr = [&](const Source& src) {
            std::string base;
            switch (src.file) {
            case RegisterFile::Temp:
                base = tempName(src.temp);
                break;
            case RegisterFile::Input:
                base = std::format("v{}", i.input);
                g.inputsRead |= static_cast<std::uint16_t>(1u << i.input);
                break;
            case RegisterFile::Constant:
                base =
                    i.relative ? std::format("xC(xA0 + {})", i.constant) : std::format("xC({})", i.constant);
                break;
            case RegisterFile::None:
                base = "vec4(0.0)";
                break;
            }
            base += swizzleText(src);
            return src.negate ? "-" + base : base;
        };
        s += std::format("    // {}\n    {{\n", disassemble(i));
        if (reads(i, 0))
            s += std::format("        vec4 a = {};\n", expr(i.a));
        if (reads(i, 1))
            s += std::format("        vec4 b = {};\n", expr(i.b));
        if (reads(i, 2))
            s += std::format("        vec4 c = {};\n", expr(i.c));
        const char* mac = nullptr;
        switch (i.mac) {
        case MacOp::Nop:
        case MacOp::Arl:
            break;
        case MacOp::Mov:
            mac = "a";
            break;
        case MacOp::Mul:
            mac = "a * b";
            break;
        case MacOp::Add:
            mac = "a + c";
            break;
        case MacOp::Mad:
            mac = "a * b + c";
            break;
        case MacOp::Dp3:
            mac = "vec4(dot(a.xyz, b.xyz))";
            break;
        case MacOp::Dph:
            mac = "vec4(dot(a.xyz, b.xyz) + b.w)";
            break;
        case MacOp::Dp4:
            mac = "vec4(dot(a, b))";
            break;
        case MacOp::Dst:
            mac = "vec4(1.0, a.y * b.y, a.z, b.w)";
            break;
        case MacOp::Min:
            mac = "min(a, b)";
            break;
        case MacOp::Max:
            mac = "max(a, b)";
            break;
        case MacOp::Slt:
            mac = "vec4(lessThan(a, b))";
            break;
        case MacOp::Sge:
            mac = "vec4(greaterThanEqual(a, b))";
            break;
        }
        const char* ilu = nullptr;
        switch (i.ilu) {
        case IluOp::Nop:
            break;
        case IluOp::Mov:
            ilu = "c";
            break;
        case IluOp::Rcp:
            ilu = "vec4(xRcp(c.x))";
            break;
        case IluOp::Rcc:
            ilu = "vec4(xRcc(c.x))";
            break;
        case IluOp::Rsq:
            ilu = "vec4(xRsq(c.x))";
            break;
        case IluOp::Exp:
            ilu = "xExpp(c.x)";
            break;
        case IluOp::Log:
            ilu = "xLogp(c.x)";
            break;
        case IluOp::Lit:
            ilu = "xLit(c)";
            break;
        }
        if (mac)
            s += std::format("        vec4 m = {};\n", mac);
        if (ilu)
            s += std::format("        vec4 u = {};\n", ilu);
        auto write = [&](const std::string& dst, const char* value, std::uint8_t mask) {
            const std::string m = maskText(mask);
            if (m.size() == 4)
                s += std::format("        {} = {};\n", dst, value);
            else
                s += std::format("        {}.{} = {}.{};\n", dst, m, value, m);
        };
        auto output = [&](const char* value) {
            if (!i.outMask)
                return;
            write(kResultGlsl[i.outAddress], value, i.outMask);
            g.outputsWritten |= static_cast<std::uint16_t>(1u << i.outAddress);
        };
        if (i.mac == MacOp::Arl) {
            s += "        xA0 = int(clamp(floor(a.x), -256.0, 192.0));\n";
        } else if (mac) {
            if (i.macMask) {
                write(tempName(i.temp), "m", i.macMask);
                if (i.temp == kTempCount)
                    g.outputsWritten |= 1u << Out::Pos;
            }
            if (!i.outFromIlu)
                output("m");
        }
        if (ilu) {
            if (i.iluMask) {
                const std::uint8_t t = VertexProgram::iluTemp(i);
                write(tempName(t), "u", i.iluMask);
                if (t == kTempCount)
                    g.outputsWritten |= 1u << Out::Pos;
            }
            if (i.outFromIlu)
                output("u");
        }
        s += "    }\n";
    }
    return g;
}

} // namespace ma::xgfx::nv2a
