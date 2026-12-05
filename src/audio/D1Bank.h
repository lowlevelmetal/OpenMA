#pragma once

// The game's sound banks, D:\Audio\*.d1Bank (docs/formats/d1bank.md).
//
// MA 0x33040 WaveBank::Open reads the 0x1c-byte header (magic 0x64310201),
// the entry table and, when the bank has one, the memory-resident data block;
// MA 0x32f50 WaveBank::BuildIndex indexes the 48-byte entries by the CRC-32 of
// their lower-cased wave path. Resident entries are played from the block,
// streamed entries (flags bit 0) straight from the file.
//
// D1Bank reads the same over a RandomAccessFile (a host file, or a file of the
// mounted game data once the vfs module provides one).

#include "audio/WaveFormat.h"
#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::audio {

inline constexpr std::uint32_t kD1BankMagic = 0x64310201;
inline constexpr std::size_t kD1BankHeaderSize = 0x20; // the loader reads the first 0x1c
inline constexpr std::size_t kD1BankEntrySize = 48;

struct D1BankHeader {
    std::uint32_t magic = 0;
    std::uint32_t residentSize = 0; // bytes of the memory-resident block (0: none)
    std::uint32_t entryCount = 0;
    std::uint32_t entryTableSize = 0;     // bytes read for the table
    std::uint32_t alignment = 0;          // sector size, 0x800
    std::uint32_t entryTableOffset = 0;   // 0x20
    std::uint32_t residentDataOffset = 0; // align(0x20 + table size, 0x800)
};

struct D1BankEntry {
    std::uint32_t nameHash = 0;       // crc32::hashStringNoCase of the wave path
    std::uint32_t offset = 0;         // streamed: absolute file offset; resident: offset in the block
    std::uint32_t flags = 0;          // bit 0: streamed from disk
    std::uint32_t runtimePointer = 0; // tool garbage on disc; WaveBank::BuildIndex rewrites it
    std::uint32_t size = 0;
    std::uint32_t loopStart = 0;
    std::uint32_t loopLength = 0;
    WaveFormat format;
    std::uint16_t extra = 0; // the word after cbSize: garbage in the retail data, never read

    bool streamed() const { return (flags & 1u) != 0; }
};

// Parses the header; fails on a short buffer or a wrong magic number.
std::optional<D1BankHeader> parseD1BankHeader(std::span<const std::byte> bytes, std::string* error = nullptr);

// Parses `count` entries from the table bytes; fails when the table is too
// short (the original iterates `count` entries whatever the table size).
std::optional<std::vector<D1BankEntry>> parseD1BankEntries(std::span<const std::byte> table,
                                                           std::uint32_t count, std::string* error = nullptr);

class D1Bank {
public:
    // Reads the header, the entry table and the resident block, and indexes
    // the entries. Fails (never aborts) on malformed banks: a wrong magic, a
    // table or resident block outside the file, or an entry whose data lies
    // outside the resident block (resident) or the file (streamed). The
    // original checks only the magic and the read sizes.
    static std::optional<D1Bank> open(std::shared_ptr<const RandomAccessFile> file,
                                      std::string* error = nullptr);

    const D1BankHeader& header() const { return m_header; }
    std::span<const D1BankEntry> entries() const { return m_entries; }

    // The entry for a name hash; when several entries share a hash the last
    // one wins, as WaveBank::BuildIndex assigns them in table order.
    const D1BankEntry* find(std::uint32_t nameHash) const;
    // The entry for a wave path such as "\Music\Wrapper.wav" (any case).
    const D1BankEntry* findPath(std::string_view wavePath) const;

    // Absolute file offset of the entry's data.
    std::uint64_t dataOffset(const D1BankEntry& entry) const;
    // A resident entry's bytes in the resident block; empty for streamed
    // entries and for an entry that does not lie inside this bank's block.
    std::span<const std::byte> residentData(const D1BankEntry& entry) const;
    // Copies up to out.size() bytes of the entry's data starting `pos` bytes
    // in, from the resident block or the file. Returns the bytes copied (0
    // for a resident entry outside this bank's block).
    std::size_t read(const D1BankEntry& entry, std::uint64_t pos, std::span<std::byte> out) const;
    // The whole data of an entry.
    std::optional<std::vector<std::byte>> readAll(const D1BankEntry& entry,
                                                  std::string* error = nullptr) const;

    // The bank file, from which streamed entries are read.
    const std::shared_ptr<const RandomAccessFile>& file() const { return m_file; }

private:
    std::shared_ptr<const RandomAccessFile> m_file;
    D1BankHeader m_header;
    std::vector<D1BankEntry> m_entries;
    std::vector<std::byte> m_resident;
    std::unordered_map<std::uint32_t, std::size_t> m_index;
};

} // namespace ma::audio
