#include "input/InputLayer.h"

#include <utility>

namespace ma::input {

void InputLayer::update(bool allowRecord) {
    // MA 0x0001cf20 Input::Update.
    m_channels.advanceStamp(m_recorder.frameTime());
    if (!(allowRecord && m_recorder.isPlayback())) {
        m_pad.update(m_channels);
        // OpenMA: the mouse's aim and pointer, read with the pads and taken
        // from their source (an aim is turned and a click seen once).
        m_aims = {};
        if (m_aimSource != nullptr)
            m_aims = std::exchange(*m_aimSource, AimStates{});
        m_pointer = {};
        if (m_pointerSource != nullptr) {
            m_pointer = *m_pointerSource;
            m_pointerSource->pressed = 0;
            m_pointerSource->released = 0;
            m_pointerSource->wheel = 0.0f;
        }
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
