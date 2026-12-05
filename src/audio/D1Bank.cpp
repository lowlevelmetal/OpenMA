#include "audio/D1Bank.h"

#include "core/Crc32.h"

#include <algorithm>
#include <format>

namespace ma::audio {
namespace {

template <class T>
std::optional<T> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

} // namespace

std::optional<D1BankHeader> parseD1BankHeader(std::span<const std::byte> bytes, std::string* error) {
    // MA 0x33040 WaveBank::Open reads 0x1c bytes and checks only the magic.
    if (bytes.size() < 0x1c)
        return fail<D1BankHeader>(error, std::format("d1Bank header is {} bytes, needs 28", bytes.size()));
    D1BankHeader h;
    const std::byte* p = bytes.data();
    h.magic = loadLE<std::uint32_t>(p + 0x00);
    h.residentSize = loadLE<std::uint32_t>(p + 0x04);
    h.entryCount = loadLE<std::uint32_t>(p + 0x08);
    h.entryTableSize = loadLE<std::uint32_t>(p + 0x0c);
    h.alignment = loadLE<std::uint32_t>(p + 0x10);
    h.entryTableOffset = loadLE<std::uint32_t>(p + 0x14);
    h.residentDataOffset = loadLE<std::uint32_t>(p + 0x18);
    if (h.magic != kD1BankMagic)
        return fail<D1BankHeader>(error, std::format("not a d1Bank (magic {:#010x})", h.magic));
    return h;
}

std::optional<std::vector<D1BankEntry>> parseD1BankEntries(std::span<const std::byte> table,
                                                           std::uint32_t count, std::string* error) {
    if (static_cast<std::uint64_t>(count) * kD1BankEntrySize > table.size())
        return fail<std::vector<D1BankEntry>>(
            error, std::format("d1Bank table of {} bytes cannot hold {} entries", table.size(), count));
    std::vector<D1BankEntry> entries(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::byte* p = table.data() + static_cast<std::size_t>(i) * kD1BankEntrySize;
        D1BankEntry& e = entries[i];
        e.nameHash = loadLE<std::uint32_t>(p + 0x00);
        e.offset = loadLE<std::uint32_t>(p + 0x04);
        e.flags = loadLE<std::uint32_t>(p + 0x08);
        e.runtimePointer = loadLE<std::uint32_t>(p + 0x0c);
        e.size = loadLE<std::uint32_t>(p + 0x10);
        e.loopStart = loadLE<std::uint32_t>(p + 0x14);
        e.loopLength = loadLE<std::uint32_t>(p + 0x18);
        e.format = WaveFormat::read(p + 0x1c);
        e.extra = loadLE<std::uint16_t>(p + 0x2e);
    }
    return entries;
}

std::optional<D1Bank> D1Bank::open(std::shared_ptr<const RandomAccessFile> file, std::string* error) {
    if (!file)
        return fail<D1Bank>(error, "no file");
    std::byte headerBytes[kD1BankHeaderSize] = {};
    if (!file->readExact(0, std::span<std::byte>(headerBytes, 0x1c)))
        return fail<D1Bank>(error, "d1Bank shorter than its header");
    auto header = parseD1BankHeader(headerBytes, error);
    if (!header)
        return std::nullopt;

    const std::uint64_t fileSize = file->size();
    if (static_cast<std::uint64_t>(header->entryTableOffset) + header->entryTableSize > fileSize)
        return fail<D1Bank>(error, "d1Bank entry table runs past the end of the file");
    std::vector<std::byte> table(header->entryTableSize);
    if (!table.empty() && !file->readExact(header->entryTableOffset, table))
        return fail<D1Bank>(error, "cannot read the d1Bank entry table");
    auto entries = parseD1BankEntries(table, header->entryCount, error);
    if (!entries)
        return std::nullopt;

    D1Bank bank;
    if (header->residentSize != 0) {
        if (static_cast<std::uint64_t>(header->residentDataOffset) + header->residentSize > fileSize)
            return fail<D1Bank>(error, "d1Bank resident block runs past the end of the file");
        bank.m_resident.resize(header->residentSize);
        if (!file->readExact(header->residentDataOffset, bank.m_resident))
            return fail<D1Bank>(error, "cannot read the d1Bank resident block");
    }
    for (std::size_t i = 0; i < entries->size(); ++i) {
        const D1BankEntry& e = (*entries)[i];
        const std::uint64_t end = static_cast<std::uint64_t>(e.offset) + e.size;
        if (e.streamed() ? end > fileSize : end > header->residentSize)
            return fail<D1Bank>(error, std::format("d1Bank entry {} ({:#010x}) lies outside the {}", i,
                                                   e.nameHash, e.streamed() ? "file" : "resident block"));
    }

    bank.m_file = std::move(file);
    bank.m_header = *header;
    bank.m_entries = std::move(*entries);
    // MA 0x32f50 WaveBank::BuildIndex: hash map assignment in table order.
    for (std::size_t i = 0; i < bank.m_entries.size(); ++i)
        bank.m_index[bank.m_entries[i].nameHash] = i;
    return bank;
}

const D1BankEntry* D1Bank::find(std::uint32_t nameHash) const {
    const auto it = m_index.find(nameHash);
    return it == m_index.end() ? nullptr : &m_entries[it->second];
}

const D1BankEntry* D1Bank::findPath(std::string_view wavePath) const {
    return find(crc32::hashStringNoCase(wavePath));
}

std::uint64_t D1Bank::dataOffset(const D1BankEntry& entry) const {
    return entry.streamed() ? entry.offset
                            : static_cast<std::uint64_t>(m_header.residentDataOffset) + entry.offset;
}

std::span<const std::byte> D1Bank::residentData(const D1BankEntry& entry) const {
    // open() checked this bank's entries; the check here keeps an entry from
    // elsewhere (or a modified copy) inside the block.
    if (entry.streamed() || static_cast<std::uint64_t>(entry.offset) + entry.size > m_resident.size())
        return {};
    return std::span<const std::byte>(m_resident).subspan(entry.offset, entry.size);
}

std::size_t D1Bank::read(const D1BankEntry& entry, std::uint64_t pos, std::span<std::byte> out) const {
    if (pos >= entry.size)
        return 0;
    const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(out.size(), entry.size - pos));
    if (!entry.streamed()) {
        const auto resident = residentData(entry);
        if (resident.size() != entry.size)
            return 0;
        const auto src = resident.subspan(static_cast<std::size_t>(pos), n);
        std::copy(src.begin(), src.end(), out.begin());
        return n;
    }
    return m_file->readAt(entry.offset + pos, out.first(n));
}

std::optional<std::vector<std::byte>> D1Bank::readAll(const D1BankEntry& entry, std::string* error) const {
    std::vector<std::byte> data(entry.size);
    if (read(entry, 0, data) != data.size())
        return fail<std::vector<std::byte>>(error,
                                            std::format("short read of entry {:#010x}", entry.nameHash));
    return data;
}

} // namespace ma::audio
