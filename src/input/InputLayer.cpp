#include "input/InputLayer.h"

namespace ma::input {

void InputLayer::update(bool allowRecord) {
    // MA 0x0001cf20 Input::Update.
    m_channels.advanceStamp(m_recorder.frameTime());
    if (!(allowRecord && m_recorder.isPlayback())) {
        m_pad.update(m_channels);
        // OpenMA: the mouse's aim and pointer, read with the pads.
        m_aims = m_aimSource != nullptr ? *m_aimSource : AimStates{};
        m_pointer = m_pointerSource != nullptr ? *m_pointerSource : PointerState{};
    } else {
        m_aims = {};
        m_pointer = {};
    }
    if (allowRecord)
        m_recorder.recordOrPlayback(m_channels, m_aims[0]);
    m_channels.finishUpdate();
}

const AimDelta& InputLayer::aim(int device) const {
    static const AimDelta kNone{};
    return device >= 1 && device <= kPortCount ? m_aims[static_cast<std::size_t>(device - 1)] : kNone;
}

bool InputLayer::isDeviceConnected(unsigned device) const {
    // MA 0x0001c500 Input::IsDeviceConnected.
    if (device == 0)
        return m_pad.isConnected(0) || m_pad.isConnected(1) || m_pad.isConnected(2) || m_pad.isConnected(3);
    if (device < 5)
        return m_pad.isConnected(static_cast<int>(device) - 1);
    return false;
}

bool InputLayer::deviceChanges(std::uint32_t* inserted, std::uint32_t* removed) const {
    // MA 0x0001c400 Input::GetDeviceChanges.
    if (inserted)
        *inserted = m_pad.insertedMask();
    if (removed)
        *removed = m_pad.removedMask();
    return m_pad.insertedMask() != 0 || m_pad.removedMask() != 0;
}

} // namespace ma::input
