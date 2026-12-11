#include "game/gui/MAComponentFrameRateGraph.h"

#include "core/Timer.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/StatMath.h"
#include "moe/PropertyBag.h"

#include <iterator>

namespace ma::game {

namespace {

// FILD of a dword the original treats as unsigned: 2^32 added (the float
// 0x002e98bc) when it reads as negative.
X87 unsignedToX87(std::uint32_t v) {
    return static_cast<X87>(v);
}

} // namespace

// MA 0x000b3cc0 MAComponentFrameRateGraph::ctor
MAComponentFrameRateGraph::MAComponentFrameRateGraph() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b3b60 MAComponentFrameRateGraph::dtor, MA 0x000b3bf0 MAComponentFrameRateGraph::ScalarDeletingDtor
MAComponentFrameRateGraph::~MAComponentFrameRateGraph() = default;

// MA 0x000b3e10 MAComponentFrameRateGraph::Create
std::unique_ptr<engine::RuntimeObj> MAComponentFrameRateGraph::create() {
    return std::make_unique<MAComponentFrameRateGraph>();
}

std::uint32_t MAComponentFrameRateGraph::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentFrameRateGraph");
    return id;
}

// MA 0x000b3440 MAComponentFrameRateGraph::GetRuntimeClass
const moe::ClassInfo& MAComponentFrameRateGraph::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentFrameRateGraph");
    return info;
}

// MA 0x000b3ec0 MAComponentFrameRateGraph::LoadProperties
bool MAComponentFrameRateGraph::loadProperties(const moe::DBPropertyBag& bag) {
    m_displayTicks = bag.get("DisplayTicks", moe::Variant::makeUInt32(m_displayTicks)).asUInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000b3d60 MAComponentFrameRateGraph::WriteAttributes
bool MAComponentFrameRateGraph::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("DisplayTicks", moe::Variant::makeUInt32(m_displayTicks));
    return MAComponent::saveProperties(bag);
}

// MA 0x000b3960 MAComponentFrameRateGraph::Release
void MAComponentFrameRateGraph::release() {
    if (!m_samples.empty())
        m_samples.clear(); // MA 0x00045ea0 (the deque's clear)
    GoGuiComponent::release();
}

// MA 0x000b3c10 MAComponentFrameRateGraph::Update
bool MAComponentFrameRateGraph::update() {
    if (!GoGuiComponent::update()) // MA 0x00011690
        return false;
    const Timer& timer = engine::gameTimer();
    // OpenMA: an interval of 0 (none is ever set) takes no sample (the
    // original's DIV faults).
    if (m_sampleInterval == 0 || timer.totalFrames() % m_sampleInterval != 0) // 0x003645f4
        return true;
    const float rate = static_cast<float>(timer.fps(m_sampleInterval)); // MA 0x0001eff0, FSTP float
    m_samples.push_front(rate);
    if (static_cast<std::uint32_t>(m_samples.size()) >= m_displayTicks) // `jc`: unsigned
        m_samples.pop_back();                                           // MA 0x000b3990
    return true;
}

// MA 0x000b3530 MAComponentFrameRateGraph::Render
bool MAComponentFrameRateGraph::render() {
    if (!MAComponent::render())
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    const engine::GoGuiRect r = viewport();
    const std::int32_t x = r.x;
    const std::int32_t bottom = stat_math::add32(r.height, r.y);
    if (formShowsOutlines()) {
        sprites->drawRect(rectInts(r).data(), kEditColour, nullptr); // MA 0x00047a20
        return true;
    }
    // The first sample's x: the ticks the deque does not fill (the original
    // counts up to it).
    std::uint32_t pos = m_displayTicks - static_cast<std::uint32_t>(m_samples.size());
    for (auto it = m_samples.begin(); it != m_samples.end(); ++it) {
        const std::uint32_t prev = pos;
        pos += 2;
        if (it == m_samples.begin())
            continue;
        const X87 bottomX = static_cast<X87>(bottom);                  // FILD
        const float bottomStored = static_cast<float>(bottomX);        // FST float
        const X87 y1 = bottomX - static_cast<X87>(*it);                // FSUB float
        const float xStored = static_cast<float>(static_cast<X87>(x)); // FILD, FSTP float
        const engine::Point2 p1 = {static_cast<float>(unsignedToX87(pos) + static_cast<X87>(xStored)),
                                   static_cast<float>(y1)};
        const float earlier = *std::prev(it); // MA 0x000b34d0, the iterator less one
        const engine::Point2 p0 = {
            static_cast<float>(unsignedToX87(prev) + static_cast<X87>(xStored)),
            static_cast<float>(static_cast<X87>(bottomStored) - static_cast<X87>(earlier))};
        sprites->drawLine(p1, p0, kSampleColour); // MA 0x00048470
    }
    const float xStored = static_cast<float>(static_cast<X87>(x)); // FILD, FST float
    const float thirty = static_cast<float>(static_cast<X87>(stat_math::sub32(bottom, 30)));
    const std::uint32_t end = static_cast<std::uint32_t>(x) + pos;
    sprites->drawLine({xStored, thirty}, {static_cast<float>(unsignedToX87(end)), thirty}, kThirtyColour);
    std::int32_t y = bottom;
    for (std::int32_t i = 0; i < kTicks; ++i) {
        const float yStored = static_cast<float>(static_cast<X87>(y));
        const std::int32_t length = (i % 5 != 0) ? 2 : 5;
        const float tip = static_cast<float>(static_cast<X87>(stat_math::add32(length, x)));
        sprites->drawLine({xStored, yStored}, {tip, yStored}, kTickColour);
        y = stat_math::sub32(y, kTickSpacing);
    }
    return true;
}

} // namespace ma::game
