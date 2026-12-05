#include "engine/sound/SoundResource.h"

#include "core/Crc32.h"
#include "engine/core/Memory.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/WaveBank.h"
#include "engine/sound/WaveFile.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <string>

namespace ma::engine {

namespace {

// The "SoundMgr\Resource" heap (MA 0x00367540), which the original charges a
// loose file's format and data to.
mem::Heap* g_resourceHeap = nullptr;

} // namespace

// MA 0x0002fcd0 SoundResource::SoundResource
SoundResource::SoundResource(SoundMgr* owner) : m_owner(owner) {
    mem::createHeapOnce(g_resourceHeap, 0x7fffffff, "SoundMgr\\Resource");
}

// MA 0x0002fb80 SoundResource::DecRef
bool SoundResource::decRef() {
    const std::int32_t count = m_refCount;
    if (count > 0)
        m_refCount = count - 1;
    return count > 0;
}

// MA 0x0002fd30 SoundResource::InitFromBankEntry
bool SoundResource::initFromBankEntry(WaveBankBase* bank, const WaveBankEntry* entry) {
    if (!bank || !entry || m_data.data() != nullptr)
        return false;
    m_bank = bank;
    bank->addRef();
    m_data = entry->data;
    m_offset = entry->entry.offset;
    m_nameHash = entry->entry.nameHash;
    m_format = entry->entry.format;
    m_hasFormat = true;
    m_size = entry->entry.size;
    m_loopStart = entry->entry.loopStart;
    m_loopEnd = entry->entry.loopLength + entry->entry.loopStart;
    return true;
}

// MA 0x0002fd90 SoundResource::Unload (0x0002fec0 jumps here)
bool SoundResource::unload() {
    m_owner->removeResource(this);
    if (!m_bank) {
        // A loose file's data and format (mgFree).
        std::vector<std::byte>().swap(m_ownData);
    } else {
        m_bank->release();
    }
    m_bank = nullptr;
    m_nameHash = 0;
    m_refCount = 0;
    m_data = {};
    m_offset = 0;
    m_size = 0;
    m_loopStart = 0;
    m_loopEnd = 0;
    m_loopCount = 0;
    m_format = {};
    m_hasFormat = false;
    m_decoded.reset();
    return true;
}

// MA 0x0002fbe0 SoundResource::LoadPCM: the format, the data, the loop.
bool SoundResource::loadPcm(WaveFile& file) {
    if (!file.getDataSize(&m_size))
        return false;
    m_hasFormat = true;
    file.getFormat(&m_format);
    // mgAlloc gives a block for 0 bytes too.
    m_ownData.assign(std::max<std::size_t>(m_size, 1), std::byte{0});
    m_data = std::span<const std::byte>(m_ownData.data(), m_size);
    if (file.readData(std::span<std::byte>(m_ownData.data(), m_size))) {
        file.readLoop(&m_loopStart, &m_loopEnd, &m_loopCount);
        return true;
    }
    return false;
}

// MA 0x0002fc60 SoundResource::LoadADPCM: the same without the loop.
bool SoundResource::loadAdpcm(WaveFile& file) {
    if (!file.getDataSize(&m_size))
        return false;
    m_hasFormat = true;
    file.getFormat(&m_format);
    m_ownData.assign(std::max<std::size_t>(m_size, 1), std::byte{0});
    m_data = std::span<const std::byte>(m_ownData.data(), m_size);
    return file.readData(std::span<std::byte>(m_ownData.data(), m_size));
}

// MA 0x0002fdf0 SoundResource::LoadFromWaveFile: PCM (1) and Xbox ADPCM
// (0x69) only.
bool SoundResource::loadFromWaveFile(vfs::StreamIO& stream) {
    WaveFile file;
    if (!file.open(&stream)) {
        file.close();
        return false;
    }
    bool ok = false;
    if (file.formatTag() == audio::kFormatPcm)
        ok = loadPcm(file);
    else if (file.formatTag() == audio::kFormatXboxAdpcm)
        ok = loadAdpcm(file);
    file.close();
    return ok;
}

// MA 0x0002fed0 SoundResource::LoadFile
bool SoundResource::loadFile(const char* name) {
    if (!name || *name == '\0')
        return false;
    vfs::StreamIO stream;
    bool ok = false;
    if (stream.open(m_owner->fileManager(), name, vfs::StreamIO::kRead)) {
        if (loadFromWaveFile(stream)) {
            m_nameHash = crc32::hashStringNoCase(name);
            ok = true;
        }
    }
    return ok;
}

std::shared_ptr<const audio::PcmBuffer> SoundResource::decoded(const audio::WaveFormat& format) {
    if (!m_decoded || !(format == m_decodedFormat)) {
        auto pcm = audio::PcmBuffer::decode(format, m_data);
        m_decoded = pcm ? std::make_shared<const audio::PcmBuffer>(std::move(*pcm)) : nullptr;
        m_decodedFormat = format;
    }
    return m_decoded;
}

} // namespace ma::engine
