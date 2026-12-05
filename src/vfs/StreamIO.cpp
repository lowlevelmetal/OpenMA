#include "vfs/StreamIO.h"

#include "core/Crc32.h"
#include "core/Log.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <limits>
#include <optional>
#include <vector>

namespace ma::vfs {
namespace {

// MA 0x00025f00: a stream not opened unbuffered gets a 4 KiB buffer, or one
// holding the whole file when it is smaller than 4 KiB or kWholeFile was
// asked for; the whole-file case shows in the flags.
std::uint32_t withBufferFlags(std::uint32_t state, std::uint32_t size) {
    if (state & StreamIO::kUnbuffered)
        return state;
    const bool fourK = (size <= 0x1000 || !(state & StreamIO::kWholeFile)) && (size == 0 || size > 0xFFF);
    return fourK ? state : state | StreamIO::kWholeFile;
}

// MA 0x00025820 StreamIO::ComputeCrc: the engine CRC-32 of the whole content,
// read 4 KiB at a time; nothing when a read fails.
std::optional<std::uint32_t> contentCrc(const RandomAccessFile& file) {
    std::uint32_t crc = crc32::kSeed;
    std::vector<std::byte> buffer(0x1000);
    for (std::uint64_t at = 0; at < file.size();) {
        const auto n = static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(), file.size() - at));
        const auto chunk = std::span(buffer).first(n);
        if (!file.readExact(at, chunk))
            return std::nullopt;
        crc = crc32::update(chunk, crc);
        at += n;
    }
    return crc;
}

} // namespace

// A file opened for writing on a host drive.
struct StreamIO::HostFile {
    std::fstream stream;
};

StreamIO::StreamIO() = default;

StreamIO::~StreamIO() {
    close();
}

void StreamIO::reset() {
    m_state = kStateConstructed;
    m_size = 0;
    m_file.reset();
    m_host.reset();
}

bool StreamIO::open(FileManager* files, std::string_view path, std::uint32_t flags) {
    if (isOpen())
        return fail(kErrorAlreadyOpen);
    if (path.empty())
        return fail(kErrorBadArgument);
    m_file.reset();
    m_host.reset();
    // The flags are added to the state word, which a failed open leaves as
    // it is: only close() after a successful open clears it. A stream opened
    // again after a failure therefore carries the failed open's flags too,
    // and the state (not this call's flags) decides the package lookup, the
    // empty-file refusal and the buffer, as in the original. The kind of
    // drive open (read, write, create) follows this call's flags.
    std::uint32_t state = m_state;
    if (flags & kRead)
        state |= kRead;
    if (flags & kWrite)
        state |= kWrite | (flags & kCreateAlways);
    state |= flags & (kWholeFile | kUnbuffered | kText);
    m_state = state;
    if ((state & (kRead | kWrite)) == 0)
        return fail(kErrorBadArgument);

    // Raw paths only have their slashes fixed; others are made absolute.
    std::string name;
    if (flags & kRaw)
        name = path::fixSlashes(path);
    else
        name = files ? files->currentDirectory().makeAbsolute(path) : path::makeAbsolute(path, "\\");

    // A read of a path without a drive comes from the packages while they
    // are on, and fails when they lack it.
    const bool packages = files && files->packagesEnabled();
    if (packages && !(flags & kRaw) && !(state & kWrite) && !path::hasDrive(name)) {
        FileManager::Record* record = files->findFileByHash(crc32::hashStringNoCase(name));
        if (!record)
            return fail(kErrorOpenFailed);
        m_file = files->openRecord(*record);
        if (!m_file) // OpenMA: the record's data lies outside its package
            return fail(kErrorOpenFailed);
        m_name = std::format("{}::{}", files->packages()[record->package].name, name);
        m_size = record->size;
        m_state = withBufferFlags(state, m_size) | kStateOpen;
        m_position = 0; // OpenMA: see the end of this function
        // The first open of a member whose record has no CRC computes it.
        if (record->crc == 0 && !(flags & kNoCrc))
            record->crc = contentCrc(*m_file).value_or(0);
        return true;
    }

    if (flags & kWrite) {
        // OpenMA: written files live on host drives (the original's U:, T:
        // and Z: partitions).
        const auto host = files ? files->hostPathForWrite(name) : std::nullopt;
        if (!host)
            return fail(kErrorOpenFailed);
        std::error_code ec;
        const bool existed = std::filesystem::exists(*host, ec);
        // CREATE_ALWAYS with kCreateAlways, else OPEN_ALWAYS.
        if ((flags & kCreateAlways) || !existed) {
            std::ofstream create(*host, std::ios::binary | std::ios::trunc);
            if (!create)
                return fail(kErrorOpenFailed);
        }
        auto file = std::make_unique<HostFile>();
        file->stream.open(*host, std::ios::binary | std::ios::in | std::ios::out);
        if (!file->stream)
            return fail(kErrorOpenFailed);
        const auto size = std::filesystem::file_size(*host, ec);
        if (ec || size > std::numeric_limits<std::uint32_t>::max())
            return fail(kErrorOpenFailed);
        m_host = std::move(file);
        m_size = static_cast<std::uint32_t>(size);
        if ((state & (kRead | kWrite)) != kWrite)
            state = withBufferFlags(state, m_size);
    } else if (flags & kRead) {
        m_file = files ? files->openDriveFile(name) : nullptr;
        // OpenMA: the original's sizes are 32-bit.
        if (!m_file || m_file->size() > std::numeric_limits<std::uint32_t>::max()) {
            m_file.reset();
            return fail(kErrorOpenFailed);
        }
        m_size = static_cast<std::uint32_t>(m_file->size());
        // An empty file cannot be opened for reading only.
        if (m_size == 0 && (state & (kRead | kWrite)) == kRead) {
            m_file.reset();
            return fail(kErrorEmpty);
        }
        state = withBufferFlags(state, m_size);
    } else {
        // Neither read nor write asked, the state's bits being a failed
        // open's: the original's CreateFile gets no access and no
        // disposition, and fails.
        return fail(kErrorOpenFailed);
    }
    m_name = std::move(name);
    m_state = state | kStateOpen;
    // OpenMA: a stream starts at 0. The original's Open does not set the
    // position (only the constructor zeroes it), so a stream reopened after
    // close() would start where the previous file was left.
    m_position = 0;
    return true;
}

