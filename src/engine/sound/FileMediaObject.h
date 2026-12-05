#pragma once

// OpenMA's stand-in for the XDK's asynchronous file media object
// (XFileCreateMediaObjectAsync, DSOUND 0x00293328; the object's vtable is
// 0x31a380), which the WAVEBank stream reads its packets through. Class O: it
// replaces a library, keeping the semantics the stream depends on:
//
//   * Process queues a read of the packet's size at the object's file
//     position and moves the position on; the packet's status word reads
//     E_PENDING until the read completes. Reads past the end of the file
//     complete short.
//   * Reads complete in DoWork (slot 9, DSOUND 0x0029a02d), which the stream
//     calls at the start of each update: on the Xbox it collects the
//     overlapped reads that have finished, which, the DVD drive being far
//     quicker than the 33 ms between updates, is every read issued in the
//     update before (inferred). The status then reads S_OK.
//   * Flush cancels the reads still queued (their status reads E_ABORT),
//     Seek moves the position (FILE_BEGIN), Discontinuity does nothing a
//     reader needs.
//
// Not thread-safe: the stream that owns it calls it under the sound lock.

#include "audio/Mixer.h"
#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <utility>

namespace ma::engine {

class FileMediaObject {
public:
    // HRESULTs the stream tests.
    static constexpr std::int32_t kOk = 0;
    static constexpr std::int32_t kPending = static_cast<std::int32_t>(0x8000000Au); // E_PENDING
    static constexpr std::int32_t kFail = static_cast<std::int32_t>(0x80004005u);   // E_FAIL

    // XFileCreateMediaObjectAsync(file, maxPending): fails (nullptr) without a
    // file or with no packet allowed.
    static std::unique_ptr<FileMediaObject> create(std::shared_ptr<const RandomAccessFile> file,
                                                   std::uint32_t maxPending);

    // slot 4: Process(NULL, output packet).
    std::int32_t process(std::span<std::byte> buffer, std::shared_ptr<audio::PacketStatus> status);
    // slot 5
    void discontinuity() {}
    // slot 6
    void flush();
    // slot 7: Seek(offset, FILE_BEGIN).
    bool seek(std::uint32_t offset);
    // slot 9: completes the queued reads, in the order they were queued.
    void doWork();

    std::uint64_t position() const { return m_position; }
    std::size_t pendingReads() const { return m_pending.size(); }

private:
    struct Read {
        std::span<std::byte> buffer;
        std::uint64_t offset = 0;
        std::shared_ptr<audio::PacketStatus> status;
    };

    FileMediaObject(std::shared_ptr<const RandomAccessFile> file, std::uint32_t maxPending)
        : m_file(std::move(file)), m_maxPending(maxPending) {}

    std::shared_ptr<const RandomAccessFile> m_file;
    std::uint32_t m_maxPending = 0;
    std::uint64_t m_position = 0;
    std::deque<Read> m_pending;
};

} // namespace ma::engine
