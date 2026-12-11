#pragma once

// The original's input layer as one object: the channel table, the pad
// driver, the rumble mixer and the recorder (mgCore's `Input`, `XboxPad`,
// `Rumble` and `FrameClock`, globals in the original). The ported game
// calls it where the original called those functions; Pads (Pads.h) owns
// it and feeds the driver from OpenMA's virtual controllers.

#include "input/Channels.h"
#include "input/MouseAim.h"
#include "input/PointerLock.h"
#include "input/Recorder.h"
#include "input/Rumble.h"
#include "input/XboxPad.h"

#include <cstdint>

namespace ma::input {

class InputLayer {
public:
    InputLayer() = default;
    InputLayer(const InputLayer&) = delete;
    InputLayer& operator=(const InputLayer&) = delete;

    // MA 0x0001cf20 Input::Update: the new stamp from the cached frame
    // clock; the pads polled and translated unless a recording is playing
    // back with `allowRecord`; with `allowRecord`, the recorder's record or
    // playback step; device 0 summed; the snapshot; the stick directions.
    // The game frame, the front end and the modal dialogs call it with
    // true. OpenMA: where the pads are polled, the mouse's aim and pointer
    // are latched from their sources too (a playback gives port 0's aim from
    // the recording and no pointer), and the recorder records or plays back
    // port 0's aim.
    void update(bool allowRecord);

    // OpenMA: where the mouse's aim (MouseAim.h) and pointer (PointerLock.h)
    // come from (Pads); not owned, null reads as none. An update takes what
    // they hold: the aim and the pointer's presses, releases and wheel are
    // cleared at the source as they are latched, so the game frames that run
    // between two samples (a display below 30 Hz, the catch-up after a hitch)
    // turn the mouse's motion and see its clicks once, in the first of them.
    void setAimSource(AimStates* aims) { m_aimSource = aims; }
    void setPointerSource(PointerState* pointer) { m_pointerSource = pointer; }
    // The aim the mouse asks of device 1-4 (port 0-3) in this game frame, as
    // the last update latched it; nothing for any other device.
    const AimDelta& aim(int device) const;
    // The pointer as the last update latched it (the menus' mouse).
    const PointerState& pointer() const { return m_pointer; }

    // MA 0x0001c5f0 FrameClock::Now: the game timer's clock. `realSeconds`
    // is the real clock (the original's QueryPerformanceCounter seconds).
    double frameClock(double realSeconds) { return m_recorder.now(realSeconds); }

    // MA 0x0001c500 Input::IsDeviceConnected: device 1-4 is that port's
    // pad, device 0 any pad, anything else none.
    bool isDeviceConnected(unsigned device) const;
    // MA 0x0001c400 Input::GetDeviceChanges: the last poll's inserted and
    // removed port masks (either pointer may be null); true when either is
    // non-zero.
    bool deviceChanges(std::uint32_t* inserted, std::uint32_t* removed) const;

    ChannelTable& channels() { return m_channels; }
    const ChannelTable& channels() const { return m_channels; }
    XboxPad& pad() { return m_pad; }
    const XboxPad& pad() const { return m_pad; }
    Rumble& rumble() { return m_rumble; }
    const Rumble& rumble() const { return m_rumble; }
    InputRecorder& recorder() { return m_recorder; }
    const InputRecorder& recorder() const { return m_recorder; }

private:
    ChannelTable m_channels;
    XboxPad m_pad;
    Rumble m_rumble{m_pad};
    InputRecorder m_recorder;
    AimStates* m_aimSource = nullptr;
    PointerState* m_pointerSource = nullptr;
    AimStates m_aims{};
    PointerState m_pointer;
};

} // namespace ma::input
