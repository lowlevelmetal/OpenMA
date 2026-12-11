#include "game/gui/ControllerMonitor.h"

#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/text/TextManager.h"
#include "game/gui/G34Pending.h"
#include "game/gui/MAComponentColorOverlay.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <string>

namespace ma::game {

namespace pending = pendingG34;

namespace {

ControllerMonitor* g_instance = nullptr; // 0x00383900
bool g_networkCheck = false;             // 0x0038495d

bool deviceConnected(unsigned device) {
    // OpenMA: without an input layer no controller is connected.
    const input::InputLayer* input = World::inputLayer();
    return input != nullptr && input->isDeviceConnected(device);
}

} // namespace

std::u16string formatWithInt(std::u16string_view format, std::int32_t value) {
    std::u16string out;
    bool used = false;
    for (std::size_t i = 0; i < format.size(); ++i) {
        const char16_t c = format[i];
        if (c != u'%' || i + 1 >= format.size()) {
            out.push_back(c);
            continue;
        }
        if (format[i + 1] == u'%') {
            out.push_back(u'%');
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        bool left = false, zero = false, plus = false, space = false;
        for (; j < format.size(); ++j) {
            const char16_t f = format[j];
            if (f == u'-')
                left = true;
            else if (f == u'0')
                zero = true;
            else if (f == u'+')
                plus = true;
            else if (f == u' ')
                space = true;
            else
                break;
        }
        std::size_t width = 0;
        for (; j < format.size() && format[j] >= u'0' && format[j] <= u'9'; ++j)
            width = width * 10 + static_cast<std::size_t>(format[j] - u'0');
        if (j >= format.size() || used) {
            out.append(format.substr(i, j - i));
            i = j - 1;
            continue;
        }
        const char16_t conv = format[j];
        std::string digits;
        std::string sign;
        if (conv == u'd' || conv == u'i') {
            const std::int64_t v = value;
            digits = std::to_string(v < 0 ? -v : v);
            sign = v < 0 ? "-" : (plus ? "+" : (space ? " " : ""));
        } else if (conv == u'u') {
            digits = std::to_string(static_cast<std::uint32_t>(value));
        } else if (conv == u'x' || conv == u'X') {
            static constexpr char kLower[] = "0123456789abcdef";
            static constexpr char kUpper[] = "0123456789ABCDEF";
            const char* hex = conv == u'x' ? kLower : kUpper;
            std::uint32_t v = static_cast<std::uint32_t>(value);
            do {
                digits.insert(digits.begin(), hex[v & 0xf]);
                v >>= 4;
            } while (v != 0);
        } else {
            out.append(format.substr(i, j - i + 1));
            i = j;
            continue;
        }
        used = true;
        std::string text = sign + digits;
        if (text.size() < width) {
            const std::size_t pad = width - text.size();
            if (left)
                text.append(pad, ' ');
            else if (zero)
                text.insert(sign.size(), pad, '0');
            else
                text.insert(0, pad, ' ');
        }
        for (char ch : text)
            out.push_back(static_cast<char16_t>(ch));
        i = j;
    }
    return out;
}

// MA 0x000c3a90 (named MAComponent::Helper_c3a90)
ControllerMonitor::ControllerMonitor() {
    g_instance = this;
}

ControllerMonitor::~ControllerMonitor() {
    if (g_instance == this)
        g_instance = nullptr;
}

ControllerMonitor* ControllerMonitor::instance() {
    return g_instance;
}

bool ControllerMonitor::networkCheck() {
    return g_networkCheck;
}

void ControllerMonitor::setNetworkCheck(bool on) {
    g_networkCheck = on;
}

// MA 0x000c3d20 (named MAComponent::Helper_c3d20)
void ControllerMonitor::attach(engine::GoGuiForm* form) {
    m_form = form;
    if (g_networkCheck) {
        m_connected.fill(true);
        checkActivePorts();
    }
    findLostPort();
    if (m_form == nullptr)
        return;
    // OpenMA: a form without a root has nothing to walk (the original reads
    // through it).
    engine::DBNode* root = m_form->root();
    engine::DBNode* first = root != nullptr ? root->child() : nullptr;
    if (first == nullptr)
        return;
    visit(engine::GoGuiComponent::fromNode(first));
    walk(first->sibling());
    walk(first->child());
}

// MA 0x000c3cb0 (named MAComponent::Helper_c3cb0)
bool ControllerMonitor::update() {
    findLostPort();
    updateText();
    if (!g_networkCheck)
        return checkLocalPlayers();
    return checkActivePorts();
}

// MA 0x000c3a00 (named MAComponent::Helper_c3a00)
void ControllerMonitor::findLostPort() {
    m_port = 0;
    if (!g_networkCheck) {
        for (std::int32_t i = 0; i < PlayerList::countLocal(); ++i) {
            if (!PlayerList::localInputConnected(i)) {                                // MA 0x000d3460
                m_port = static_cast<std::uint32_t>(PlayerList::localInputDevice(i)); // MA 0x000d34e0
                return;
            }
        }
        return;
    }
    for (std::size_t i = 0; i < m_connected.size(); ++i) {
        if (!m_connected[i]) {
            m_port = static_cast<std::uint32_t>(i + 1);
            return;
        }
    }
}

// MA 0x000c3ab0 Controllers::CheckActivePorts
bool ControllerMonitor::checkActivePorts() {
    bool all = true;
    const std::uint32_t active = pending::ActivePortMask();
    for (unsigned i = 0; i < 4; ++i) {
        if ((active & (1u << i)) == 0)
            continue;
        if (!deviceConnected(i + 1)) {
            m_connected[i] = false;
            all = false;
        } else {
            m_connected[i] = true;
        }
    }
    return all;
}

// MA 0x000c3b70 Controllers::CheckLocalPlayers
bool ControllerMonitor::checkLocalPlayers() {
    bool all = true;
    for (std::int32_t i = 0; i < PlayerList::countLocal(); ++i) {
        const auto device = static_cast<std::uint32_t>(PlayerList::localInputDevice(i)); // MA 0x000d34e0
        if (!deviceConnected(device)) {
            PlayerList::setLocalInputConnected(i, false); // MA 0x000d34a0
            all = false;
            continue;
        }
        bool startReleased = false;
        if (!GameOptions::get().isMultiplayer()) { // MA 0x000e5620, +0x84
            // MA 0x0001c440 Input::GetButtonState(START, device): released
            // after the previous frame's stamp. OpenMA: a device the table
            // does not have counts as not released.
            const input::InputLayer* input = World::inputLayer();
            const input::ChannelState* start =
                input != nullptr ? input->channels().get(kStartChannel, static_cast<int>(device)) : nullptr;
            startReleased = start != nullptr && start->releaseStamp > input->channels().previousStamp();
            if (!startReleased) {
                if (!PlayerList::localInputConnected(i))
                    all = false;
                continue;
            }
        }
        PlayerList::setLocalInputConnected(i, true);
    }
    return all;
}

// MA 0x000c3b00 (named MAComponent::Helper_c3b00)
void ControllerMonitor::updateText() {
    const std::uint32_t id =
        (GameOptions::get().isMultiplayer() || g_networkCheck) ? kTextNetwork : kTextLocal;
    // MA 0x0021c700 TextManager::GetString on the World's (+0x50). OpenMA:
    // empty without a text manager.
    const engine::TextManager* texts = World::get().textManager();
    const std::u16string format = texts != nullptr ? std::u16string(texts->getString(id)) : std::u16string();
    const std::u16string text = formatWithInt(format, static_cast<std::int32_t>(m_port));
    if (m_message != nullptr) // OpenMA: the original writes through it
        m_message->setTextW(text);
}

// MA 0x000c3c00 (named MAComponent::Helper_c3c00)
void ControllerMonitor::visit(engine::GoGuiComponent* component) {
    if (component == nullptr) // OpenMA: a node that is not a component
        return;
    // RuntimeObj::IsClass (MA 0x0001cfd0): the class itself, not a subclass.
    const bool isText = component->classId() == MAComponentDebugText::staticClassId();
    const std::uint32_t tab = component->tabId();
    if (!isText) {
        if (tab == kTabLocalOnly) {
            std::uint32_t flags = component->componentFlags();
            if (!g_networkCheck)
                flags |= engine::GoGuiComponent::kVisible;
            else
                flags &= ~engine::GoGuiComponent::kVisible;
            component->setComponentFlags(flags);
            return;
        }
        if (g_networkCheck && tab == kTabOverlay &&
            component->isKindOf(MAComponentColorOverlay::staticClassId())) {
            auto* overlay = static_cast<MAComponentColorOverlay*>(component);
            Rgba8 colour = overlay->overlayColour(); // MA 0x000c3a60
            colour[3] = 0xff;
            overlay->setOverlayColour(colour); // MA 0x00084eb0
        }
        return;
    }
    if (tab == kTabPrompt) {
        m_prompt = component;
    } else if (tab == kTabMessage) {
        m_message = static_cast<MAComponentDebugText*>(component);
        updateText();
    }
}

// MA 0x000c3cf0 (named MAComponent::Helper_c3cf0)
void ControllerMonitor::walk(engine::DBNode* node) {
    while (node != nullptr) {
        visit(engine::GoGuiComponent::fromNode(node));
        walk(node->sibling());
        node = node->child();
    }
}

} // namespace ma::game
