#include "input/Recorder.h"

#include "core/File.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "input/Channels.h"
#include "input/MouseAim.h"

#include <bit>
#include <cmath>
#include <system_error>

namespace ma::input {
namespace {

// A dword below this starts a channel record, anything else a clock.
constexpr std::uint32_t kRecordLimit = 20;
// The in-memory buffer of a file recording is written out past this size.
constexpr std::size_t kFlushBytes = 64 * 1024;
// OpenMA reads a playback file whole (the original streams it with fread),
// so a larger file is refused rather than allocated: 1 GiB is days of
// recording at the at most 168 bytes a frame takes.
constexpr std::uintmax_t kMaxPlaybackBytes = std::uintmax_t{1} << 30;

std::uint32_t low32(std::uint64_t v) {
    return static_cast<std::uint32_t>(v);
}
std::uint32_t high32(std::uint64_t v) {
    return static_cast<std::uint32_t>(v >> 32);
}

void appendLE32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xffu));
}

} // namespace

InputRecorder::~InputRecorder() {
    flush();
}

void InputRecorder::setFiles(std::filesystem::path playback, std::filesystem::path record) {
    if (m_mode != RecordMode::Undecided)
        return;
    m_playbackPath = std::move(playback);
    m_recordPath = std::move(record);
    m_pendingPlayback.reset();
    if (m_playbackPath.empty())
        return;
    // OpenMA: the playback file is read now, so that the live devices are
    // kept out from the run's first Input::Update (playbackActive), which
    // comes before the first FrameClock::Now. The mode is still decided
    // there (decide), and a file that cannot be read leaves recording or
    // live input to it, as the original's failed "rb" open does.
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(m_playbackPath, ec);
    if (!ec && size > kMaxPlaybackBytes) {
        log::warn("input: the input recording {} is too large ({} bytes); not playing it back",
                  str::fromPath(m_playbackPath), size);
    } else if (auto bytes = file::readBinary(m_playbackPath)) {
        m_pendingPlayback = std::move(*bytes);
    } else {
        log::warn("input: cannot read the input recording {}", str::fromPath(m_playbackPath));
    }
}

void InputRecorder::startPlayback(std::vector<std::byte> stream) {
    flush();
    m_file.close();
    m_pendingPlayback.reset();
    m_in = std::move(stream);
    m_inPos = 0;
    m_eof = false;
    m_extended = false;
    m_frameTime = 0.0;
    m_mode = RecordMode::Playing;
}

void InputRecorder::startRecording() {
    flush();
    m_file.close();
    m_pendingPlayback.reset();
    m_out.clear();
    m_extended = false;
    m_mode = RecordMode::Recording;
}

void InputRecorder::stop() {
    flush();
    m_file.close();
    m_pendingPlayback.reset();
    m_mode = RecordMode::Off;
}

void InputRecorder::decide() {
    // MA 0x0001c5f0 FrameClock::Now's first call, through
    // FrameClock::OpenRecordFile 0x0001c560: "/Si<file>" opened "rb" plays
    // back (mode 3), else "/So<file>" opened "wb" records (mode 2), else
    // live (mode 1). The original reads the switches from the command line
    // and puts the file on D:\; OpenMA's playback file was read by setFiles.
    if (m_pendingPlayback) {
        std::vector<std::byte> bytes = std::move(*m_pendingPlayback);
        log::info("input: playing back {} ({} bytes)", str::fromPath(m_playbackPath), bytes.size());
        startPlayback(std::move(bytes));
        return;
    }
    if (!m_recordPath.empty()) {
        m_file.open(m_recordPath, std::ios::binary | std::ios::trunc);
        if (m_file) {
            log::info("input: recording to {}", str::fromPath(m_recordPath));
            m_out.clear();
            m_extended = false;
            m_mode = RecordMode::Recording;
            return;
        }
        log::warn("input: cannot write the input recording {}", str::fromPath(m_recordPath));
    }
    m_mode = RecordMode::Off;
}

bool InputRecorder::read8(std::uint64_t& out) {
    // fread(buffer, 8, 1, file): a short read sets the end-of-file flag
    // and reports failure.
    if (m_in.size() - m_inPos < 8) {
        m_inPos = m_in.size();
        m_eof = true;
        return false;
    }
    out = loadLE<std::uint64_t>(m_in.data() + m_inPos);
    m_inPos += 8;
    return true;
}

bool InputRecorder::readEntry(std::uint64_t& out) {
    // OpenMA: the extension's tag is no entry of its own; it switches the
    // record limit for the rest of the stream.
    for (;;) {
        if (!read8(out))
            return false;
        if (out != kExtensionTag)
            return true;
        m_extended = true;
    }
}

std::uint32_t InputRecorder::recordLimit() const {
    return m_extended ? kExtendedRecordLimit : kRecordLimit;
}

double InputRecorder::now(double realSeconds) {
    // MA 0x0001c5f0 FrameClock::Now.
    if (m_mode == RecordMode::Undecided)
        decide();
    if (m_mode != RecordMode::Playing) {
        m_frameTime = realSeconds;
        return realSeconds;
    }
    if (m_frameTime == 0.0) {
        std::uint64_t bits = 0;
        if (readEntry(bits))
            m_frameTime = std::bit_cast<double>(bits);
    }
    return m_frameTime;
}

