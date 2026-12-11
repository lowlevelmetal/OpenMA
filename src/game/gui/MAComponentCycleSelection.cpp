#include "game/gui/MAComponentCycleSelection.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "fmt/EnginePath.h"
#include "game/gui/G35Pending.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentLink.h"
#include "moe/PropertyBag.h"

#include <cstdio>

namespace ma::game {

namespace pending = pendingG35;

namespace {

// MA 0x000c32f0 + MA 0x000c3380 (MAComponentLink's search, unit G37): the
// component of the form with the tab id, of the barrel class
// (0x003845f8).
engine::GoGuiComponent* findBarrel(engine::GoGuiForm* form, std::uint32_t tabId) {
    return (MAComponentLink::setLinkClassFilter(MAComponentCycle::staticClassId()),
            MAComponentLink::findLinked(form, tabId));
}

// The component as a barrel (RuntimeObj::IsKindOf with 0x003845f8), null
// when it is none.
MAComponentCycle* asBarrel(engine::GoGuiComponent* component) {
    return MAComponentCycle::from(component);
}

bool isSteady(const MAComponentCycle* barrel) {
    return !barrel->scrollingForward() && !barrel->scrollingBack();
}

// The C runtime's _makepath (replaced): the drive's letter and ':', the
// directory with a '\' added unless it ends in one, the name, and the
// extension with a '.' added unless it starts with one.
std::string makePath(const std::string& drive, const std::string& dir, const std::string& name,
                     const std::string& ext) {
    std::string path;
    if (!drive.empty()) {
        path.push_back(drive[0]);
        path.push_back(':');
    }
    if (!dir.empty()) {
        path += dir;
        if (dir.back() != '/' && dir.back() != '\\')
            path.push_back('\\');
    }
    path += name;
    if (!ext.empty()) {
        if (ext[0] != '.')
            path.push_back('.');
        path += ext;
    }
    return path;
}

} // namespace

// --- MAComponentCycleSelectionText --------------------------------------------------------------

// MA 0x000a6e20 MAComponentCycleSelectionText::ctor
MAComponentCycleSelectionText::MAComponentCycleSelectionText() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a6ca0 MAComponentCycleSelectionText::dtor, MA 0x000a6e60 (deleting)
MAComponentCycleSelectionText::~MAComponentCycleSelectionText() = default;

// MA 0x000a6e80 MAComponentCycleSelectionText::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionText::create() {
    return std::make_unique<MAComponentCycleSelectionText>();
}

std::uint32_t MAComponentCycleSelectionText::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleSelectionText");
    return id;
}

// MA 0x000a6c90 MAComponentCycleSelectionText::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleSelectionText::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleSelectionText");
    return info;
}

// MA 0x000a7140 MAComponentCycleSelectionText::LoadProperties
bool MAComponentCycleSelectionText::loadProperties(const moe::DBPropertyBag& bag) {
    m_linkedId = bag.get("LinkedID", moe::Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentDebugText::loadProperties(bag);
}

// MA 0x000a7030 MAComponentCycleSelectionText::WriteAttributes
bool MAComponentCycleSelectionText::saveProperties(moe::DBPropertyBag& bag) {
    setText(m_baseTextId); // slot 22
    bag.set("LinkedID", moe::Variant::makeUInt32(m_linkedId));
    return MAComponentDebugText::saveProperties(bag);
}

// MA 0x000a6cc0 MAComponentCycleSelectionText::Initialize
bool MAComponentCycleSelectionText::initialize() {
    if (!MAComponentDebugText::initialize())
        return false;
    m_linked = findBarrel(m_form, m_linkedId);
    return true;
}

// MA 0x000a6de0 (named MAComponentCycleSelectionText::Slot22)
void MAComponentCycleSelectionText::setText(std::uint32_t textId) {
    MAComponentDebugText::setText(textId); // MA 0x0008d2b0
    m_baseTextId = textId;
}

MAComponentCycle* MAComponentCycleSelectionText::steadyBarrel() const {
    if (m_linked == nullptr)
        return nullptr;
    MAComponentCycle* barrel = asBarrel(m_linked);
    return barrel != nullptr && isSteady(barrel) ? barrel : nullptr;
}

// MA 0x000a6d10 MAComponentCycleSelectionText::Render
bool MAComponentCycleSelectionText::render() {
    if (steadyBarrel() != nullptr && !MAComponentDebugText::render())
        return false;
    return true;
}

// MA 0x000a6d60 MAComponentCycleSelectionText::Update
bool MAComponentCycleSelectionText::update() {
    MAComponentCycle* barrel = steadyBarrel();
    if (barrel == nullptr)
        return true;
    setTextIdOnly(static_cast<std::uint32_t>(barrel->selectedValue()) + m_baseTextId); // MA 0x000b9130, +0xb0
    return MAComponentDebugText::update();
}

// --- MAComponentCycleSelectionMovie -------------------------------------------------------------

// MA 0x000a7370 MAComponentCycleSelectionMovie::ctor
MAComponentCycleSelectionMovie::MAComponentCycleSelectionMovie() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a7210 MAComponentCycleSelectionMovie::dtor, MA 0x000a73b0 (deleting)
MAComponentCycleSelectionMovie::~MAComponentCycleSelectionMovie() = default;

// MA 0x000a73d0 MAComponentCycleSelectionMovie::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionMovie::create() {
    return std::make_unique<MAComponentCycleSelectionMovie>();
}

