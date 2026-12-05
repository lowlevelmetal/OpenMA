#pragma once

// Effect sequences (.cfx, mgFX::Sequencer): u32 version 0x101, then chunks
// {u32 type, u32 size, payload} to the end of the file. Format notes:
// docs/formats/cfx.md; the meaning of the records is in the effects map
// (fx.md section 2).
//
//   1     controllers to create, size/4 x {u16 module, u16 type}
//   2     emitters to create, size/4 x {u16 module, u16 type}
//   3     timed events, size/8 x {u32 timeMs, u32 eventId}
//   4     one parameter list, size/8 x {u16 param, u8 kind, u8 index, f32 value}
//   5     one track: u32 eventId, then (size-4)/8 x {u8 action, u8
//         targetIsController, u16 paramList, u32 index}
//   0x45  the string table: NUL-separated names (materials, nodes)
// Any other type ends the load.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

inline constexpr std::uint32_t kCfxVersion = 0x101;

namespace cfx {
inline constexpr std::uint32_t kControllers = 1;
inline constexpr std::uint32_t kEmitters = 2;
inline constexpr std::uint32_t kTimedEvents = 3;
inline constexpr std::uint32_t kParamList = 4;
inline constexpr std::uint32_t kTrack = 5;
inline constexpr std::uint32_t kStrings = 0x45;
} // namespace cfx

struct CfxObjectType {
    std::uint16_t module = 0; // controllers: 0 StdCtrl; emitters: 1 ParticleFX
    std::uint16_t type = 0;
};

struct CfxTimedEvent {
    std::uint32_t timeMs = 0;
    std::uint32_t eventId = 0;
};

struct CfxParam {
    std::uint16_t param = 0;
    std::uint8_t kind = 0;  // 0 constant, 1 controller, 2 input slot
    std::uint8_t index = 0; // controller or slot
    float value = 0.0f;
};

struct CfxAction {
    std::uint8_t action = 0; // 0 apply a parameter list, 1 fire an event
    std::uint8_t targetIsController = 0;
    std::uint16_t paramList = 0;
    std::uint32_t index = 0;
};

struct CfxTrack {
    std::uint32_t eventId = 0;
    std::vector<CfxAction> actions;
};

struct CfxChunk {
    std::uint32_t type = 0;
    std::uint32_t size = 0;
    std::uint32_t offset = 0; // of the chunk header
};

struct CfxFile {
    std::uint32_t version = 0;
    std::vector<CfxChunk> chunks; // in file order
    std::vector<CfxObjectType> controllers;
    std::vector<CfxObjectType> emitters;
    std::vector<CfxTimedEvent> timedEvents;
    std::vector<std::vector<CfxParam>> paramLists;
    std::vector<CfxTrack> tracks;
    std::vector<std::string> strings;
    // Sequencer+0x1c4: one more than the largest index of a kind-2
    // parameter (0 when there is none).
    std::uint32_t slotCount = 0;
    // The type of the chunk that ended the load, when one did.
    std::optional<std::uint32_t> unknownType;
    // OpenMA: bytes after the last chunk the original's loop would not read
    // as a whole chunk (a header cut short or a payload past the end).
    bool truncated = false;
};

// MA 0x5fd70 mgFX::Sequencer::Load with MA 0x5f820
// mgFX::Sequencer::LoadChunk. A version other than 0x101 loads nothing (the
// original returns quietly; OpenMA fails with the reason). Records are read
// size/recordSize at a time, so a size that is not a multiple leaves the rest
// of the payload to be read as the next chunk header, as in the original.
std::optional<CfxFile> readCfx(std::span<const std::byte> file, std::string* error = nullptr);

std::string cfxChunkName(std::uint32_t type);

} // namespace ma::fmt
