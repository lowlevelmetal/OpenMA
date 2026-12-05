#pragma once

// One sound the manager can play (0x2c bytes, constructor 0x2fcd0;
// local/re/maps/audio.md 2.4 and 3.6): an entry of a loaded .d1Bank (its data
// in the bank's memory-resident block, its format in the bank's table) or a
// loose WAV file loaded on demand (data and format of its own, from the
// "SoundMgr\Resource" heap). SoundMgr keeps them by the CRC-32 of their
// lower-cased path; voices count their references.

#include "audio/PcmBuffer.h"
#include "audio/WaveFormat.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace ma::vfs {
class StreamIO;
}

namespace ma::engine {

class SoundMgr;
class WaveBankBase;
class WaveFile;
struct WaveBankEntry;

class SoundResource {
public:
    // MA 0x0002fcd0 SoundResource::SoundResource(owner): the "SoundMgr\Resource"
    // heap made on first use, every field 0.
    explicit SoundResource(SoundMgr* owner);
    SoundResource(const SoundResource&) = delete;
    SoundResource& operator=(const SoundResource&) = delete;

    // MA 0x0002fb80 SoundResource::DecRef (not below 0; true when it was
    // above), 0x0002fb90 AddRef
    bool decRef();
    bool addRef() {
        ++m_refCount;
        return true;
    }
    // The shared getters MA 0x0002fba0 (+0x14), 0x0002fbb0 (+0x20),
    // 0x0002fbc0 (+0x24), 0x0002fbd0 (+0x1c), 0x00071640 (+0x08), 0x00071680
    // (+0x10) and 0x00070b30 (+0x18): /OPT:ICF bodies the original calls on
    // resources too.
    std::uint32_t size() const { return m_size; }
    std::uint32_t loopStart() const { return m_loopStart; }
    std::uint32_t loopEnd() const { return m_loopEnd; }
    const audio::WaveFormat* format() const { return m_hasFormat ? &m_format : nullptr; }
    WaveBankBase* bank() const { return m_bank; }
    std::span<const std::byte> data() const { return m_data; }
    std::uint32_t offset() const { return m_offset; }

    std::uint32_t nameHash() const { return m_nameHash; }
    std::int32_t refCount() const { return m_refCount; }
    std::uint32_t loopCount() const { return m_loopCount; }
    SoundMgr* owner() const { return m_owner; }

    // MA 0x0002fd30 SoundResource::InitFromBankEntry: the entry's hash,
    // offset, size, loop and format, its data in the bank (resident entries;
    // a streamed entry has none), one reference on the bank. Fails for a
    // null bank or entry and when data is already set.
    bool initFromBankEntry(WaveBankBase* bank, const WaveBankEntry* entry);
    // MA 0x0002fd90 SoundResource::Unload (and its jump 0x0002fec0): out of
    // the manager's map, the data freed (a loose file's) or the bank's
    // reference dropped, every field 0.
    bool unload();
    // MA 0x0002fed0 SoundResource::LoadFile: a loose RIFF/WAVE file through
    // the game's file system (PCM or Xbox ADPCM); the hash of its name.
    bool loadFile(const char* name);
    // MA 0x0002fdf0 SoundResource::LoadFromWaveFile
    bool loadFromWaveFile(vfs::StreamIO& stream);

    // OpenMA: the data decoded for the mixer (DirectSound played the game's
    // memory; the Mixer takes 16-bit frames), made on first use and shared by
    // every voice playing the resource. Null for data OpenMA cannot decode.
    std::shared_ptr<const audio::PcmBuffer> decoded(const audio::WaveFormat& format);

private:
    // MA 0x0002fbe0 SoundResource::LoadPCM, 0x0002fc60 LoadADPCM
    bool loadPcm(WaveFile& file);
    bool loadAdpcm(WaveFile& file);

    SoundMgr* m_owner = nullptr;          // +0x00
    std::uint32_t m_nameHash = 0;         // +0x04
    WaveBankBase* m_bank = nullptr;       // +0x08
    std::int32_t m_refCount = 0;          // +0x0c
    std::span<const std::byte> m_data;    // +0x10 (in the bank, or m_ownData)
    std::uint32_t m_size = 0;             // +0x14
    std::uint32_t m_offset = 0;           // +0x18, the bank entry's offset
    audio::WaveFormat m_format;           // +0x1c (a pointer in the original)
    bool m_hasFormat = false;
    std::uint32_t m_loopStart = 0;        // +0x20
    std::uint32_t m_loopEnd = 0;          // +0x24
    std::uint32_t m_loopCount = 0;        // +0x28

    // OpenMA: a loose file's data (the original's mgAlloc blocks).
    std::vector<std::byte> m_ownData;
    std::shared_ptr<const audio::PcmBuffer> m_decoded;
    audio::WaveFormat m_decodedFormat;
};

} // namespace ma::engine
