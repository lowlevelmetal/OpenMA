#pragma once

// The sound banks (D:\Audio\*.d1Bank; docs/formats/d1bank.md, audio map 2).
// WaveBankBase is the abstract interface (vtable 0x2e9c44, 12 slots, slots
// 1-11 pure); WaveBank (vtable 0x2e9c74, 0x38 bytes, constructor 0x331d0)
// reads a bank's header and entry table, loads its memory-resident block and
// keeps the file open for the streamed entries. The format itself is read
// with the audio module's parsers (audio/D1Bank.h).

#include "audio/D1Bank.h"
#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::engine {

class SoundMgr;
class WaveBankBase;

// An entry of the bank's table (48 bytes in the file) with its run-time
// pointer: a resident entry's data in the resident block. WaveBank::BuildIndex
// rewrites the pointer for resident entries only; a streamed entry keeps the
// table's tool garbage there, which the port does not keep (no data).
struct WaveBankEntry {
    audio::D1BankEntry entry;
    std::span<const std::byte> data;
};

// ForEachEntry's callback: (bank, entry, context); false stops the walk.
using WaveBankEntryCallback = bool (*)(WaveBankBase* bank, const WaveBankEntry* entry, void* context);

class WaveBankBase {
public:
    // slot 0 MA 0x00032a20 WaveBankBase::`scalar deleting dtor' (the vtable
    // restored, MA 0x00032a10 does the same)
    virtual ~WaveBankBase() = default;
    // slot 1 (six arguments), slot 2 (three), slot 4 (one): other ways to
    // open a bank that WaveBank leaves unimplemented (they return false:
    // MA 0x00032bf0, and the shared bodies MA 0x0006bd50, 0x0021cca0).
    virtual bool openSlot1(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                           std::uint32_t) = 0;
    virtual bool openSlot2(std::uint32_t, std::uint32_t, std::uint32_t) = 0;
    // slot 3 (+0x0c): Open(path)
    virtual bool open(std::string_view path) = 0;
    virtual bool openSlot4(std::uint32_t) = 0;
    // slot 5 (+0x14)
    virtual bool close() = 0;
    // slot 6 (+0x18), slot 7 (+0x1c): the references resources hold.
    virtual void addRef() = 0;
    virtual std::uint32_t release() = 0;
    // slot 8 (+0x20)
    virtual std::uint32_t entryCount() const = 0;
    // slot 9 (+0x24): the entry with the name hash, or null.
    virtual const WaveBankEntry* findEntry(std::uint32_t nameHash) const = 0;
    // slot 10 (+0x28): the entry of a wave path (CRC-32 of it, any case).
    virtual const WaveBankEntry* findEntry(std::string_view path) const = 0;
    // slot 11 (+0x2c)
    virtual bool forEachEntry(WaveBankEntryCallback callback, void* context) = 0;

protected:
    WaveBankBase() = default;
    WaveBankBase(const WaveBankBase&) = default;
    WaveBankBase& operator=(const WaveBankBase&) = default;
};

class WaveBank final : public WaveBankBase {
public:
    // MA 0x000331d0 WaveBank::WaveBank(owner): the "SoundMgr\WaveBank" heap
    // made on first use, alignment 0x800, nothing loaded.
    explicit WaveBank(SoundMgr* owner);
    // slot 0 MA 0x00033020 (deleting), MA 0x00032ec0 WaveBank::~WaveBank:
    // as Close.
    ~WaveBank() override;

    bool openSlot1(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                   std::uint32_t) override {
        return false; // MA 0x00032bf0
    }
    bool openSlot2(std::uint32_t, std::uint32_t, std::uint32_t) override {
        return false; // MA 0x0006bd50 (shared)
    }
    // slot 3 MA 0x00033040 WaveBank::Open
    bool open(std::string_view path) override;
    bool openSlot4(std::uint32_t) override {
        return false; // MA 0x0021cca0 (shared)
    }
    // slot 5 MA 0x00032e20 WaveBank::Close: out of the manager's list, the
    // index, the resident block and the table freed. Returns false.
    bool close() override;
    // slot 6 MA 0x00032a40, slot 7 MA 0x00032a50 (not below 0; the count)
    void addRef() override { ++m_refCount; }
    std::uint32_t release() override {
        if (m_refCount != 0)
            --m_refCount;
        return m_refCount;
    }
    // slot 8 MA 0x0002fbd0 (a shared getter of +0x1c)
    std::uint32_t entryCount() const override { return static_cast<std::uint32_t>(m_entries.size()); }
    // slot 9 MA 0x00032c00
    const WaveBankEntry* findEntry(std::uint32_t nameHash) const override;
    // slot 10 MA 0x00032a60
    const WaveBankEntry* findEntry(std::string_view path) const override;
    // slot 11 MA 0x00032a90 WaveBank::ForEachEntry: false for no callback,
    // else every entry in table order until the callback says false; true.
    bool forEachEntry(WaveBankEntryCallback callback, void* context) override;

    // MA 0x00032f50 WaveBank::BuildIndex
    void buildIndex();

    SoundMgr* owner() const { return m_owner; }
    // The file kept open for the streamed entries (the original's unbuffered
    // handle).
    const std::shared_ptr<const RandomAccessFile>& file() const { return m_file; }
    std::uint32_t alignment() const { return m_alignment; }
    std::span<const std::byte> residentBlock() const { return m_resident; }
    std::uint32_t refCount() const { return m_refCount; }
    std::span<const WaveBankEntry> entries() const { return m_entries; }

private:
    // MA 0x00032ae0 WaveBank::AllocContiguous, 0x00032b70 FreeContiguous:
    // the resident block, charged to the bank heap.
    void allocContiguous(std::uint32_t size);
    void freeContiguous();
    void freeTable();

    SoundMgr* m_owner = nullptr;                         // +0x04
    std::shared_ptr<const RandomAccessFile> m_file;      // +0x08
    std::uint32_t m_alignment = 0x800;                   // +0x0c
    std::vector<std::byte> m_resident;                   // +0x10 (+0x14 its size)
    std::uint32_t m_refCount = 0;                        // +0x18
    std::vector<WaveBankEntry> m_entries;                // +0x20 (+0x1c the count)
    // +0x24, name hash -> entry (an STLport hash_map, operator[] MA 0x00032e50)
    std::unordered_map<std::uint32_t, std::size_t> m_index;
};

} // namespace ma::engine
