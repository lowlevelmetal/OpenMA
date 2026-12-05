#include "fmt/EffectFile.h"

#include "core/File.h"

#include <algorithm>
#include <format>
#include <utility>

namespace ma::fmt {
namespace {

std::optional<CfxFile> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

// The stream the loader reads from (StreamIO::Read / IsEOF).
class Stream {
public:
    explicit Stream(std::span<const std::byte> data) : m_data(data) {}
    bool eof() const { return m_pos >= m_data.size(); }
    std::size_t pos() const { return m_pos; }
    bool read(std::size_t n, const std::byte*& out) {
        if (m_data.size() - m_pos < n)
            return false;
        out = m_data.data() + m_pos;
        m_pos += n;
        return true;
    }

private:
    std::span<const std::byte> m_data;
    std::size_t m_pos = 0;
};

} // namespace

std::string cfxChunkName(std::uint32_t type) {
    switch (type) {
    case cfx::kControllers:
        return "controllers";
    case cfx::kEmitters:
        return "emitters";
    case cfx::kTimedEvents:
        return "timed events";
    case cfx::kParamList:
        return "parameter list";
    case cfx::kTrack:
        return "track";
    case cfx::kStrings:
        return "strings";
    default:
        return std::format("unknown {:#x}", type);
    }
}

// MA 0x5fd70 mgFX::Sequencer::Load
std::optional<CfxFile> readCfx(std::span<const std::byte> file, std::string* error) {
    Stream in(file);
    const std::byte* p = nullptr;
    if (!in.read(4, p))
        return fail(error, "cfx: shorter than its version");
    CfxFile cfx;
    cfx.version = loadLE<std::uint32_t>(p);
    if (cfx.version != kCfxVersion)
        return fail(error, std::format("cfx: version {:#x} (the engine reads 0x101)", cfx.version));
    // MA 0x5f820 mgFX::Sequencer::LoadChunk, until the end of the stream or a
    // chunk it does not know.
    while (!in.eof()) {
        const std::size_t at = in.pos();
        if (!in.read(8, p)) {
            cfx.truncated = true;
            break;
        }
        CfxChunk chunk{loadLE<std::uint32_t>(p), loadLE<std::uint32_t>(p + 4),
                       static_cast<std::uint32_t>(at)};
        bool cut = false;
        switch (chunk.type) {
        case cfx::kControllers:
        case cfx::kEmitters: {
            auto& list = chunk.type == cfx::kControllers ? cfx.controllers : cfx.emitters;
            for (std::uint32_t i = 0; i < chunk.size >> 2 && !cut; ++i) {
                if ((cut = !in.read(4, p)))
                    break;
                list.push_back({loadLE<std::uint16_t>(p), loadLE<std::uint16_t>(p + 2)});
            }
            break;
        }
        case cfx::kTimedEvents:
            for (std::uint32_t i = 0; i < chunk.size >> 3 && !cut; ++i) {
                if ((cut = !in.read(8, p)))
                    break;
                cfx.timedEvents.push_back({loadLE<std::uint32_t>(p), loadLE<std::uint32_t>(p + 4)});
            }
            break;
        case cfx::kParamList: {
            std::vector<CfxParam> list;
            for (std::uint32_t i = 0; i < chunk.size >> 3 && !cut; ++i) {
                if ((cut = !in.read(8, p)))
                    break;
                CfxParam param{loadLE<std::uint16_t>(p), std::to_integer<std::uint8_t>(p[2]),
                               std::to_integer<std::uint8_t>(p[3]), loadLE<float>(p + 4)};
                if (param.kind == 2)
                    cfx.slotCount = std::max<std::uint32_t>(cfx.slotCount, param.index + 1u);
                list.push_back(param);
            }
            cfx.paramLists.push_back(std::move(list));
            break;
        }
        case cfx::kTrack: {
            if (chunk.size < 4)
                return fail(error, std::format("cfx: track chunk at {:#x} smaller than its event id", at));
            CfxTrack track;
            if ((cut = !in.read(4, p)))
                break;
            track.eventId = loadLE<std::uint32_t>(p);
            for (std::uint32_t i = 0; i < (chunk.size - 4) >> 3 && !cut; ++i) {
                if ((cut = !in.read(8, p)))
                    break;
                track.actions.push_back({std::to_integer<std::uint8_t>(p[0]),
                                         std::to_integer<std::uint8_t>(p[1]), loadLE<std::uint16_t>(p + 2),
                                         loadLE<std::uint32_t>(p + 4)});
            }
            cfx.tracks.push_back(std::move(track));
            break;
        }
        case cfx::kStrings: {
            // The original loops forever over an empty table; OpenMA refuses it.
            if (chunk.size == 0)
                return fail(error, std::format("cfx: empty string chunk at {:#x}", at));
            if ((cut = !in.read(chunk.size, p)))
                break;
            // A string starts at the table's first byte and after every NUL
            // but the last byte's.
            const std::string_view blob(reinterpret_cast<const char*>(p), chunk.size);
            const auto stringAt = [&](std::size_t start) {
                const auto end = blob.find('\0', start);
                return std::string(blob.substr(start, end == std::string_view::npos ? end : end - start));
            };
            if (chunk.size != 1) {
                for (std::size_t i = 0; i < chunk.size - 1; ++i) {
                    if (i == 0)
                        cfx.strings.push_back(stringAt(0));
                    else if (blob[i] == '\0')
                        cfx.strings.push_back(stringAt(i + 1));
                }
            }
            break;
        }
        default:
            cfx.unknownType = chunk.type;
            break;
        }
        if (cut) {
            cfx.truncated = true;
            break;
        }
        cfx.chunks.push_back(chunk);
        if (cfx.unknownType)
            break;
    }
    return cfx;
}

} // namespace ma::fmt
