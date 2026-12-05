#include "engine/sound/FileMediaObject.h"

namespace ma::engine {

// DSOUND 0x00293328 XFileCreateMediaObjectAsync
std::unique_ptr<FileMediaObject> FileMediaObject::create(std::shared_ptr<const RandomAccessFile> file,
                                                         std::uint32_t maxPending) {
    if (!file || maxPending == 0)
        return nullptr;
    return std::unique_ptr<FileMediaObject>(new FileMediaObject(std::move(file), maxPending));
}

// DSOUND 0x0029a178 (slot 4, Process)
std::int32_t FileMediaObject::process(std::span<std::byte> buffer, std::shared_ptr<audio::PacketStatus> status) {
    if (m_pending.size() >= m_maxPending)
        return kFail;
    if (status)
        status->store(audio::kPacketPending);
    m_pending.push_back(Read{buffer, m_position, std::move(status)});
    m_position += buffer.size();
    return kPending;
}

// DSOUND 0x00299f74 (slot 6, Flush)
void FileMediaObject::flush() {
    for (Read& read : m_pending)
        if (read.status)
            read.status->store(audio::kPacketFlushed);
    m_pending.clear();
}

// DSOUND 0x00299f2e (slot 7, Seek)
bool FileMediaObject::seek(std::uint32_t offset) {
    m_position = offset;
    return true;
}

// DSOUND 0x0029a02d (slot 9, DoWork)
void FileMediaObject::doWork() {
    while (!m_pending.empty()) {
        Read read = std::move(m_pending.front());
        m_pending.pop_front();
        // A short read (the end of the file) leaves the rest of the packet as
        // it was, as ReadFile does.
        m_file->readAt(read.offset, read.buffer);
        if (read.status)
            read.status->store(audio::kPacketSuccess);
    }
}

} // namespace ma::engine
