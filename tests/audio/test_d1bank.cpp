#include "TestData.h"
#include "audio/D1Bank.h"
#include "audio/PcmBuffer.h"
#include "audio/Wav.h"
#include "audio/XboxAdpcm.h"
#include "core/Crc32.h"
#include "core/StringUtil.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <random>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::audio;

namespace {

void put32(std::vector<std::byte>& b, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b[at + i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

struct TestEntry {
    std::string path;
    bool streamed = false;
    WaveFormat format;
    std::vector<std::byte> data;
};

// A bank laid out as the retail ones: header, table, the resident block at
// the next 0x800 boundary, then each streamed entry at a 0x800 boundary.
std::vector<std::byte> buildBank(const std::vector<TestEntry>& entries) {
    const auto count = static_cast<std::uint32_t>(entries.size());
    const std::uint32_t tableSize = count * 48;
    const std::uint32_t residentOffset = (0x20 + tableSize + 0x7FF) & ~0x7FFu;
    std::uint32_t residentSize = 0;
    for (const auto& e : entries)
        if (!e.streamed)
            residentSize += static_cast<std::uint32_t>(e.data.size());
    std::vector<std::byte> bank(residentOffset + residentSize);
    put32(bank, 0x00, kD1BankMagic);
    put32(bank, 0x04, residentSize);
    put32(bank, 0x08, count);
    put32(bank, 0x0c, tableSize);
    put32(bank, 0x10, 0x800);
    put32(bank, 0x14, 0x20);
    put32(bank, 0x18, residentOffset);
    std::uint32_t residentPos = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const TestEntry& e = entries[i];
        const std::size_t at = 0x20 + i * 48;
        std::uint32_t offset = 0;
        if (e.streamed) {
            offset = (static_cast<std::uint32_t>(bank.size()) + 0x7FF) & ~0x7FFu;
            bank.resize(offset + e.data.size());
            std::copy(e.data.begin(), e.data.end(), bank.begin() + offset);
        } else {
            offset = residentPos;
            std::copy(e.data.begin(), e.data.end(), bank.begin() + residentOffset + residentPos);
            residentPos += static_cast<std::uint32_t>(e.data.size());
        }
        put32(bank, at + 0x00, crc32::hashStringNoCase(e.path));
        put32(bank, at + 0x04, offset);
        put32(bank, at + 0x08, e.streamed ? 1 : 0);
        put32(bank, at + 0x0c, 0xCDCDCDCD); // tool garbage
        put32(bank, at + 0x10, static_cast<std::uint32_t>(e.data.size()));
        e.format.write(bank.data() + at + 0x1c);
    }
    return bank;
}

std::vector<std::byte> bytes(std::size_t n, int seed) {
    std::vector<std::byte> v(n);
    for (std::size_t i = 0; i < n; ++i)
        v[i] = static_cast<std::byte>((i * 7 + static_cast<std::size_t>(seed)) & 0xFF);
    return v;
}

std::vector<TestEntry> sampleEntries() {
    std::vector<TestEntry> entries;
    auto adpcm = bytes(36 * 3, 1);
    for (std::size_t b = 0; b < 3; ++b) {
        adpcm[b * 36 + 2] = std::byte{5}; // step index
        adpcm[b * 36 + 3] = std::byte{0};
    }
    entries.push_back({"\\Sound\\Effects\\sfx_test.wav", false, WaveFormat::xboxAdpcm(1, 22050), adpcm});
    entries.push_back({"\\Sound\\Effects\\second.wav", false, WaveFormat::pcm(1, 22050, 16), bytes(100, 2)});
    entries.push_back({"\\Music\\Wrapper.wav", true, WaveFormat::pcm(6, 48000, 16), bytes(12 * 300, 3)});
    return entries;
}

std::shared_ptr<const RandomAccessFile> memoryFile(std::vector<std::byte> data) {
    return std::make_shared<MemoryFile>(std::move(data));
}

} // namespace

TEST(D1Bank, OpensAndIndexesASyntheticBank) {
    const auto entries = sampleEntries();
    std::string error;
    const auto bank = D1Bank::open(memoryFile(buildBank(entries)), &error);
    ASSERT_TRUE(bank) << error;
    EXPECT_EQ(bank->header().entryCount, 3u);
    EXPECT_EQ(bank->header().residentDataOffset, 0x800u);
    EXPECT_EQ(bank->header().residentSize, 36u * 3 + 100);
    ASSERT_EQ(bank->entries().size(), 3u);

    const D1BankEntry* sfx = bank->findPath("\\sound\\effects\\SFX_TEST.WAV");
    ASSERT_NE(sfx, nullptr);
    EXPECT_FALSE(sfx->streamed());
    EXPECT_EQ(sfx->format, WaveFormat::xboxAdpcm(1, 22050));
    EXPECT_EQ(sfx->runtimePointer, 0xCDCDCDCDu);
    EXPECT_EQ(bank->residentData(*sfx).size(), 108u);
    EXPECT_TRUE(std::equal(entries[0].data.begin(), entries[0].data.end(), bank->residentData(*sfx).begin()));
    EXPECT_EQ(bank->dataOffset(*sfx), 0x800u);

    const D1BankEntry* second = bank->findPath("\\Sound\\Effects\\second.wav");
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->offset, 108u);
    EXPECT_EQ(bank->dataOffset(*second), 0x800u + 108u);

