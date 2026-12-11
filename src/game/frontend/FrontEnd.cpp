#include "game/frontend/FrontEnd.h"

#include "core/LaunchData.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/DBNode.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "game/app/App.h"
#include "game/app/Launch.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentColorOverlay.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentHealth.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentList.h"
#include "game/gui/MAComponentMovie.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <array>
#include <cstring>
#include <format>
#include <span>
#include <vector>

namespace ma::game {

namespace pending = g32_pending;
using engine::DBNode;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::GoGuiRect;

// MA 0x00084f00 (named maybe_MAFrontEnd::Helper_84f00)
PopupStyle::PopupStyle()
    : width(0x208), height(0x154), blending(2), frame(true), panel(true), inset(2), thickness(2),
      panelColour{0, 0, 0, 0xcc}, frameColour{0x1c, 0x3c, 0x46, 0xff}, bodyColour{0x66, 0x66, 0x66, 0xff},
      headingColour{0x66, 0x66, 0x66, 0xff} {}

namespace frontend {

namespace {

// MA 0x0021cb90 FontManager::LoadFont(path, &font, 0) on the World's font
// manager (+0x30, MA 0x0007b3e0). OpenMA: false without a font manager.
bool loadFont(std::string_view path, engine::mgFont** out) {
    engine::FontManager* fonts = World::get().fontManager();
    return fonts != nullptr && fonts->loadFont(path, out, false);
}

// The last popup's layout and pieces (0x003838a0..0x003838ec, 0x00383884,
// 0x00383888, 0x0038388c, 0x00383890).
std::array<GoGuiRect, 5> g_popupRects{};
GoGuiComponent* g_popupPanel = nullptr;
GoGuiComponent* g_popupHeading = nullptr;
GoGuiComponent* g_popupBody = nullptr;
int g_legendLeft = 0;
ModalFrameHook* g_modalHook = nullptr;   // 0x00383880
bool g_modalOwnFrames = false;           // 0x00383894
GoGuiComponent* g_legendFound = nullptr; // 0x00383898, the legend walk's result

// The legend sprites (0x002f0ba0, 0x002f0b80, 0x002f0b60).
constexpr const char* kButtonA = "\\sprites\\Controls\\button_a.tif";
constexpr const char* kButtonB = "\\sprites\\Controls\\button_b.tif";
constexpr const char* kButtonX = "\\sprites\\Controls\\button_x.tif";

// The screen the popups centre on.
constexpr int kScreenCentreX = 0x140;
constexpr int kScreenCentreY = 0xf0;
constexpr int kScreenWidth = 0x280;
constexpr int kScreenHeight = 0x1e0;

std::uint32_t classIdOf(std::string_view name) {
    return engine::classId(name);
}

// A node made in the form's database with a fresh id (MA 0x000226e0
// DBNodeDB::CreateNode, MA 0x00022be0 DBNodeDB::NextFreeId); null when the
// class cannot be made.
DBNode* makeNode(GoGuiForm* form, std::uint32_t classId) {
    DBNode* node = form->createNode(classId);
    if (node == nullptr) {
        log::warn("frontend: class {:#010x} cannot be made", classId);
        return nullptr;
    }
    node->setId(form->nextFreeId());
    return node;
}

// The original appends a node to a parent's children inline: detached from
// a parent it has, then after the last child (DBNode::attachTo with append).
void appendChild(DBNode* parent, DBNode* node) {
    node->attachTo(parent, true);
}

void setViewport(GoGuiComponent* c, int x, int y, int width, int height) {
    c->setViewport({x, y, width, height});
}

// MA 0x00085100: the legend walk's visitor.
bool legendVisitor(DBNode* node, std::uintptr_t tabId) {
    if (node->classId() == GoGuiComponent::staticClassId()) { // RuntimeObj::IsClass
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c != nullptr && str::iequals(node->description(), "legend") &&
            c->tabId() == static_cast<std::uint32_t>(tabId)) {
            g_legendFound = c;
            return false;
        }
    }
    return true;
}

std::u16string textOf(std::uint32_t id) {
    return World::get().getText(id); // World::Get, World+0x50, MA 0x0021c700
}

void putU32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xff));
}

std::vector<std::byte> u32Bytes(std::uint32_t v) {
    std::vector<std::byte> out;
    putU32(out, v);
    return out;
}

