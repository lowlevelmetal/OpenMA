#include "game/player/MAInput.h"

#include "engine/bootstrap/Registry.h"
#include "game/player/MAInputMsg.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "input/InputLayer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The device a camera-only pad uses.
constexpr std::int32_t kCameraDevice = 4;

// MA 0x0001c500 Input::IsDeviceConnected (the input module's). OpenMA: no
// device is connected without an input layer.
bool deviceConnected(std::int32_t device) {
    const input::InputLayer* layer = World::inputLayer();
    return layer != nullptr && device >= 0 && layer->isDeviceConnected(static_cast<unsigned>(device));
}

} // namespace

MAInput* asMAInput(MoeEntity* entity) {
    if (entity == nullptr || !entity->isKindOf(classId("MAInput")))
        return nullptr;
    return static_cast<MAInput*>(entity);
}

// MA 0x001424f0 MAInput::MAInput
MAInput::MAInput()
    : m_bindingA(bindInputChannel(input::kChDpadUp, 0)), m_bindingB(bindInputChannel(input::kChDpadUp, 0)) {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00142590 MAInput::~MAInput
MAInput::~MAInput() = default;

// MA 0x00142800 MAInput::Create
std::unique_ptr<MoeEntity> MAInput::create() {
    return std::make_unique<MAInput>();
}

// MA 0x001422b0 MAInput::GetClassInfo
const moe::ClassInfo* MAInput::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAInput");
    return info;
}

// MA 0x001423a0
const char* MAInput::typeName() const {
    return "Gamepad (user control)";
}

// MA 0x001422c0
bool MAInput::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (!m_cameraOnly && !parent->isKindOf(classId("MAPlayer")))
        return false;
    return true;
}

// MA 0x001429a0 MAInput::Validate
bool MAInput::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error))
        return false;
    if (parent() == nullptr) {
        error = "MAInput must have a parent";
        return false;
    }
    if (parent()->isKindOf(classId("MAPlayer")))
        return true;
    error = "MAInput parent must be a player";
    return false;
}

// MA 0x001424b0 MAInput::CopyFrom
void MAInput::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks IsKindOf(MAInput) of the source and ignores the
    // answer. OpenMA: the device is copied only from an MAInput.
    if (const MAInput* input = asMAInput(const_cast<MoeEntity*>(&src)))
        m_device = input->m_device;
    MAEntity::copyFrom(src, keepIdentity);
}

// MA 0x001428d0 MAInput::SaveProperties
bool MAInput::saveProperties(moe::PropertyBag& bag) {
    bag.set("CameraController", Variant::makeInt32(m_cameraOnly ? 1 : 0));
    return true;
}

// MA 0x00142a30 MAInput::LoadProperties
bool MAInput::loadProperties(const moe::PropertyBag& bag) {
    m_cameraOnly = bag.get("CameraController", Variant::makeInt32(0)).asInt32() != 0;
    return true;
}

// MA 0x00142360 MAInput::IsConnected
bool MAInput::isConnected() {
    if (m_connected && !m_cameraOnly && !deviceConnected(m_device))
        m_connected = false;
    return m_connected;
}

// MA 0x00142600 MAInput::Activate
bool MAInput::activate() {
    if (!MAEntity::activate())
        return false;
    m_bindingA = bindInputChannel(input::kChBack, 0);
    m_bindingB = bindInputChannel(input::kChY, kCameraDevice);
    MAPlayer* player = asMAPlayer(parent());
    if (player == nullptr)
        return false;
    player->setInputActive(true);
    m_device = player->port() + 1;
    if (m_cameraOnly)
        m_device = kCameraDevice;
    m_controlMap.init(m_device, player->localIndex() > 0);
    return true;
}

// MA 0x00142740 MAInput::Tick
void MAInput::update(std::uint32_t /*dtMs*/) {
    if (m_connected) {
        if (m_cameraOnly)
            return;
        if (!deviceConnected(m_device))
            m_connected = false;
    }
    if (m_cameraOnly)
        return;
    MAPlayer* player = asMAPlayer(parent());
    if (player == nullptr)
        return;
    if (m_device == 0 && PlayerList::countLocal() > 1) {
        m_device = player->port() + 1;
        m_controlMap.init(m_device, player->localIndex() > 0);
    }
    sendActions(player);
}

// MA 0x001423b0 MAInput::SendActions
void MAInput::sendActions(MoeEntity* player) {
    MAInputMsg msg(player, this);
    InputEvent event;
    msg.setDevice(m_device);
    m_controlMap.evaluateAll();
    for (int i = 0; i < ControlMap::kActionCount; ++i) {
        if (m_controlMap.getActionEvent(i, event)) {
            msg.event() = event;
            msg.post();
        }
    }
    // The end-of-frame marker carries the last event fetched.
    event.id = input_action::EndOfFrame;
    msg.event() = event;
    msg.post();
}

} // namespace ma::game