    const D1BankEntry* music = bank->find(crc32::hashStringNoCase("\\Music\\Wrapper.wav"));
    ASSERT_NE(music, nullptr);
    EXPECT_TRUE(music->streamed());
    EXPECT_TRUE(bank->residentData(*music).empty());
    EXPECT_EQ(music->offset % 0x800, 0u);
    const auto data = bank->readAll(*music);
    ASSERT_TRUE(data);
    EXPECT_EQ(*data, entries[2].data);
    // Partial reads, from the middle and past the end.
    std::vector<std::byte> part(64);
    EXPECT_EQ(bank->read(*music, 100, part), 64u);
    EXPECT_TRUE(std::equal(part.begin(), part.end(), entries[2].data.begin() + 100));
    EXPECT_EQ(bank->read(*music, music->size - 10, part), 10u);
    EXPECT_EQ(bank->read(*music, music->size, part), 0u);
    EXPECT_EQ(bank->find(0x12345678), nullptr);

    // The resident ADPCM decodes.
    const auto pcm = PcmBuffer::decode(sfx->format, bank->residentData(*sfx));
    ASSERT_TRUE(pcm);
    EXPECT_EQ(pcm->frames(), 192u);
}

TEST(D1Bank, EntriesFromElsewhereAndEmptyBanks) {
    const auto bank = D1Bank::open(memoryFile(buildBank(sampleEntries())));
    ASSERT_TRUE(bank);
    // A resident entry that is not this bank's reads nothing.
    D1BankEntry foreign = bank->entries()[0];
    foreign.offset = 100;
    foreign.size = 5000;
    std::vector<std::byte> out(64);
    EXPECT_TRUE(bank->residentData(foreign).empty());
    EXPECT_EQ(bank->read(foreign, 0, out), 0u);
    EXPECT_FALSE(bank->readAll(foreign));

    // A bank with no entries at all opens and finds nothing.
    const auto empty = D1Bank::open(memoryFile(buildBank({})));
    ASSERT_TRUE(empty);
    EXPECT_TRUE(empty->entries().empty());
    EXPECT_EQ(empty->findPath("\\Music\\Wrapper.wav"), nullptr);
}

TEST(D1Bank, TheLastEntryOfAHashWins) {
    auto entries = sampleEntries();
    entries[1].path = entries[0].path;
    const auto bank = D1Bank::open(memoryFile(buildBank(entries)));
    ASSERT_TRUE(bank);
    const D1BankEntry* e = bank->findPath(entries[0].path);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e, &bank->entries()[1]);
}