// The menu stack to rebuild: the count, then the class ids.
std::vector<std::byte> queuedMenus(std::initializer_list<std::string_view> classes) {
    std::vector<std::byte> out;
    putU32(out, static_cast<std::uint32_t>(classes.size()));
    for (std::string_view name : classes)
        putU32(out, classIdOf(name));
    return out;
}

} // namespace

// MA 0x00084dd0 MAFrontEnd::GetMenuFontPath
const char* menuFontPath() {
    return kMenuFontPath;
}

// MA 0x00084de0 MAFrontEnd::GetListFontPath
const char* listFontPath() {
    return kListFontPath;
}

// MA 0x00084df0
int legendLeft() {
    return g_legendLeft;
}

// MA 0x00084e00
const GoGuiRect& popupRect(int index) {
    // OpenMA: an index past the five rectangles gives an empty one (the
    // original reads on past its table; every caller asks for 3).
    static const GoGuiRect kNone{};
    if (index < 0 || index >= static_cast<int>(g_popupRects.size()))
        return kNone;
    return g_popupRects[static_cast<std::size_t>(index)];
}

// MA 0x00084e10
GoGuiComponent* popupPanel() {
    return g_popupPanel;
}

// MA 0x00084e20
GoGuiComponent* popupHeading() {
    return g_popupHeading;
}

// MA 0x00084e30
GoGuiComponent* popupBody() {
    return g_popupBody;
}

// MA 0x00084e40
void setModalFrameHook(ModalFrameHook* hook) {
    g_modalHook = hook;
}

ModalFrameHook* modalFrameHook() {
    return g_modalHook;
}

// MA 0x00084e50
void setModalOwnFrames(bool on) {
    g_modalOwnFrames = on;
}

// MA 0x00082e80
void setFormEnabled(GoGuiForm* form, bool on) {
    const std::uint32_t flags = form->formFlags();
    form->setFormFlags(on ? (flags | GoGuiForm::kEnabled) : (flags & ~GoGuiForm::kEnabled));
}

// MA 0x00082ea0
int listRowCount(GoGuiComponent* list) {
    // OpenMA: 0 for a component that is no MAComponentList (the original
    // reads its row vector unchecked).
    const MAComponentList* l = MAComponentList::from(list);
    return l != nullptr ? l->rowCount() : 0;
}

// MA 0x00084e60. OpenMA: nothing for a component that is no text (the
// original writes its fields).
void setTextColour(GoGuiComponent* text, const ColourBytes& colour, int state) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(text))
        t->setStateColour(static_cast<std::size_t>(state), colour, alphaOf(colour)); // +0xde, +0xf8
}

// MA 0x00084eb0: ported with the class as MAComponentColorOverlay::
// SetOverlayColor (unit G34). OpenMA: nothing for a component that is no
// colour overlay.
void setOverlayColour(GoGuiComponent* overlay, const ColourBytes& colour) {
    if (MAComponentColorOverlay* o = MAComponentColorOverlay::from(overlay))
        o->setOverlayColour(colour);
}

// MA 0x00084f60 (named MAFrontEnd::GetListFont)
int listFontHeight() {
    engine::mgFont* font = nullptr;
    if (!loadFont(kListFontPath, &font) || font == nullptr)
        return 0;
    const int height = font->lineHeight(); // MA 0x0007b5f0
    font->release();                       // slot 3 (+0x0c)
    return height;
}

// MA 0x00084fc0 MAFrontEnd::GetMenuFont
bool menuFont(engine::mgFont** out) {
    engine::mgFont* font = nullptr;
    if (!loadFont(kMenuFontPath, &font) || font == nullptr)
        return false;
    *out = font;
    return true;
}

// MA 0x00085150 (named maybe_MAFrontEnd::Helper_85150), MA 0x00085100
GoGuiComponent* findLegend(GoGuiForm* form, std::uint32_t tabId) {
    if (form == nullptr || form->root() == nullptr)
        return nullptr;
    g_legendFound = nullptr;
    DBNode::traversePreOrder(form->root(), tabId, &legendVisitor, nullptr); // MA 0x000229c0
    return g_legendFound;
}