void InputRecorder::recordOrPlayback(ChannelTable& table) {
    AimDelta none;
    recordOrPlayback(table, none);
}

void InputRecorder::recordOrPlayback(ChannelTable& table, AimDelta& aim) {
    // MA 0x0001cdf0 Input::ReadPlaybackRecords.
    if (m_mode == RecordMode::Recording) {
        // OpenMA: the first frame with mouse aim starts the extension.
        if (!aim.empty() && !m_extended) {
            appendLE32(m_out, low32(kExtensionTag));
            appendLE32(m_out, high32(kExtensionTag));
            m_extended = true;
        }
        // The clock's low dword raised to 20 (in the cached clock too), the
        // 8 bytes written, then each of port 0's live channels that differs
        // from the last frame's snapshot (a float compare: -0 equals 0).
        // OpenMA: raised to 32 in the extension.
        const std::uint32_t limit = recordLimit();
        std::uint64_t bits = std::bit_cast<std::uint64_t>(m_frameTime);
        if (low32(bits) < limit) {
            bits = (bits & 0xffffffff00000000ull) | limit;
            m_frameTime = std::bit_cast<double>(bits);
        }
        appendLE32(m_out, low32(bits));
        appendLE32(m_out, high32(bits));
        for (int ch = 0; ch < kChannelCount; ++ch) {
            const float now = table.live(ch, 1)->value;
            const float last = table.get(ch, 1)->value;
            if (last != now) {
                appendLE32(m_out, static_cast<std::uint32_t>(ch));
                appendLE32(m_out, std::bit_cast<std::uint32_t>(now));
            }
        }
        // OpenMA: the frame's aim, what of it is non-zero.
        if (m_extended && !aim.empty()) {
            auto record = [this](std::uint32_t id, float value) {
                appendLE32(m_out, id);
                appendLE32(m_out, std::bit_cast<std::uint32_t>(value));
            };
            if (aim.yaw != 0.0f)
                record(kAimYawRecord, aim.yaw);
            if (aim.pitch != 0.0f)
                record(kAimPitchRecord, aim.pitch);
            if (aim.flags != 0)
                record(kAimFlagsRecord, static_cast<float>(aim.flags));
        }
        if (m_file.is_open() && m_out.size() >= kFlushBytes)
            flush();
        return;
    }
    if (m_mode != RecordMode::Playing)
        return;
    // The next 8 bytes over the cached clock; while they are a channel
    // record, SetButtonValue(value, channel, 1) and read on. What ends the
    // loop is the next frame's clock, which FrameClock::Now returns then.
    // OpenMA: a failed read ends the loop too. The original reads straight
    // into the cached clock and tests feof only after the loop, so when a
    // recording's last frame changed a channel, the failed read leaves that
    // record in place and the original applies it again and again without
    // end (a hang). A short read at the end (a truncated file) changes
    // nothing here; the C runtime would have copied the bytes it got.
    // OpenMA: in the extension the records 20-31 are the frame's aim.
    aim = {};
    std::uint64_t bits = 0;
    bool ok = readEntry(bits);
    if (ok)
        m_frameTime = std::bit_cast<double>(bits);
    while (ok && low32(bits) < recordLimit()) {
        const std::uint32_t id = low32(bits);
        const float value = std::bit_cast<float>(high32(bits));
        if (id < kRecordLimit)
            table.setChannel(value, static_cast<int>(id), 1);
        else if (id == kAimYawRecord && std::isfinite(value))
            aim.yaw = value;
        else if (id == kAimPitchRecord && std::isfinite(value))
            aim.pitch = value;
        else if (id == kAimFlagsRecord && value >= 0.0f && value < 65536.0f)
            aim.flags = static_cast<std::uint32_t>(value);
        ok = readEntry(bits);
        if (ok)
            m_frameTime = std::bit_cast<double>(bits);
    }
    if (m_eof)
        m_mode = RecordMode::Off;
}

void InputRecorder::flush() {
    if (!m_file.is_open() || m_out.empty())
        return;
    m_file.write(reinterpret_cast<const char*>(m_out.data()), static_cast<std::streamsize>(m_out.size()));
    m_file.flush();
    m_out.clear();
}

bool InputRecorder::inspect(std::span<const std::byte> stream, Summary& out, std::string* error) {
    out = {};
    if (stream.size() % 8 != 0) {
        if (error)
            *error = "the recording ends inside an entry";
        return false;
    }
    for (std::size_t pos = 0; pos < stream.size(); pos += 8) {
        const auto v = loadLE<std::uint64_t>(stream.data() + pos);
        if (v == kExtensionTag) {
            out.extended = true;
            continue;
        }
        if (low32(v) >= (out.extended ? kExtendedRecordLimit : kRecordLimit)) {
            ++out.frames;
            continue;
        }
        if (out.frames == 0) {
            if (error)
                *error = "a channel record comes before the first frame clock";
            return false;
        }
        if (low32(v) < kRecordLimit)
            ++out.records;
        else
            ++out.aimRecords;
    }
    return true;
}

} // namespace ma::input
