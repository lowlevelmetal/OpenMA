#pragma once

// The parameter interface of the mgFX objects (vtable 0x31fa90, 4 slots, all
// pure; local/re/maps/fx.md 2, 3, 6, 7.3): what the sequencer's parameter
// lists set (Sequencer::ApplyParamList, unit E11). The emitters give it at
// +4 (vtables 0x31fca0 ...), the modules at +4 (0x31faa0, 0x31fb58), the
// controllers as the first four slots of their own vtable (0x31fdfc ...).
// QueryInterface(kParameters) gives it.
//
// Every slot returns 0 (an HRESULT-like status nobody tests) except
// bindController, whose bool tells the sequencer whether to drive the
// parameter from the controller every frame (true) or whether the object
// keeps the controller itself (false: the emitters' per-particle curves).

#include <cstdint>

namespace ma::engine::mgfx {

// The interface ids QueryInterface knows.
namespace iid {
inline constexpr std::uint32_t kUnknown = 0x000;
inline constexpr std::uint32_t kController = 0x200;
inline constexpr std::uint32_t kParameters = 0x300;
inline constexpr std::uint32_t kEmitter = 0x500;
} // namespace iid

class ParameterInterface {
public:
    ParameterInterface() = default;
    ParameterInterface(const ParameterInterface&) = delete;
    ParameterInterface& operator=(const ParameterInterface&) = delete;

    // slot 0: the interface `*id` into *out (null when unknown); returns 0.
    // The id comes by address: MA 0x0005e120 Sequencer::RunTrack stores
    // 0x300 in a local and passes its address, and the implementations read
    // it through the pointer.
    virtual std::int32_t queryInterface(const std::uint32_t* id, void** out) = 0;
    // slot 1: parameter `id` into *out when the object has it; returns 0.
    virtual std::int32_t getParameter(std::uint32_t id, float* out) = 0;
    // slot 2: parameter `id` from *value when the object has it; returns 0.
    virtual std::int32_t setParameter(std::uint32_t id, const float* value) = 0;
    // slot 3: binds controller slot `index` of the owner's sequencer to
    // parameter `id`.
    virtual bool bindController(std::uint32_t id, std::int32_t index) = 0;

protected:
    ~ParameterInterface() = default;
};

} // namespace ma::engine::mgfx
