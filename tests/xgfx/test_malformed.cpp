// Malformed input: the XBE reader, the embedded shader loaders, the vertex
// program and declaration parsers, the NV2A reference and translation and the
// combiner generator, fed truncated, corrupted and random data, return
// errors and never crash or read out of bounds (meaningful under the
// sanitizers). Fixed seeds keep the runs repeatable.

#include "xgfx/Combiners.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/VertexProgram.h"
#include "xgfx/Xbe.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

using namespace ma;
using namespace ma::xgfx;

namespace {

// A small XBE whose one section holds `data` at 0x20000 (the same shape as
// test_state.cpp's).
std::vector<std::byte> smallXbe(std::span<const std::uint32_t> data) {
    std::vector<std::byte> b(0x400 + data.size() * 4);
    auto put = [&](std::size_t o, std::uint32_t v) { std::memcpy(b.data() + o, &v, 4); };
    std::memcpy(b.data(), "XBEH", 4);
    put(0x104, 0x10000);
    put(0x11C, 1);
    put(0x120, 0x10200);
    put(0x200 + 4, 0x20000);
    put(0x200 + 8, static_cast<std::uint32_t>(data.size() * 4));
    put(0x200 + 12, 0x400);
    put(0x200 + 16, static_cast<std::uint32_t>(data.size() * 4));
    put(0x200 + 20, 0x10300);
    std::memcpy(b.data() + 0x300, ".data", 6);
    std::memcpy(b.data() + 0x400, data.data(), data.size() * 4);
    return b;
}

// Every loader at every listed address and a few others.
void loadEverything(const XbeImage& xbe) {
    std::string e;
    for (const auto& p : kEmbeddedVertexPrograms)
        (void)loadEmbeddedVertexProgram(xbe, p.address, &e);
    for (std::uint32_t d : kEmbeddedDeclarations)
        (void)loadEmbeddedDeclaration(xbe, d, &e);
    for (const auto& p : kEmbeddedPixelShaders)
        (void)loadEmbeddedPixelShader(xbe, p.address, &e);
    for (std::uint32_t a : {0x20000u, 0x20004u, 0x20010u, 0xFFFFFFFCu, 0u}) {
        (void)loadEmbeddedVertexProgram(xbe, a, &e);
        (void)loadEmbeddedDeclaration(xbe, a, &e);
        (void)loadEmbeddedPixelShader(xbe, a, &e);
        EXPECT_TRUE(xbe.read(a, std::numeric_limits<std::size_t>::max()).empty());
    }
}

// Runs, translates and disassembles a program that decoded.
void exercise(const nv2a::VertexProgram& p, std::mt19937& rng) {
    nv2a::ExecutionState st;
    std::uniform_real_distribution<float> any(-1e6f, 1e6f);
    for (auto& v : st.inputs)
        v = {any(rng), any(rng), std::numeric_limits<float>::quiet_NaN(),
             std::numeric_limits<float>::infinity()};
    for (auto& c : st.constants)
        c = {any(rng), -std::numeric_limits<float>::infinity(), any(rng), 3e38f};
    nv2a::execute(p, st);
    std::string e;
    (void)nv2a::translateToGlsl(p, &e);
    (void)nv2a::disassemble(p);
}

} // namespace

TEST(Malformed, XbeImagesTruncatedAndCorrupted) {
    std::vector<std::uint32_t> data(64);
    data[0] = kVertexProgramType | (2u << 16);
    const auto good = smallXbe(data);
    ASSERT_TRUE(XbeImage::parse(good));
    // Every truncation.
    for (std::size_t n = 0; n < good.size(); n += 3) {
        std::string e;
        const auto x = XbeImage::parse(std::vector<std::byte>(good.begin(), good.begin() + n), &e);
        if (x)
            loadEverything(*x);
        else
            EXPECT_FALSE(e.empty());
    }
    // Header and section table fields set to random values.
    std::mt19937 rng(1234);
    const std::size_t fields[] = {0x104, 0x11C, 0x120, 0x204, 0x208, 0x20C, 0x210, 0x214};
    for (int i = 0; i < 4000; ++i) {
        auto b = good;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t v = (rng() & 1) ? rng() : rng() & 0x3FF;
            std::memcpy(b.data() + fields[rng() % std::size(fields)], &v, 4);
        }
        if (const auto x = XbeImage::parse(std::move(b)))
            loadEverything(*x);
    }
    // Random bytes behind a valid magic.
    for (int i = 0; i < 500; ++i) {
        std::vector<std::byte> b(0x178 + rng() % 0x400);
        for (auto& v : b)
            v = static_cast<std::byte>(rng());
        std::memcpy(b.data(), "XBEH", 4);
        if (const auto x = XbeImage::parse(std::move(b)))
            loadEverything(*x);
    }
}