TEST(D1Bank, RejectsMalformedBanks) {
    const auto good = buildBank(sampleEntries());
    std::string error;
    const auto expectFail = [&](std::vector<std::byte> b, const char* what) {
        error.clear();
        EXPECT_FALSE(D1Bank::open(memoryFile(std::move(b)), &error)) << what;
        EXPECT_FALSE(error.empty()) << what;
    };
    auto b = good;
    b[0] = std::byte{0};
    expectFail(b, "magic");
    expectFail(std::vector<std::byte>(good.begin(), good.begin() + 20), "short header");
    b = good;
    put32(b, 0x08, 4); // four entries in a three-entry table
    expectFail(b, "count");
    b = good;
    put32(b, 0x0c, 0x7FFFFFF0); // table past the end
    expectFail(b, "table size");
    b = good;
    put32(b, 0x04, static_cast<std::uint32_t>(good.size())); // resident block past the end
    expectFail(b, "resident size");
    b = good;
    put32(b, 0x20 + 48 + 0x10, 5000); // resident entry past its block
    expectFail(b, "resident entry");
    b = good;
    put32(b, 0x20 + 96 + 0x04, 0x7FFFF800); // streamed entry past the file
    expectFail(b, "streamed entry");
    EXPECT_FALSE(D1Bank::open(nullptr, &error));
}

TEST(D1Bank, SurvivesRandomCorruption) {
    const auto good = buildBank(sampleEntries());
    std::mt19937 rng(1234);
    for (int round = 0; round < 500; ++round) {
        auto b = good;
        const int flips = 1 + static_cast<int>(rng() % 8);
        for (int i = 0; i < flips; ++i)
            b[rng() % 0x100] = static_cast<std::byte>(rng() & 0xFF); // header and table
        if (rng() % 4 == 0)
            b.resize(rng() % b.size());
        const auto bank = D1Bank::open(memoryFile(b));
        if (!bank)
            continue;
        for (const auto& e : bank->entries()) {
            const auto data = bank->readAll(e);
            ASSERT_TRUE(data);
            (void)PcmBuffer::decode(e.format, *data); // may refuse the format, must not crash
        }
    }
}

TEST(Wav, HeadersForPcmAdpcmAndSurround) {
    auto h = wavHeader(WaveFormat::pcm(2, 44100, 16), 400);
    ASSERT_EQ(h.size(), 44u);
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(h.data()), 4), "RIFF");
    EXPECT_EQ(loadLE<std::uint32_t>(h.data() + 4), 36u + 400u);
    EXPECT_EQ(loadLE<std::uint32_t>(h.data() + 16), 16u);
    EXPECT_EQ(loadLE<std::uint32_t>(h.data() + 40), 400u);

    h = wavHeader(WaveFormat::pcm(6, 48000, 16), 1200);
    ASSERT_EQ(h.size(), 68u); // 40-byte WAVE_FORMAT_EXTENSIBLE
    EXPECT_EQ(loadLE<std::uint16_t>(h.data() + 20), kFormatExtensible);
    EXPECT_EQ(loadLE<std::uint32_t>(h.data() + 40), 0x3Fu); // FL FR FC LFE BL BR

    h = wavHeader(WaveFormat::xboxAdpcm(1, 22050), 36);
    ASSERT_EQ(h.size(), 48u);
    EXPECT_EQ(loadLE<std::uint16_t>(h.data() + 20), kFormatXboxAdpcm);
    EXPECT_EQ(loadLE<std::uint16_t>(h.data() + 36), 2u);  // cbSize
    EXPECT_EQ(loadLE<std::uint16_t>(h.data() + 38), 64u); // samples per block

    const std::int16_t s[] = {1, -2};
    const auto wav = makeWav(1, 22050, s);
    ASSERT_EQ(wav.size(), 48u);
    EXPECT_EQ(loadLE<std::int16_t>(wav.data() + 46), -2);
}

// ---------------------------------------------------------------------------
// Retail: every entry of the seven banks in the disc's Audio folder decodes.

namespace {

struct RetailBank {
    const char* name;
    std::uint32_t count;
    bool resident;
};

constexpr RetailBank kRetailBanks[] = {
    {"SFX.d1Bank", 148, true},         {"SFX_English.d1Bank", 275, false}, {"SFX_French.d1Bank", 275, false},
    {"SFX_German.d1Bank", 275, false}, {"Music.d1Bank", 11, false},        {"MusicB.d1Bank", 7, false},
    {"MusicC.d1Bank", 7, false},
};

std::filesystem::path findCaseless(const std::filesystem::path& dir, std::string_view name) {
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (str::iequals(str::fromPath(e.path().filename()), name))
            return e.path();
    return {};
}

class RetailD1Bank : public ::testing::TestWithParam<RetailBank> {};

} // namespace