std::uint32_t MAComponentCycleSelectionMovie::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleSelectionMovie");
    return id;
}

// MA 0x000a7200 MAComponentCycleSelectionMovie::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleSelectionMovie::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleSelectionMovie");
    return info;
}

// MA 0x000a7840 MAComponentCycleSelectionMovie::LoadProperties
bool MAComponentCycleSelectionMovie::loadProperties(const moe::DBPropertyBag& bag) {
    m_linkedId = bag.get("LinkedID", moe::Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentMovie::loadProperties(bag);
}

// MA 0x000a7740 MAComponentCycleSelectionMovie::WriteAttributes
bool MAComponentCycleSelectionMovie::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("LinkedID", moe::Variant::makeUInt32(m_linkedId));
    return MAComponentMovie::saveProperties(bag);
}

// MA 0x000a7230 MAComponentCycleSelectionMovie::Initialize
bool MAComponentCycleSelectionMovie::initialize() {
    if (!MAComponentMovie::initialize())
        return false;
    // The movie of the Movie path is unloaded at once (its slot 2). The
    // original keeps the object (a leak); OpenMA frees it.
    releaseMovie(m_movie);
    m_linked = findBarrel(m_form, m_linkedId);
    releaseMovie(m_movie);
    m_shownValue = -1;
    return true;
}

// MA 0x000a72b0 MAComponentCycleSelectionMovie::Release
void MAComponentCycleSelectionMovie::release() {
    releaseMovie(m_movie); // slot 2 (OpenMA: and freed)
    MAComponentMovie::release();
}

MAComponentCycle* MAComponentCycleSelectionMovie::barrel() const {
    return m_linked != nullptr ? asBarrel(m_linked) : nullptr;
}

MAComponentCycle* MAComponentCycleSelectionMovie::steadyBarrel() const {
    MAComponentCycle* b = barrel();
    return b != nullptr && isSteady(b) ? b : nullptr;
}

std::string MAComponentCycleSelectionMovie::valueMoviePath(std::int32_t value) const {
    const fmt::SplitPath parts = fmt::cSplitPath(m_moviePath); // _splitpath
    if (parts.name.size() <= 2)
        return {};
    // sprintf("%s%.2d") onto the name less its last two characters.
    char digits[16];
    std::snprintf(digits, sizeof digits, "%.2d", value);
    const std::string name = parts.name.substr(0, parts.name.size() - 2) + digits;
    return makePath(parts.drive, parts.dir, name, ".mgv"); // _makepath
}

// MA 0x000a7570
void MAComponentCycleSelectionMovie::loadValueMovie(std::int32_t value) {
    const std::string path = valueMoviePath(value);
    if (path.empty())
        return;
    engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
    releaseMovie(m_movie);                                             // slot 2 (OpenMA: and freed)
    movies->loadDescriptor(path, &m_movie);                            // MA 0x002066b0
}

