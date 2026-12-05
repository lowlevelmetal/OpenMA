#pragma once

// The engine's file stream (mgCore\StreamIO.cpp, MA 0x00024240-0x00026a10):
// how the game opens, reads, seeks and writes every file. The open flags,
// the order in which a path is looked up and the failure codes are the
// original's (docs/parity/files.md); its read buffer, lock and timers are
// not reproduced (they change no result), nor its memory cache of identical
// contents (MA 0x00025b10, an optimisation).

#include "core/File.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace ma::vfs {

class FileManager;

class StreamIO {
public:
    // Open flags (MA 0x00025f00 StreamIO::Open).
    enum Flag : std::uint32_t {
        kRead = 0x01,
        kWrite = 0x02,
        kCreateAlways = 0x04, // with kWrite: truncate or create (else open or create)
        kWholeFile = 0x08,    // buffer the whole file (no effect in OpenMA)
        kRaw = 0x10,          // only fix the slashes: no MakeAbsolute, no package lookup
        kText = 0x20,         // kept in the flags; no retail use known
        kUnbuffered = 0x40,
        kContentCache = 0x80, // may be served by the content cache (OpenMA has none)
        kNoCrc = 0x100,       // do not compute a missing content CRC on first open
    };
    enum class Origin : std::uint32_t { Begin = 0, Current = 1, End = 2 };

    // The codes the original stores at +0x114 (HRESULT_FROM_WIN32 values).
    static constexpr std::uint32_t kErrorBadArgument = 0x80070002;
    static constexpr std::uint32_t kErrorNotOpen = 0x80070003;
    static constexpr std::uint32_t kErrorOpenFailed = 0x80070004;
    static constexpr std::uint32_t kErrorAlreadyOpen = 0x80070005;
    static constexpr std::uint32_t kErrorSeekPastEnd = 0x80070006;
    static constexpr std::uint32_t kErrorSeekNegative = 0x80070007;
    static constexpr std::uint32_t kErrorReadPastEnd = 0x80070008;
    static constexpr std::uint32_t kErrorNotReadable = 0x8007000B;
    static constexpr std::uint32_t kErrorNotWritable = 0x8007000C;
    static constexpr std::uint32_t kErrorEmpty = 0x8007000D;

    StreamIO();
    ~StreamIO();
    StreamIO(const StreamIO&) = delete;
    StreamIO& operator=(const StreamIO&) = delete;

    // MA 0x00025f00 StreamIO::Open. `files` is the file manager (the
    // original's singleton); without one, every path goes to the drives,
    // which then do not exist, so only a stream with a manager opens. The
    // path is made absolute against the manager's current directory unless
    // kRaw is given; with the packages on, a read of a path without a drive
    // is served from them and fails when they lack it. As in the original, a
    // failed open's flags stay in the state and count for the next open.
    bool open(FileManager* files, std::string_view path, std::uint32_t flags);

    // MA 0x00024d90 StreamIO::Read: all of `out` or nothing (a read past the
    // end fails with kErrorReadPastEnd and reads no byte).
    std::uint32_t read(std::span<std::byte> out);
    // MA 0x00025100 StreamIO::Write
    std::uint32_t write(std::span<const std::byte> in);
    // MA 0x000254a0 StreamIO::Seek. Note the original's End origin: the
    // position becomes size - offset. Current and End wrap around in 32 bits
    // and are never refused as negative; Begin refuses a negative offset.
    bool seek(std::int32_t offset, Origin origin = Origin::Begin);
    // MA 0x000244c0 StreamIO::Tell
    std::uint32_t tell() const { return m_position; }
    // MA 0x00024a20 StreamIO::GetSize (0 and kErrorNotOpen when closed)
    std::uint32_t size();
    // MA 0x00024470 StreamIO::IsEOF
    bool isEof() const;
    // MA 0x000253b0 StreamIO::Close
    bool close();

    bool isOpen() const { return (m_state & kStateOpen) != 0; }
    // MA 0x000245b0 StreamIO::GetFlags: the state word, the open flags as kept
    // (kRead, kWrite, kCreateAlways, kWholeFile, kText, kUnbuffered; kWholeFile
    // is added for files under 4 KiB, as the original buffers them whole) with
    // kStateConstructed and, while open, kStateOpen. A failed open leaves the
    // flags it was given; close() of an open stream clears them.
    std::uint32_t flags() const { return m_state; }
    // The stream's name: the absolute path, or "<package>::<path>" for a
    // package member.
    const std::string& name() const { return m_name; }
    std::uint32_t lastError() const { return m_lastError; }

    // OpenMA: the content being read (nullptr for a closed or write stream).
    const std::shared_ptr<RandomAccessFile>& file() const { return m_file; }

    // The state word's own bits (StreamIO+0x118).
    static constexpr std::uint32_t kStateConstructed = 0x80000000;
    static constexpr std::uint32_t kStateOpen = 0x40000000;

private:
    struct HostFile;

    bool fail(std::uint32_t error) {
        m_lastError = error;
        return false;
    }
    std::uint32_t failCount(std::uint32_t error) {
        m_lastError = error;
        return 0;
    }
    void reset();

    std::uint32_t m_state = kStateConstructed;
    std::uint32_t m_lastError = 0;
    std::uint32_t m_position = 0;
    std::uint32_t m_size = 0;
    std::string m_name;
    std::shared_ptr<RandomAccessFile> m_file;
    std::unique_ptr<HostFile> m_host;
};

} // namespace ma::vfs