// MA 0x000851a0 MAFrontEnd::CreateTextForm
GoGuiComponent* createTextForm(GoGuiForm* form, std::u16string_view text, const ColourBytes& colour,
                               const char* fontPath) {
    DBNode* node = makeNode(form, classIdOf("MAComponentDebugText")); // 0x00383a80
    if (node == nullptr)
        return nullptr; // OpenMA: the original faults
    appendChild(form->root(), node);
    GoGuiComponent* component = GoGuiComponent::fromNode(node);
    // OpenMA: a component that is no text (none is) is left as it is.
    if (MAComponentDebugText* t = MAComponentDebugText::from(component)) {
        t->setTextW(text); // MA 0x0008ced0
        t->setFontPath(fontPath != nullptr ? fontPath : kMenuFontPath);
        // The normal state's colour (state 1: +0xe2..+0xe5, +0xfc).
        t->setStateColour(engine::GoGuiComponent::kStateNormal, colour, alphaOf(colour));
    }
    return component;
}

// MA 0x00085280 MAFrontEnd::CreateButtonLegend
int createButtonLegend(const GoGuiRect& row, GoGuiForm* form, engine::TextWriter* writer,
                       std::u16string_view text, int right, int fontHeight, const char* sprite,
                       std::uint32_t tabId, const ColourBytes& colour) {
    GoGuiComponent* legend = findLegend(form, tabId);
    if (legend == nullptr) {
        DBNode* node = form->createNode(GoGuiComponent::staticClassId()); // 0x003684f8
        if (node == nullptr)
            return right - 20; // OpenMA: the original faults
        legend = GoGuiComponent::fromNode(node);
        legend->setTabId(tabId);
        node->setDescription("legend"); // MA 0x0002c910
        node->setId(form->nextFreeId());
        appendChild(form->root(), node);
    }
    int width = engine::measureTextWidth(*writer, text); // MA 0x0007ad70
    if (sprite != nullptr)
        width += 0x18;
    const int y = row.y;
    const int height = row.height;
    const int left = right - width;
    GoGuiComponent* label = createTextForm(form, text, colour, kListFontPath);
    if (label != nullptr) {
        appendChild(legend, label);
        setViewport(label, left, y, (right - left) + 1, height);
        if (MAComponentDebugText* t = MAComponentDebugText::from(label))
            t->setJustification(2, 0); // right, top (+0xd4, +0xd8)
        if (sprite != nullptr) {
            if (DBNode* node = makeNode(form, classIdOf("MAComponentImage"))) { // 0x00383a88
                appendChild(label, node);
                GoGuiComponent* image = GoGuiComponent::fromNode(node);
                if (MAComponentImage* i = MAComponentImage::from(image))
                    i->setTextureName(sprite); // +0x94
                setViewport(image, left, fontHeight / 2 - 0x10 + y, 0x20, 0x20);
            }
        }
    }
    return left - 0x14;
}