TEST(Malformed, VertexProgramsRandomAndTruncated) {
    std::mt19937 rng(99);
    int decoded = 0;
    for (int i = 0; i < 20000; ++i) {
        const std::uint32_t count = 1 + rng() % 12;
        std::vector<std::uint32_t> words(1 + count * 4);
        words[0] = kVertexProgramType | (count << 16);
        for (std::size_t w = 1; w < words.size(); ++w)
            words[w] = rng();
        // Steer most instructions to decodable opcodes and register files.
        for (std::uint32_t n = 0; n < count; ++n) {
            std::uint32_t* in = &words[1 + n * 4];
            in[0] = 0;
            if (rng() % 4 != 0) {
                in[1] = (in[1] & ~(0xFu << 21)) | ((rng() % 14) << 21);
                in[2] |= (1u << 26) | (1u << 11);
                in[3] |= 1u << 28;
                in[2] &= ~(0xFu << 28 | 0xFu << 13);
                in[2] |= (rng() % 13) << 28 | (rng() % 13) << 13;
                in[3] = (in[3] & ~(0xFu << 20)) | ((rng() % 13) << 20);
            }
        }
        std::string e;
        const auto p = nv2a::parseVertexProgram(std::span<const std::uint32_t>(words), &e);
        if (p) {
            ++decoded;
            exercise(*p, rng);
        } else {
            EXPECT_FALSE(e.empty());
        }
        // The same words cut short, as bytes.
        const std::size_t cut = rng() % (words.size() * 4 + 1);
        (void)nv2a::parseVertexProgram(std::as_bytes(std::span(words)).first(cut), &e);
    }
    EXPECT_GT(decoded, 100); // the steering reached the reference and the translator
    // Headers that claim more than they have, or nothing.
    const std::uint32_t lying[] = {kVertexProgramType | (136u << 16), 0, 0};
    EXPECT_FALSE(nv2a::parseVertexProgram(std::span<const std::uint32_t>(lying)));
    EXPECT_FALSE(nv2a::parseVertexProgram(std::span<const std::uint32_t>()));
    EXPECT_FALSE(nv2a::parseVertexProgram(std::span<const std::byte>()));
}

TEST(Malformed, DeclarationsRandom) {
    std::mt19937 rng(7);
    for (int i = 0; i < 20000; ++i) {
        std::vector<std::uint32_t> tokens(1 + rng() % 24);
        for (auto& t : tokens) {
            switch (rng() % 4) {
            case 0:
                t = D3DVSD_REG(static_cast<std::uint32_t>(rng() % 20),
                               static_cast<std::uint32_t>(rng() % 6) * 0x10 + 2);
                break;
            case 1:
                t = D3DVSD_STREAM(static_cast<std::uint32_t>(rng() % 2));
                break;
            case 2:
                t = D3DVSD_SKIP(static_cast<std::uint32_t>(rng() % 16));
                break;
            default:
                t = static_cast<std::uint32_t>(rng());
                break;
            }
        }
        if (rng() % 2)
            tokens.back() = D3DVSD_END;
        std::string e;
        if (const auto d = parseVertexDeclaration(tokens, &e))
            (void)bindDeclaration(*d, &e);
        else
            EXPECT_FALSE(e.empty());
    }
    for (std::uint32_t fvf = 0; fvf < 0x10000; fvf += 7)
        (void)bindFvf(fvf | ((fvf * 2654435761u) & 0xFFFF0000u));
}

TEST(Malformed, PixelShaderDefinitionsRandom) {
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> unit(-2.0f, 2.0f);
    int generated = 0;
    for (int i = 0; i < 5000; ++i) {
        D3DPIXELSHADERDEF d;
        auto* w = reinterpret_cast<std::uint32_t*>(&d);
        for (std::size_t k = 0; k < sizeof(d) / 4; ++k)
            w[k] = rng();
        if (rng() % 2) {
            // Mostly readable registers, so that generation gets past its checks.
            for (std::uint32_t* words : {d.PSRGBInputs, d.PSAlphaInputs})
                for (int s = 0; s < 8; ++s)
                    words[s] &= 0xE5E5E5E5u;
            for (std::uint32_t* words : {d.PSRGBOutputs, d.PSAlphaOutputs})
                for (int s = 0; s < 8; ++s)
                    words[s] &= 0xFFFFF444u;
            d.PSFinalCombinerInputsABCD &= 0xE5E5E5E5u;
            d.PSFinalCombinerInputsEFG &= 0xE5E5E5FFu;
            d.PSTextureModes = 0;
            for (std::uint32_t t = 0; t < 4; ++t)
                d.PSTextureModes |= static_cast<std::uint32_t>(rng() % 6) << (t * 5);
            d.PSCombinerCount =
                static_cast<std::uint32_t>(rng() % 9) | (static_cast<std::uint32_t>(rng()) & 0x11100u);
        }
        const combiners::Program p = combiners::withLibraryFinalCombiner(combiners::fromDefinition(d),
                                                                         (rng() & 1) != 0, (rng() & 1) != 0);
        const std::array<render::TextureKind, 4> bound{render::TextureKind::Tex2D, render::TextureKind::Cube,
                                                       render::TextureKind::None, render::TextureKind::Tex2D};
        std::string e;
        if (combiners::generateGlsl(p, combiners::stageTextures(p, bound), &e))
            ++generated;
        combiners::EvalInputs in;
        for (auto& t : in.textures)
            t = {unit(rng), unit(rng), unit(rng), unit(rng)};
        in.v0 = {unit(rng), unit(rng), unit(rng), unit(rng)};
        const combiners::Float4 out = combiners::evaluate(p, in);
        for (float v : out)
            EXPECT_TRUE(v >= 0.0f && v <= 1.0f);
    }
    EXPECT_GT(generated, 100);
}
