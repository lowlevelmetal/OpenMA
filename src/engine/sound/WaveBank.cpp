#include "engine/sound/WaveBank.h"

#include "core/Crc32.h"
#include "engine/core/Memory.h"
#include "engine/sound/SoundMemory.h"
#include "engine/sound/SoundMgr.h"
#include "vfs/FileManager.h"

#include <algorithm>
#include <array>

namespace ma::engine {

namespace {

// The "SoundMgr\WaveBank" heap (MA 0x0036760c).
mem::Heap* g_bankHeap = nullptr;

} // namespace

// MA 0x000331d0 WaveBank::WaveBank (the base's constructor, MA 0x00032a10,
// only sets its vtable)
WaveBank::WaveBank(SoundMgr* owner) : m_owner(owner) {
    mem::createHeapOnce(g_bankHeap, 0x7fffffff, "SoundMgr\\WaveBank");
}

// MA 0x00032ec0 WaveBank::~WaveBank
WaveBank::~WaveBank() {
    m_owner->unregisterWaveBank(this);
    m_index.clear();
    freeContiguous();
    freeTable();
}

// MA 0x00032ae0 WaveBank::AllocContiguous: contiguous physical memory
// (MA 0x002631e0, aligned to 4), the system's bytes charged to the bank heap.
void WaveBank::allocContiguous(std::uint32_t size) {
    const sound::OsUsageMark before = sound::osUsageMark();
    m_resident.assign(size, std::byte{0});
    sound::chargeOsGrowth(before, g_bankHeap);
}

// MA 0x00032b70 WaveBank::FreeContiguous (MmFreeContiguousMemory)
void WaveBank::freeContiguous() {
    if (m_resident.empty())
        return;
    const sound::OsUsageMark before = sound::osUsageMark();
    std::vector<std::byte>().swap(m_resident);
    sound::returnOsShrink(before, g_bankHeap);
}

void WaveBank::freeTable() {
    std::vector<WaveBankEntry>().swap(m_entries); // mgFree of the table
}

// MA 0x00032e20 WaveBank::Close
bool WaveBank::close() {
    m_owner->unregisterWaveBank(this);
    m_index.clear();
    freeContiguous();
    freeTable();
    return false;
}

// MA 0x00032c00 (slot 9)
const WaveBankEntry* WaveBank::findEntry(std::uint32_t nameHash) const {
    const auto it = m_index.find(nameHash);
    return it == m_index.end() ? nullptr : &m_entries[it->second];
}

// MA 0x00032a60 (slot 10)
const WaveBankEntry* WaveBank::findEntry(std::string_view path) const {
    return findEntry(crc32::hashStringNoCase(path));
}

// MA 0x00032a90 WaveBank::ForEachEntry
bool WaveBank::forEachEntry(WaveBankEntryCallback callback, void* context) {
    if (!callback)
        return false;
    for (std::size_t i = 0; i < m_entries.size(); ++i)
        if (!callback(this, &m_entries[i], context))
            break;
    return true;
}

// MA 0x00032f50 WaveBank::BuildIndex: the index rebuilt in table order (a
// later entry with the same hash replaces an earlier one), and each resident
// entry's run-time pointer set to its data in the resident block.
void WaveBank::buildIndex() {
    m_index.clear();
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        WaveBankEntry& e = m_entries[i];
        if (!e.entry.streamed()) {
            // OpenMA: data outside the block is none (the original's pointer
            // would run past it).
            const std::uint32_t offset = e.entry.offset;
            if (offset <= m_resident.size()) {
                const std::size_t length = std::min<std::size_t>(e.entry.size, m_resident.size() - offset);
                e.data = std::span<const std::byte>(m_resident).subspan(offset, length);
            } else {
                e.data = {};
            }
        }
        m_index[e.entry.nameHash] = i;
    }
}

// MA 0x00033040 WaveBank::Open: the 0x1c-byte header (magic 0x64310201), the
// entry table, the resident block when there is one; then the file opened
// again for streaming (the original without buffering), which a failure to
// do closes the bank again.
bool WaveBank::open(std::string_view path) {
    vfs::FileManager* files = m_owner->fileManager();
    // CreateFileA on the path: a drive path ("D:\Audio\SFX.d1Bank").
    std::shared_ptr<const RandomAccessFile> file = files ? files->openDriveFile(path) : nullptr;
    if (!file)
        return false;
    bool ok = false;
    std::array<std::byte, 0x1c> headerBytes{};
    const auto header = file->readExact(0, headerBytes) ? audio::parseD1BankHeader(headerBytes) : std::nullopt;
    if (header) {
        std::vector<std::byte> table(header->entryTableSize); // mgAlloc on the bank heap
        if (file->readExact(header->entryTableOffset, table)) {
            bool residentOk = true;
            if (header->residentSize != 0) {
                allocContiguous(header->residentSize);
                residentOk = file->readExact(header->residentDataOffset, m_resident);
            }
            // The original walks the count's entries whatever the table's
            // size; the port takes only a table that holds them.
            auto entries =
                residentOk ? audio::parseD1BankEntries(table, header->entryCount) : std::nullopt;
            if (entries) {
                m_entries.clear();
                m_entries.reserve(entries->size());
                for (const audio::D1BankEntry& e : *entries)
                    m_entries.push_back({e, {}});
                m_alignment = header->alignment;
                ok = true;
                buildIndex();
            } else {
                freeContiguous();
            }
        }
    }
    file.reset(); // CloseHandle
    if (ok) {
        m_file = files->openDriveFile(path);
        if (!m_file) {
            close();
            return false;
        }
    }
    return ok;
}

} // namespace ma::engine