// MA 0x000854c0 MAFrontEnd::CreatePopupForm (assembly read)
GoGuiForm* createPopupForm(const std::optional<std::u16string>& body,
                           const std::optional<std::u16string>& heading, std::uint32_t buttons,
                           const PopupStyle* style, bool dim) {
    PopupStyle s;
    if (style != nullptr)
        s = *style; // MA 0x00091f40
    const std::uint32_t legendButtons = buttons & 0xff;
    auto* form = new GoGuiForm();
    DBNode* root = makeNode(form, engine::GoGuiRootComponent::staticClassId()); // 0x003685c4
    form->setRoot(root);
    if (root == nullptr)
        return form; // OpenMA: the original faults
    if (dim) {
        // A full-screen black overlay under the panel.
        if (DBNode* node = makeNode(form, classIdOf("MAComponentColorOverlay"))) { // 0x00384208
            appendChild(root, node);
            GoGuiComponent* overlay = GoGuiComponent::fromNode(node);
            setViewport(overlay, 0, 0, kScreenWidth, kScreenHeight);
            if (MAComponentColorOverlay* o = MAComponentColorOverlay::from(overlay)) {
                o->setOverlay({0, 0, 0, 0xff}, 1.0f); // +0x99, +0xa0
                o->setBlending(1);                    // +0xb8
                o->setFrameEnabled(false);            // +0xa4
            }
        }
    }
    GoGuiComponent* panel = nullptr;
    if (s.panel) {
        if (DBNode* node = makeNode(form, classIdOf("MAComponentColorOverlay"))) {
            appendChild(root, node);
            panel = GoGuiComponent::fromNode(node);
        }
        g_popupPanel = panel;
    }
    // The layout (integer halves toward zero, as the CDQ/SAR pairs give).
    const int x0 = kScreenCentreX - s.width / 2;
    const int margin = s.inset * 2 + 10;
    const int y0 = kScreenCentreY - s.height / 2;
    const int textX = margin + x0;
    const int textY = y0 + margin;
    const int margins = s.inset * 4 + 0x14;
    const int textW = s.width - margins;
    const int textH = s.height - margins;
    const int bodyY = textY + 0x20;
    const int bodyH = textH - 0x40;
    const int legendY = bodyH + bodyY + 0xd;
    if (panel != nullptr) {
        setViewport(panel, x0, y0, s.width, s.height);
        if (MAComponentColorOverlay* o = MAComponentColorOverlay::from(panel)) {
            o->setOverlay(s.panelColour, alphaOf(s.panelColour));                          // +0x99, +0xa0
            o->setBlending(s.blending);                                                    // +0xb8
            o->setFrameEnabled(s.frame);                                                   // +0xa4
            o->setFrameStyle(s.inset, s.thickness, s.frameColour, alphaOf(s.frameColour)); // +0xa8..+0xb4
        }
    }
    g_popupHeading = nullptr;
    if (heading) {
        g_popupHeading = createTextForm(form, *heading, s.headingColour, kHeadingFontPath);
        if (g_popupHeading != nullptr) {
            setViewport(g_popupHeading, textX, textY, textW, 0x20);
            if (MAComponentDebugText* t = MAComponentDebugText::from(g_popupHeading))
                t->setJustification(1, 0); // centred, top
        }
    }
    g_popupBody = nullptr;
    if (body) {
        g_popupBody = createTextForm(form, *body, s.bodyColour, nullptr);
        if (g_popupBody != nullptr) {
            setViewport(g_popupBody, textX, bodyY, textW, bodyH);
            if (MAComponentDebugText* t = MAComponentDebugText::from(g_popupBody))
                t->setJustification(1, 0);
        }
    }
    int right = textW - 0xb + textX;
    if (legendButtons != 0) {
        engine::mgFont* font = nullptr;
        if (!loadFont(kMenuFontPath, &font) || font == nullptr)
            return form;                           // the layout is not recorded
        const int fontHeight = font->lineHeight(); // MA 0x0007b5f0
        engine::TextWriter writerOnStack;          // MA 0x0007b4d0
        engine::TextWriter* writer = &writerOnStack;
        writer->setFont(font); // MA 0x0007b540
        font->release();       // slot 3 (+0x0c)
        const GoGuiRect row{textX, legendY, textW, 0x20};
        const ColourBytes grey{0x80, 0x80, 0x80, 0x80};
        const auto entry = [&](std::uint32_t textId, const char* sprite) {
            right = createButtonLegend(row, form, writer, textOf(textId), right, fontHeight, sprite, 0, grey);
        };
        if ((legendButtons & kPopupOk) != 0)
            entry(8, kButtonA);
        if ((legendButtons & kPopupA2) != 0)
            entry(0xb9, kButtonA);
        if ((legendButtons & kPopupA3) != 0)
            entry(5, kButtonA);
        if ((legendButtons & kPopupBack) != 0)
            entry(0x1c, kButtonB);
        if ((legendButtons & kPopupB2) != 0)
            entry(0xba, kButtonB);
        if ((legendButtons & kPopupB3) != 0)
            entry(0x10, kButtonB);
        if ((legendButtons & kPopupX) != 0)
            entry(0x7d8a, kButtonX);
        if ((legendButtons & kPopupB4) != 0)
            entry(0x7d8a, kButtonB);
        // MA 0x0007b380: the writer's destructor at the block's end.
    }
    g_popupRects[0] = {x0, y0, s.width, s.height};
    g_popupRects[1] = {textX, textY, textW, textH};
    g_popupRects[2] = {textX, textY, textW, 0x20};
    g_popupRects[3] = {textX, bodyY, textW, bodyH};
    g_popupRects[4] = {textX, legendY, textW, 0x20};
    g_legendLeft = right;
    return form;
}