// MA 0x000a7670
void MAComponentCycleSelectionMovie::loadSelectedMovie() {
    if (MAComponentCycle* b = barrel())
        loadValueMovie(b->selectedValue()); // MA 0x000b9130
}

// MA 0x000a72e0 MAComponentCycleSelectionMovie::Render
bool MAComponentCycleSelectionMovie::render() {
    if (steadyBarrel() != nullptr && !MAComponentMovie::render())
        return false;
    return true;
}

// MA 0x000a76b0 MAComponentCycleSelectionMovie::Update
bool MAComponentCycleSelectionMovie::update() {
    MAComponentCycle* b = steadyBarrel();
    if (b == nullptr)
        return true;
    const std::int32_t value = b->selectedValue();
    if (value != m_shownValue && value >= 0) {
        releaseMovie(m_movie); // slot 2 (OpenMA: and freed)
        loadSelectedMovie();
        m_shownValue = value;
    }
    return MAComponentMovie::update();
}

// --- MAComponentCycleSelectionSprite ------------------------------------------------------------

// MA 0x000a79e0 MAComponentCycleSelectionSprite::ctor
MAComponentCycleSelectionSprite::MAComponentCycleSelectionSprite() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a7910 MAComponentCycleSelectionSprite::dtor, MA 0x000a7a40 (deleting)
MAComponentCycleSelectionSprite::~MAComponentCycleSelectionSprite() = default;

// MA 0x000a7b90 MAComponentCycleSelectionSprite::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionSprite::create() {
    return std::make_unique<MAComponentCycleSelectionSprite>();
}

std::uint32_t MAComponentCycleSelectionSprite::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleSelectionSprite");
    return id;
}

// MA 0x000a7900 MAComponentCycleSelectionSprite::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleSelectionSprite::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleSelectionSprite");
    return info;
}

// MA 0x000a7da0 MAComponentCycleSelectionSprite::LoadProperties
bool MAComponentCycleSelectionSprite::loadProperties(const moe::DBPropertyBag& bag) {
    m_linkedId = bag.get("LinkedID", moe::Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000a7ca0 MAComponentCycleSelectionSprite::WriteAttributes
bool MAComponentCycleSelectionSprite::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("LinkedID", moe::Variant::makeUInt32(m_linkedId));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000a7930 MAComponentCycleSelectionSprite::Initialize
bool MAComponentCycleSelectionSprite::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    m_linked = findBarrel(m_form, m_linkedId);
    m_framesPerItem = 1;
    return true;
}

// MA 0x000a7a60 MAComponentCycleSelectionSprite::Update
bool MAComponentCycleSelectionSprite::update() {
    if (!MAComponentSprite::update())
        return false;
    if (m_sprite == nullptr) {
        m_frameInItem = 0;
        return true;
    }
    // OpenMA: an item count of 0 (the editor's empty barrel) would divide by
    // zero; it counts as 1.
    const auto perItem = [this] {
        const std::int32_t items = m_itemCount != 0 ? m_itemCount : 1;
        const std::int32_t frames = m_sprite->frameCount() / items; // slot 17
        return frames < 2 ? 1 : frames;
    };
    m_framesPerItem = perItem();
    if (m_linked != nullptr) {
        if (MAComponentCycle* barrel = asBarrel(m_linked)) {
            if (formFlag3c()) {
                m_itemCount = barrel->itemCount(); // MA 0x000b8600
                m_framesPerItem = perItem();
            }
            m_firstFrame = barrel->selectedValue() * m_framesPerItem; // MA 0x000b9130
        }
    }
    m_frameInItem = (m_framesAdvanced + m_frameInItem) % m_framesPerItem;
    const std::int32_t frames = m_sprite->frameCount();
    // OpenMA: a sprite without frames (the original divides by zero).
    if (frames != 0)
        m_sprite->gotoFrame((m_firstFrame + m_frameInItem) % frames); // slot 7
    return true;
}

} // namespace ma::game