std::uint32_t StreamIO::read(std::span<std::byte> out) {
    if (!isOpen())
        return failCount(kErrorNotOpen);
    if (out.empty())
        return failCount(kErrorBadArgument);
    if (!(m_state & kRead))
        return failCount(kErrorNotReadable);
    if (std::uint64_t(m_position) + out.size() > m_size)
        return failCount(kErrorReadPastEnd);
    std::size_t got = 0;
    if (m_host) {
        m_host->stream.clear();
        m_host->stream.seekg(m_position);
        m_host->stream.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
        got = static_cast<std::size_t>(m_host->stream.gcount());
    } else {
        got = m_file->readAt(m_position, out);
    }
    if (got != out.size())
        log::warn("vfs: {}: read error at {}", m_name, m_position + got);
    m_position += static_cast<std::uint32_t>(got);
    return static_cast<std::uint32_t>(got);
}

std::uint32_t StreamIO::write(std::span<const std::byte> in) {
    if (!isOpen())
        return failCount(kErrorNotOpen);
    if (in.empty())
        return failCount(kErrorBadArgument);
    if (!(m_state & kWrite) || !m_host)
        return failCount(kErrorNotWritable);
    m_host->stream.clear();
    m_host->stream.seekp(m_position);
    m_host->stream.write(reinterpret_cast<const char*>(in.data()), static_cast<std::streamsize>(in.size()));
    if (!m_host->stream) {
        log::warn("vfs: {}: write error at {}", m_name, m_position);
        return 0;
    }
    m_position += static_cast<std::uint32_t>(in.size());
    m_size = std::max(m_size, m_position);
    return static_cast<std::uint32_t>(in.size());
}

bool StreamIO::seek(std::int32_t offset, Origin origin) {
    // OpenMA: the original does not check that the stream is open.
    if (!isOpen())
        return fail(kErrorNotOpen);
    std::uint32_t target = static_cast<std::uint32_t>(offset);
    bool negative = false;
    switch (origin) {
    case Origin::Current:
        target = m_position + static_cast<std::uint32_t>(offset);
        break;
    case Origin::End:
        target = m_size - static_cast<std::uint32_t>(offset);
        break;
    case Origin::Begin:
        negative = offset < 0;
        break;
    }
    if (negative)
        return fail(kErrorSeekNegative);
    // Past the end is refused for a read-only stream (any readable one when
    // unbuffered).
    const bool limited =
        (m_state & kUnbuffered) ? (m_state & kRead) != 0 : (m_state & (kRead | kWrite)) == kRead;
    if (limited && target > m_size)
        return fail(kErrorSeekPastEnd);
    // OpenMA: the unbuffered original hands the absolute target to
    // SetFilePointer with the caller's origin, so a Current or End seek puts
    // the OS file pointer elsewhere than the position it records (the
    // following reads come from there). OpenMA reads from the recorded
    // position for every origin (docs/parity/files.md).
    m_position = target;
    return true;
}

std::uint32_t StreamIO::size() {
    if (!isOpen())
        return failCount(kErrorNotOpen);
    return m_size;
}

bool StreamIO::isEof() const {
    return isOpen() && m_position >= m_size;
}

bool StreamIO::close() {
    if (!isOpen())
        return false;
    if (m_host)
        m_host->stream.flush();
    // The original keeps the position (Tell still answers it) and the name.
    reset();
    return true;
}

} // namespace ma::vfs