// MA 0x00085000 (named maybe_MAFrontEnd::Helper_85000; assembly read)
bool renderModalFrame(std::uint32_t& result, bool controllerRemoved, engine::GoGuiDispatch* owner,
                      GoGuiForm* form, ModalCallback callback, std::uintptr_t arg) {
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
    if (renderer != nullptr) {                    // OpenMA: no renderer, nothing drawn
        renderer->clear(0x16, 0, 1.0f, 0);        // slot 21
        renderer->beginScene();                   // slot 19
    }
    if (owner != nullptr)
        owner->renderUnderlay(); // slot 7
    // A callback's answer ends the box, but under the controller overlay
    // only Game (4) does.
    const auto ask = [&](int phase) {
        if (callback == nullptr)
            return true;
        result = callback(form, phase, arg);
        if (result == engine::kCommandNone)
            return true;
        if (!controllerRemoved || result == engine::kCommandGame)
            return false;
        result = engine::kCommandNone;
        return true;
    };
    if (!ask(1))
        return false;
    form->render();                                                            // the form's slot 10
    if (owner != nullptr && owner->isKindOf(MAGoGuiDispatch::staticClassId())) // 0x003838f0
        static_cast<MAGoGuiDispatch*>(owner)->renderControllerRemoved();
    if (!ask(2))
        return false;
    if (renderer != nullptr)
        renderer->endScene();               // slot 20
    engine::Sprite2DMgr::get()->flushAll(); // MA 0x000111d0, MA 0x00048960
    if (renderer != nullptr)
        renderer->present(); // slot 22
    return true;
}

// MA 0x00085d20 MAFrontEnd::RunModalMessageBox
std::uint32_t runModalMessageBox(engine::GoGuiDispatch* owner, const std::optional<std::u16string>& body,
                                 const std::optional<std::u16string>& heading, std::uint32_t buttons,
                                 const PopupStyle* style, ModalCallback callback, std::uintptr_t arg,
                                 bool dim, int port) {
    using menu_input::pressed;
    using menu_input::released;
    if ((buttons & 0xff) == 0)
        return 0;
    GoGuiForm* form = createPopupForm(body, heading, buttons, style, dim);
    DBNode::initializeTree(form->root()); // MA 0x00022c10
    std::uint32_t result = 0;
    // Frames of its own, unless a game session lends its frame (a network
    // game whose host byte is set, with a hook and without the override).
    const bool ownFrames = !GameOptions::get().isMultiplayer() || !pending::CD1Net_IsHostByte32b() ||
                           g_modalHook == nullptr || g_modalOwnFrames;
    input::InputLayer* input = World::inputLayer();
    if (input != nullptr)
        input->update(true); // MA 0x0001cf20 Input::Update(1)
    // The A buttons count only through Start with kPopupStartOnly.
    const bool faceButtons = (buttons & kPopupStartOnly) == 0;
    const auto finish = [&](std::uint32_t answer) {
        delete form; // its slot 0 with 1
        return answer;
    };
    bool removed = false;
    do {
        for (;;) {
            if (ownFrames || g_modalHook == nullptr) {
                // MA 0x0001f280 Timer::Tick(1). OpenMA: on the game frames'
                // clock (App::midFrameClock), not the real one.
                engine::gameTimer().tick(true, App::midFrameClock());
                engine::mem::newFrame(); // MA 0x0001e860
                if (input != nullptr)
                    input->update(true);
                ChatterBox::get()->update(); // MA 0x000d2220, 0x000d13a0 // MA 0x000d2220, MA 0x000d13a0
                if (engine::SoundMgr* sound = World::get().soundMgr())
                    sound->update(); // MA 0x0002e2e0
            } else {
                g_modalHook->runFrame(); // slot 0
            }
            removed = false;
            if (owner != nullptr && owner->isKindOf(engine::classId("MANetDispatch"))) { // 0x00383d90
                auto* screen = static_cast<MAGoGuiDispatch*>(owner);
                if (!screen->controllerRemovedShown())
                    screen->checkControllers(); // slot 19
                else
                    screen->handleControllerRemoved();
                removed = screen->controllerRemovedShown();
            }
            if (callback != nullptr) {
                result = callback(form, 0, arg);
                if (result != 0) {
                    if (!removed || result == engine::kCommandGame)
                        return finish(result);
                    result = 0;
                }
            }
            if (!removed) {
                if ((buttons & (kPopupOk | kPopupA2 | kPopupA3)) != 0) {
                    if ((faceButtons && pressed(menu_input::bind(input::kChA, port))) ||
                        pressed(menu_input::bind(input::kChStart, port)))
                        ChatterBox::get()->playEvent(("FE_Activate"), nullptr, false);
                    if ((faceButtons && released(menu_input::bind(input::kChA, port))) ||
                        released(menu_input::bind(input::kChStart, port)))
                        return finish(1);
                }
                if ((buttons & (kPopupBack | kPopupB2 | kPopupB3)) != 0) {
                    if ((faceButtons && pressed(menu_input::bind(input::kChB, port))) ||
                        pressed(menu_input::bind(input::kChBack, port)))
                        ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
                    if ((faceButtons && released(menu_input::bind(input::kChB, port))) ||
                        released(menu_input::bind(input::kChBack, port)))
                        return finish(2);
                }
                if ((buttons & kPopupB4) != 0) {
                    if (pressed(menu_input::bind(input::kChB, port)))
                        ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
                    if (released(menu_input::bind(input::kChB, port)))
                        return finish(kPopupB4);
                }
                if ((buttons & kPopupX) != 0) {
                    if (pressed(menu_input::bind(input::kChX, port)))
                        ChatterBox::get()->playEvent(("FE_Activate"), nullptr, false);
                    if (released(menu_input::bind(input::kChX, port)))
                        return finish(kPopupX);
                }
            }
            if (owner != nullptr && owner->isKindOf(MAGoGuiDispatch::staticClassId()))
                static_cast<MAGoGuiDispatch*>(owner)->updateBackgroundForm();
            form->update(); // the form's slot 9
            if (ownFrames || g_modalHook == nullptr)
                break;
            g_modalHook->renderFrame(form); // slot 1
        }
    } while (renderModalFrame(result, removed, owner, form, callback, arg));
    return finish(result);
}

