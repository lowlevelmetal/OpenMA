#include "core/File.h"
#include "fmt/ChunkIO.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::fmt;

namespace {

std::span<const std::byte> bytesOf(std::string_view s) {
    return std::as_bytes(std::span(s.data(), s.size()));
}

void putU32(std::vector<std::byte>& out, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

void appendU32(std::vector<std::byte>& out, std::uint32_t v) {
    out.resize(out.size() + 4);
    putU32(out, out.size() - 4, v);
}

// Two top-level chunks: 'AAAA' with children 'one ', 'two ', 'one ' and
// 'BBBB' with 'zzz '.
std::vector<std::byte> sampleFile() {
    ChunkWriter w;
    EXPECT_TRUE(w.writeValue(fourcc("AAAA"), fourcc("one "), std::uint32_t{1}));
    EXPECT_TRUE(w.writeChunk(fourcc("AAAA"), fourcc("two "), bytesOf("hello")));
    EXPECT_TRUE(w.writeValue(fourcc("AAAA"), fourcc("one "), std::uint32_t{3}));
    EXPECT_TRUE(w.writeValue(fourcc("BBBB"), fourcc("zzz "), std::uint8_t{7}));
    return w.finish();
}

} // namespace

TEST(ChunkIO, FourccPutsTheFirstCharacterInTheLowestByte) {
    static_assert(fourcc("PIC ") == 0x20434950u);
    static_assert(fourcc("hgt ") == 0x20746768u);
    EXPECT_EQ(fourccName(fourcc("TEXT")), "TEXT");
    EXPECT_EQ(fourccName(0x01434950u), "PIC?");
}

TEST(ChunkIO, WriterLaysOutTheHeaderAndChunks) {
    const auto file = sampleFile();
    ASSERT_GE(file.size(), kChunkFileHeaderSize);
    EXPECT_TRUE(isChunkFile(file));
    EXPECT_EQ(loadLE<std::uint32_t>(file.data() + 0x00), 0x00010000u);
    EXPECT_EQ(loadLE<std::uint32_t>(file.data() + 0x04), 0x6349474du); // 'MGIc'
    EXPECT_EQ(loadLE<std::uint32_t>(file.data() + 0x08), file.size());
    EXPECT_EQ(loadLE<std::uint32_t>(file.data() + 0x0c), 2u); // top-level chunks
    // The first top chunk: tag, 0, size (header + 3 children), child count.
    const std::byte* top = file.data() + 0x20;
    EXPECT_EQ(loadLE<std::uint32_t>(top), fourcc("AAAA"));
    EXPECT_EQ(loadLE<std::uint32_t>(top + 4), 0u);
    EXPECT_EQ(loadLE<std::uint32_t>(top + 8), 16u + (8 + 4) + (8 + 5) + (8 + 4));
    EXPECT_EQ(loadLE<std::uint32_t>(top + 12), 3u);
    // Its first child: tag, size including the 8-byte header, payload.
    EXPECT_EQ(loadLE<std::uint32_t>(top + 16), fourcc("one "));
    EXPECT_EQ(loadLE<std::uint32_t>(top + 20), 12u);

    const auto tree = listChunks(file);
    ASSERT_TRUE(tree);
    ASSERT_EQ(tree->size(), 2u);
    EXPECT_EQ((*tree)[0].chunk.tag, fourcc("AAAA"));
    ASSERT_EQ((*tree)[0].children.size(), 3u);
    EXPECT_EQ((*tree)[0].children[1].tag, fourcc("two "));
    EXPECT_EQ((*tree)[0].children[1].size, 13u);
    ASSERT_EQ((*tree)[1].children.size(), 1u);
    EXPECT_EQ((*tree)[1].children[0].tag, fourcc("zzz "));
}

TEST(ChunkIO, WriterRefusesZeroTagsAndEmptyPayloads) {
    // MA 0x200230 ChunkIO::WriteChunk
    ChunkWriter w;
    EXPECT_FALSE(w.writeChunk(0, fourcc("one "), bytesOf("x")));
    EXPECT_FALSE(w.writeChunk(fourcc("AAAA"), 0, bytesOf("x")));
    EXPECT_FALSE(w.writeChunk(fourcc("AAAA"), fourcc("one "), {}));
}

TEST(ChunkIO, OpenChecksTheMagicBeforeTheVersion) {
    // MA 0x200850 ChunkIO::ReadHeader; AttachStream reports a bad magic for
    // any failure.
    auto file = sampleFile();
    ChunkReader reader;
    std::string error;
    putU32(file, 0, 0x00020000);
    putU32(file, 4, 0x12345678);
    EXPECT_FALSE(reader.open(file, &error));
    EXPECT_NE(error.find("MGIc"), std::string::npos);
    EXPECT_EQ(reader.lastError(), ChunkError::BadMagic);

    putU32(file, 4, kChunkFileMagic);
    EXPECT_FALSE(reader.open(file, &error));
    EXPECT_NE(error.find("version"), std::string::npos);
    EXPECT_EQ(reader.lastError(), ChunkError::BadMagic);

    EXPECT_FALSE(reader.open(std::span(file).first(31), &error));
    EXPECT_FALSE(isChunkFile(std::span(file).first(31)));
}

TEST(ChunkIO, FindChunkFromStartOrOnFromThePreviousHit) {
    // MA 0x2003a0 ChunkIO::FindChunk
    const auto file = sampleFile();
    ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    EXPECT_EQ(reader.topChunkCount(), 2u);
    ASSERT_TRUE(reader.openChunk(fourcc("AAAA")));
    EXPECT_EQ(reader.currentTopChunk().offset, 0x20u);
    EXPECT_EQ(reader.currentTopChunk().childCount, 3u);

    // Continuing needs a previous hit.
    EXPECT_FALSE(reader.findChunk(fourcc("one "), false));
    EXPECT_EQ(reader.lastError(), ChunkError::NoChunkOpen);

    std::uint32_t value = 0;
    ASSERT_TRUE(reader.findChunk(fourcc("one "), true));
    ASSERT_TRUE(reader.readValue(value));
    EXPECT_EQ(value, 1u);
    // On from the first 'one ' finds the second one.
    ASSERT_TRUE(reader.findChunk(fourcc("one "), false));
    ASSERT_TRUE(reader.readValue(value));
    EXPECT_EQ(value, 3u);
    // 'two ' lies behind the cursor now: continuing misses it...
    EXPECT_FALSE(reader.findChunk(fourcc("two "), false));
    // ...a search from the start finds it.
    ASSERT_TRUE(reader.findChunk(fourcc("two "), true));
    const auto data = reader.chunkData();
    ASSERT_TRUE(data);
    EXPECT_EQ(data->size(), 5u);
    EXPECT_EQ(static_cast<char>((*data)[0]), 'h');
    EXPECT_EQ(reader.chunkDataSize().value_or(0), 5u);
    EXPECT_EQ(reader.currentChildTag(), fourcc("two "));

    // A child of the other top chunk is not found in this one.
    EXPECT_FALSE(reader.findChunk(fourcc("zzz "), true));
    ASSERT_TRUE(reader.openChunk(fourcc("BBBB")));
    ASSERT_TRUE(reader.findChunk(fourcc("zzz "), true));
    std::uint8_t byte = 0;
    ASSERT_TRUE(reader.readValue(byte));
    EXPECT_EQ(byte, 7u);
}

TEST(ChunkIO, ReadingWithoutAChildFails) {
    // MA 0x2004f0 ChunkIO::ReadChunkData and 0x2005b0 GetChunkDataSize.
    const auto file = sampleFile();
    ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    EXPECT_FALSE(reader.chunkData());
    EXPECT_EQ(reader.lastError(), ChunkError::NoChunkOpen);
    EXPECT_FALSE(reader.chunkDataSize());
    EXPECT_EQ(reader.lastError(), ChunkError::NoTopChunk);
    ASSERT_TRUE(reader.openChunk(fourcc("AAAA")));
    EXPECT_FALSE(reader.chunkData());
    // GetChunkDataSize needs only a top chunk: with no child its size is 0 - 8.
    EXPECT_EQ(reader.chunkDataSize().value_or(0), 0xFFFFFFF8u);
    EXPECT_FALSE(reader.openChunk(fourcc("CCCC")));
    EXPECT_FALSE(reader.findChunk(fourcc("one "), true));
    EXPECT_EQ(reader.lastError(), ChunkError::NoChunkOpen);
    EXPECT_FALSE(reader.openChunk(0));
    EXPECT_EQ(reader.lastError(), ChunkError::InvalidArgument);
}

TEST(ChunkIO, ReadValueCopiesOnlyWhatFits) {
    const auto file = sampleFile();
    ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    ASSERT_TRUE(reader.openChunk(fourcc("BBBB")));
    ASSERT_TRUE(reader.findChunk(fourcc("zzz "), true));
    // A 1-byte payload over a 4-byte variable leaves its other bytes alone.
    std::uint32_t value = 0xAABBCC00u;
    ASSERT_TRUE(reader.readValue(value));
    EXPECT_EQ(value, 0xAABBCC07u);
}

TEST(ChunkIO, MalformedSizesFailWithoutHanging) {
    auto file = sampleFile();
    // A child of size 0 (the original would read its header forever).
    auto zero = file;
    putU32(zero, 0x20 + 16 + 4, 0);
    ChunkReader reader;
    ASSERT_TRUE(reader.open(zero));
    ASSERT_TRUE(reader.openChunk(fourcc("AAAA")));
    EXPECT_FALSE(reader.findChunk(fourcc("two "), true));
    EXPECT_EQ(reader.lastError(), ChunkError::ReadFailed);
    EXPECT_FALSE(listChunks(zero));

    // A child running past the end of the data.
    auto big = file;
    putU32(big, 0x20 + 16 + 4, 0x7FFFFFF0u);
    ASSERT_TRUE(reader.open(big));
    ASSERT_TRUE(reader.openChunk(fourcc("AAAA")));
    ASSERT_TRUE(reader.findChunk(fourcc("one "), true));
    EXPECT_FALSE(reader.chunkData());
    EXPECT_EQ(reader.lastError(), ChunkError::ReadFailed);
    std::string error;
    EXPECT_FALSE(listChunks(big, &error));
    EXPECT_FALSE(error.empty());

    // A top-level chunk size that leads nowhere: the scan stops at the
    // header's count + 1.
    auto top = file;
    putU32(top, 0x20 + 8, 0);
    ASSERT_TRUE(reader.open(top));
    EXPECT_FALSE(reader.openChunk(fourcc("BBBB")));
    EXPECT_TRUE(reader.openChunk(fourcc("AAAA")));
}

TEST(ChunkIO, TheChunkDirectoryLocatesTopChunks) {
    // MA 0x200770 ChunkIO::ReadDirectory and 0x200040 FindDirectoryEntry:
    // header flag bit 0, then {size, count, capacity, entriesOffset} and
    // 20-byte entries {offset, tag, reserved, size, childCount}.
    const auto plain = sampleFile();
    const auto tree = listChunks(plain);
    ASSERT_TRUE(tree);
    constexpr std::uint32_t kDirSize = 16 + 2 * 20;
    std::vector<std::byte> file(plain.begin(), plain.begin() + 0x20);
    putU32(file, 0x10, 1);
    appendU32(file, kDirSize);
    appendU32(file, 2);  // count
    appendU32(file, 2);  // capacity
    appendU32(file, 16); // the entries follow
    // The directory lists 'BBBB' first; offsets are of the moved chunks.
    const std::uint32_t shift = kDirSize;
    for (const auto* t : {&(*tree)[1], &(*tree)[0]}) {
        appendU32(file, t->chunk.offset + shift);
        appendU32(file, t->chunk.tag);
        appendU32(file, 0);
        appendU32(file, t->chunk.size);
        appendU32(file, t->chunk.childCount);
    }
    file.insert(file.end(), plain.begin() + 0x20, plain.end());
    putU32(file, 0x08, static_cast<std::uint32_t>(file.size()));

    ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    EXPECT_TRUE(reader.hasDirectory());
    ASSERT_TRUE(reader.openChunk(fourcc("BBBB")));
    EXPECT_EQ(reader.currentTopChunk().offset, (*tree)[1].chunk.offset + shift);
    ASSERT_TRUE(reader.findChunk(fourcc("zzz "), true));
    std::uint8_t byte = 0;
    ASSERT_TRUE(reader.readValue(byte));
    EXPECT_EQ(byte, 7u);
    ASSERT_TRUE(reader.openChunk(fourcc("AAAA")));
    ASSERT_TRUE(reader.findChunk(fourcc("two "), true));
    // A full directory with as many entries as the header counts does not
    // scan on.
    EXPECT_FALSE(reader.openChunk(fourcc("CCCC")));

    const auto listed = listChunks(file);
    ASSERT_TRUE(listed);
    EXPECT_EQ(listed->size(), 2u);
}