TEST_P(RetailD1Bank, EveryEntryDecodes) {
    MA_REQUIRE_GAME_DATA();
    const auto* loc = test::gameData();
    if (loc->isImage)
        GTEST_SKIP() << "reading banks from a disc image needs the vfs module";
    const RetailBank& expected = GetParam();
    const auto audioDir = findCaseless(loc->path, "Audio");
    ASSERT_FALSE(audioDir.empty());
    const auto path = findCaseless(audioDir, expected.name);
    ASSERT_FALSE(path.empty()) << expected.name;
    std::shared_ptr<const RandomAccessFile> file = OsFile::open(path);
    ASSERT_TRUE(file);
    std::string error;
    const auto bank = D1Bank::open(file, &error);
    ASSERT_TRUE(bank) << error;
    const auto& h = bank->header();
    EXPECT_EQ(h.entryCount, expected.count);
    EXPECT_EQ(h.entryTableSize, expected.count * 48);
    EXPECT_EQ(h.alignment, 0x800u);
    EXPECT_EQ(h.entryTableOffset, 0x20u);
    EXPECT_EQ(h.residentDataOffset, (0x20 + h.entryTableSize + 0x7FF) & ~0x7FFu);
    EXPECT_EQ(h.residentSize != 0, expected.resident);

    std::vector<std::byte> chunk;
    std::vector<std::int16_t> pcm;
    std::uint64_t totalFrames = 0;
    for (const D1BankEntry& e : bank->entries()) {
        SCOPED_TRACE(std::format("entry {:#010x}", e.nameHash));
        EXPECT_EQ(e.streamed(), !expected.resident);
        EXPECT_EQ(e.loopStart, 0u);
        EXPECT_EQ(e.loopLength, 0u);
        ASSERT_TRUE(isPlayableFormat(e.format, &error)) << error;
        ASSERT_EQ(e.size % e.format.blockAlign, 0u);
        if (e.streamed()) {
            EXPECT_EQ(e.offset % 0x800, 0u);
        }
        // Decode it all, in chunks of whole blocks.
        const std::size_t chunkBytes = static_cast<std::size_t>(e.format.blockAlign) * 8192;
        std::uint64_t frames = 0;
        for (std::uint64_t pos = 0; pos < e.size; pos += chunk.size()) {
            chunk.resize(static_cast<std::size_t>(std::min<std::uint64_t>(chunkBytes, e.size - pos)));
            ASSERT_EQ(bank->read(e, pos, chunk), chunk.size());
            if (e.format.isXboxAdpcm()) {
                // The block invariants the decoder relies on (mono in retail).
                for (std::size_t b = 0; b < chunk.size(); b += 36) {
                    ASSERT_LE(static_cast<int>(chunk[b + 2]), adpcm::kMaxStepIndex);
                    ASSERT_EQ(static_cast<int>(chunk[b + 3]), 0);
                    ASSERT_EQ(static_cast<int>(chunk[b + 35]) >> 4, 0) << "padding nibble";
                }
            }
            pcm.clear();
            ASSERT_TRUE(decodeAppend(e.format, chunk, pcm));
            frames += pcm.size() / e.format.channels;
        }
        EXPECT_EQ(frames, e.format.framesIn(e.size));
        EXPECT_GT(frames, 0u);
        totalFrames += frames;
    }
    EXPECT_GT(totalFrames, 0u);
    if (std::string_view(expected.name) == "Music.d1Bank") {
        const D1BankEntry* wrapper = bank->findPath("\\Music\\Wrapper.wav");
        ASSERT_NE(wrapper, nullptr);
        EXPECT_EQ(wrapper->nameHash, 0x4AC85D8Au);
        EXPECT_EQ(wrapper->format, WaveFormat::pcm(6, 48000, 16));
    }
}

INSTANTIATE_TEST_SUITE_P(AllBanks, RetailD1Bank, ::testing::ValuesIn(kRetailBanks),
                         [](const ::testing::TestParamInfo<RetailBank>& bank) {
                             std::string n = bank.param.name;
                             return n.substr(0, n.find('.'));
                         });