// MA 0x000814b0 MAFrontEnd::SaveMenuStateForRelaunch
void saveMenuStateForRelaunch() {
    LaunchData& store = launch::store();
    if (!store.has("menu_start")) {
        store.set("menu_start", u32Bytes(classIdOf("MAMenuMain"))); // 0x00383874
    } else {
        const std::vector<std::byte>* start = store.get("menu_start");
        std::uint32_t id = 0;
        if (start != nullptr && start->size() >= 4)
            std::memcpy(&id, start->data(), 4);
        if (id == classIdOf("MACampaignManager")) // 0x003839e8
            store.set("menu_queued", queuedMenus({"MAPlayerProfileCampaignSelect", "MAMenuMain"}));
    }
    MACampaignManager::persistProfileNames(); // MA 0x000892b0
    if (!GameOptions::get().isMultiplayer())
        return;
    std::vector<std::byte> queued;
    std::uint32_t startId = 0;
    if (CD1Net::get().mode() == 1) {
        // Xbox Live: the recent players kept for the lobby.
        const std::vector<std::vector<std::byte>> recent = pending::CD1Net_RecentPlayers();
        store.set("recent_count", u32Bytes(static_cast<std::uint32_t>(recent.size())));
        for (std::size_t i = 0; i < recent.size(); ++i)
            store.set(std::format("recent_plr{}", i), recent[i]); // MA 0x00200d70 "recent_plr%d"
        queued = queuedMenus({"MAMenuOnlineLogin", "MAMenuNetSelect", "MAMenuMain"});
        startId = classIdOf("MAMenuOnlineLobby"); // 0x00383b64
    } else if (!GameOptions::get().byte85()) {    // +0x85
        queued = queuedMenus({"MAMenuNetLan", "MAMenuNetSelect", "MAMenuMain"});
        startId = classIdOf("MAMenuNetLanList"); // 0x00383b4c
    } else {
        queued = queuedMenus({"MAMenuNetLan", "MAMenuNetSelect", "MAMenuMain"});
        startId = classIdOf("MAMenuNetNewGame"); // 0x00383b54
    }
    store.set("menu_queued", queued);
    store.set("menu_start", u32Bytes(startId));
    store.set("net_playmask", u32Bytes(CD1Net::playMask()));
    store.set("net_guestmask", u32Bytes(pending::Net_GuestMask()));
    store.set("net_mode", u32Bytes(static_cast<std::uint32_t>(CD1Net::get().mode())));
    store.set("net_slot1", u32Bytes(static_cast<std::uint32_t>(CD1Net::get().slot(0))));
    store.set("net_slot2", u32Bytes(static_cast<std::uint32_t>(CD1Net::get().slot(1))));
}

// MA 0x00081810 MAFrontEnd::RelaunchXbe
void relaunchXbe(std::string_view cmd) {
    LaunchData& store = launch::store();
    if (!cmd.empty())
        store.setString("cmd", cmd); // with its NUL
    saveMenuStateForRelaunch();
    const std::optional<std::vector<std::byte>> blob = store.serialize(); // MA 0x00021f60
    // MA 0x00016636 XLaunchNewImageA("d:\\default.xbe", data), the data
    // none when the store does not serialise: the App's soft relaunch at the
    // end of the game frame (unit G01).
    launch::requestRelaunch(blob);
}

// MA 0x000818e0 (named maybe_MAFrontEnd::Startup)
bool constructAllGuiClasses() {
    // The classes in the original's order (MAPlayerProfileCampaignSelect
    // twice).
    static constexpr std::array<std::string_view, 87> kClasses = {
        "MAComponent",
        "MAComponentImage",
        "MAComponentLink",
        "MAComponentHealth",
        "MAComponentDamage",
        "MAComponentHUDArrow",
        "MAComponentRadar",
        "MAComponentCompass",
        "MAComponentDirecticator",
        "MAComponentSound",
        "MAComponentDebugText",
        "MAComponentCycle",
        "MAComponentCycleMission",
        "MAComponentCycleMechs",
        "MAComponentMechSelectionProfile",
        "MAComponentStatText",
        "MAComponentTargetingModeIndicator",
        "MAComponentWep",
        "MAComponentFrameRateGraph",
        "MAComponent3D",
        "MAComponentRHUD",
        "MAComponentMovie",
        "MAComponentSprite",
        "MAComponentSpriteStat",
        "MAComponentStatSwipe",
        "MAComponentMsnImage",
        "MAComponentMsnMovie",
        "MAComponentMsnSound",
        "MAComponentCycleArrow",
        "MAComponentCheck",
        "MAComponentList",
        "MAComponentSlider",
        "MAComponentSliderArrow",
        "MAComponentCycleSelectionSprite",
        "MAComponentCycleSelectionMovie",
        "MAComponentCycleSelectionText",
        "MAComponentConditionalImage",
        "MAComponentColorOverlay",
        "MAComponentPowerupIcon",
        "MAMenuMain",
        "MAMenuNewMission",
        "MAMenuMechSelect",
        "MASingleHUDScreen",
        "MAMenuOptions",
        "MAMenuMissionBriefing",
        "MAMenuControllerOptions",
        "MAMenuControllerConfig",
        "MAMenuVolume",
        "MAMenuConfirmMechSelection",
        "MAMenuMultiGames",
        "MAMenuEndMission",
        "MAGenericLoadingScreen",
        "MAMenuTitle",
        "MAMenuTitle2",
        "MAMenuObjectives",
        "MAMenuPause",
        "MAMenuNetSelect",
        "MAMenuNetLan",
        "MAMenuNetLanList",
        "MAMenuNetLanLobby",
        "MAMenuNetNewGame",
        "MAMenuOnlineLogin",
        "MAMenuOnlineLobby",
        "MAMenuOnlineQuickMatch",
        "MAMenuOnlineStaging",
        "MAMenuOnlineOptiMatch",
        "MAMenuOnlineFriends",
        "MAMenuOnlineFriendAction",
        "MAMenuOnlineStats",
        "MAMenuOnlineDownload",
        "MACampaignMenuMain",
        "MAPlayerProfileSelect",
        "MAKeyboardNameEntry",
        "MAPlayerDifficultySelect",
        "MAPlayerProfileCampaignSelect",
        "MAPlayerProfileCampaignSelect",
        "MAPlayerSetupEdit",
        "MACampaignManager",
        "MACampaignMovie",
        "MAMenuCredits",
        "MAMenuInGameVolume",
        "MAMenuInGameControllerOptions",
        "MAMenuConfirmQuit",
        "MAMenuConfirmRestart",
        "MAMenuMechStats",
        "MAGoGuiDispatch",
        "MANetDispatch",
    };
    for (std::string_view name : kClasses) {
        // new and the constructor, then the deleting destructor (slot 3).
        if (const engine::RuntimeFactory factory = engine::registry().runtimeFactory(classIdOf(name)))
            factory().reset();
    }
    return true;
}

} // namespace frontend
} // namespace ma::game
