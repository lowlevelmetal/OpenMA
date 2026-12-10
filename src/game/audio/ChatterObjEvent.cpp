#include "game/audio/ChatterObjEvent.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using moe::Variant;

namespace {

// A level or volume in percent as a voice volume: FLD the float, FMUL
// 65535.0f (0x002e97f8), FMUL 0.01f (0x002f5c84), _ftol2.
std::int32_t percentToVolume(float percent) {
    return ftol32(static_cast<X87>(percent) * static_cast<X87>(65535.0f) * static_cast<X87>(0.01f));
}

// The Load/SaveProperties bodies of the two positioned kinds (each class has
// its own identical copy in the original).
void load3D(const moe::DBPropertyBag& bag, Chatter3DParameters& p) {
    p.insideCone = bag.get("Inside Cone", Variant::makeFloat(p.insideCone)).asFloat();
    p.outsideCone = bag.get("Outside Cone", Variant::makeFloat(p.outsideCone)).asFloat();
    p.outsideVolume = bag.get("Outside Volume", Variant::makeFloat(p.outsideVolume)).asFloat();
    p.distanceFactor = bag.get("Distance Factor", Variant::makeFloat(p.distanceFactor)).asFloat();
    p.dopplerFactor = bag.get("Dopler Factor", Variant::makeFloat(p.dopplerFactor)).asFloat();
}

void save3D(moe::DBPropertyBag& bag, const Chatter3DParameters& p) {
    bag.set("Inside Cone", Variant::makeFloat(p.insideCone));
    bag.set("Outside Cone", Variant::makeFloat(p.outsideCone));
    bag.set("Outside Volume", Variant::makeFloat(p.outsideVolume));
    bag.set("Distance Factor", Variant::makeFloat(p.distanceFactor));
    bag.set("Dopler Factor", Variant::makeFloat(p.dopplerFactor));
}

} // namespace

// --- ChatterObjEvent ---------------------------------------------------------------------

// MA 0x00180800 ChatterObjEvent::ChatterObjEvent
ChatterObjEvent::ChatterObjEvent() {
    setFlags((flags() & ~0x1u) | 0x10u);
}

// MA 0x00180880 ChatterObjEvent::Create
std::unique_ptr<engine::RuntimeObj> ChatterObjEvent::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObjEvent>();
}

std::uint32_t ChatterObjEvent::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObjEvent");
    return id;
}

// MA 0x001805e0 ChatterObjEvent::GetRuntimeClass
const moe::ClassInfo& ChatterObjEvent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObjEvent");
    return info;
}

// MA 0x00181090 ChatterObjEvent::LoadProperties
bool ChatterObjEvent::loadProperties(const moe::DBPropertyBag& bag) {
    m_maxDuration = bag.get("MaxDuration", Variant::makeFloat(m_maxDuration)).asFloat();
    m_randomSelect = bag.get("RandomSelect", Variant::makeInt32(m_randomSelect ? 1 : 0)).asInt32() != 0;
    m_autoMute = bag.get("Auto Mute", Variant::makeInt32(m_autoMute ? 1 : 0)).asInt32() != 0;
    m_priority = bag.get("Priority", Variant::makeInt32(m_priority)).asInt32();
    m_maxDistance = bag.get("Max Distance", Variant::makeFloat(m_maxDistance)).asFloat();
    m_minDistance = bag.get("Min Distance", Variant::makeFloat(m_minDistance)).asFloat();
    m_maxVolume = bag.get("Max Volume", Variant::makeFloat(m_maxVolume)).asFloat();
    m_headroom = bag.get("Headroom", Variant::makeFloat(m_headroom)).asFloat();
    return DBNode::loadProperties(bag);
}

// MA 0x00180a80 ChatterObjEvent::SaveProperties
bool ChatterObjEvent::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("Max Distance", Variant::makeFloat(m_maxDistance));
    bag.set("Min Distance", Variant::makeFloat(m_minDistance));
    bag.set("Max Volume", Variant::makeFloat(m_maxVolume));
    bag.set("Headroom", Variant::makeFloat(m_headroom));
    bag.set("MaxDuration", Variant::makeFloat(m_maxDuration));
    bag.set("RandomSelect", Variant::makeInt32(m_randomSelect ? 1 : 0));
    bag.set("Auto Mute", Variant::makeInt32(m_autoMute ? 1 : 0));
    bag.set("Priority", Variant::makeInt32(m_priority));
    return DBNode::saveProperties(bag);
}

// MA 0x00180790 ChatterObjEvent::IsValidChild
bool ChatterObjEvent::isValidChild(engine::DBNode* child) {
    if (child == nullptr)
        return false;
    if (child->isKindOf(staticClassId()))
        return true;
    // MA 0x0001cfd0 RuntimeObj::IsClass: exactly the class (0 never matches).
    return child->classId() == ChatterObj::staticClassId();
}

// MA 0x00180620 ChatterObjEvent::GetVolume
std::int32_t ChatterObjEvent::volume() const {
    return percentToVolume(m_maxVolume);
}

// --- ChatterObject2DEvent ----------------------------------------------------------------

// MA 0x0017f6e0 ChatterObject2DEvent::ChatterObject2DEvent
ChatterObject2DEvent::ChatterObject2DEvent() {
    setFlags(flags() | 0x11);
}

// MA 0x0017f740 ChatterObject2DEvent::Create
std::unique_ptr<engine::RuntimeObj> ChatterObject2DEvent::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObject2DEvent>();
}

std::uint32_t ChatterObject2DEvent::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObject2DEvent");
    return id;
}

// MA 0x0017f530 ChatterObject2DEvent::GetRuntimeClass
const moe::ClassInfo& ChatterObject2DEvent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObject2DEvent");
    return info;
}

// MA 0x0017fda0 ChatterObject2DEvent::LoadProperties
bool ChatterObject2DEvent::loadProperties(const moe::DBPropertyBag& bag) {
    m_leftLevel = bag.get("Left Level", Variant::makeFloat(m_leftLevel)).asFloat();
    m_rightLevel = bag.get("Right Level", Variant::makeFloat(m_rightLevel)).asFloat();
    m_centerLevel = bag.get("Center Level", Variant::makeFloat(m_centerLevel)).asFloat();
    m_rearLeftLevel = bag.get("Rear Left Level", Variant::makeFloat(m_rearLeftLevel)).asFloat();
    m_rearRightLevel = bag.get("Rear Right Level", Variant::makeFloat(m_rearRightLevel)).asFloat();
    return ChatterObjEvent::loadProperties(bag);
}

// MA 0x0017f8f0 ChatterObject2DEvent::SaveProperties
bool ChatterObject2DEvent::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("Left Level", Variant::makeFloat(m_leftLevel));
    bag.set("Right Level", Variant::makeFloat(m_rightLevel));
    bag.set("Center Level", Variant::makeFloat(m_centerLevel));
    bag.set("Rear Left Level", Variant::makeFloat(m_rearLeftLevel));
    bag.set("Rear Right Level", Variant::makeFloat(m_rearRightLevel));
    return ChatterObjEvent::saveProperties(bag);
}

// MA 0x0017f570 ChatterObject2DEvent::GetMixLevels
ChatterObject2DEvent::MixLevels ChatterObject2DEvent::mixLevels() const {
    return mixLevelsOf(m_leftLevel, m_rightLevel, m_centerLevel, m_rearLeftLevel, m_rearRightLevel);
}

// MA 0x0017f570 (its body on five floats)
ChatterObject2DEvent::MixLevels ChatterObject2DEvent::mixLevelsOf(float left, float right, float center,
                                                                  float rearLeft, float rearRight) {
    MixLevels out;
    out.left = percentToVolume(left);
    out.right = percentToVolume(right);
    out.center = percentToVolume(center);
    out.rearLeft = percentToVolume(rearLeft);
    out.rearRight = percentToVolume(rearRight);
    return out;
}

// --- ChatterObject3DEvent ----------------------------------------------------------------

// MA 0x0017eef0 ChatterObject3DEvent::ChatterObject3DEvent
ChatterObject3DEvent::ChatterObject3DEvent() {
    setFlags(flags() | 0x11);
}

// MA 0x0017ef60 ChatterObject3DEvent::Create
std::unique_ptr<engine::RuntimeObj> ChatterObject3DEvent::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObject3DEvent>();
}

std::uint32_t ChatterObject3DEvent::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObject3DEvent");
    return id;
}

// MA 0x0017eb80 ChatterObject3DEvent::GetRuntimeClass
const moe::ClassInfo& ChatterObject3DEvent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObject3DEvent");
    return info;
}

// MA 0x0017f2a0 ChatterObject3DEvent::LoadProperties
bool ChatterObject3DEvent::loadProperties(const moe::DBPropertyBag& bag) {
    load3D(bag, m_3d);
    return ChatterObjEvent::loadProperties(bag);
}

// MA 0x0017f040 ChatterObject3DEvent::SaveProperties
bool ChatterObject3DEvent::saveProperties(moe::DBPropertyBag& bag) {
    save3D(bag, m_3d);
    return ChatterObjEvent::saveProperties(bag);
}

// --- ChatterObject3DMixEvent -------------------------------------------------------------

// MA 0x0017e460 ChatterObject3DMixEvent::ChatterObject3DMixEvent
ChatterObject3DMixEvent::ChatterObject3DMixEvent() {
    setFlags(flags() | 0x11);
}

// MA 0x0017e4d0 ChatterObject3DMixEvent::Create
std::unique_ptr<engine::RuntimeObj> ChatterObject3DMixEvent::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObject3DMixEvent>();
}

std::uint32_t ChatterObject3DMixEvent::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObject3DMixEvent");
    return id;
}

// MA 0x0017e400 ChatterObject3DMixEvent::GetRuntimeClass
const moe::ClassInfo& ChatterObject3DMixEvent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObject3DMixEvent");
    return info;
}

// MA 0x0017e8f0 ChatterObject3DMixEvent::LoadProperties
bool ChatterObject3DMixEvent::loadProperties(const moe::DBPropertyBag& bag) {
    load3D(bag, m_3d);
    return ChatterObjEvent::loadProperties(bag);
}

// MA 0x0017e690 ChatterObject3DMixEvent::SaveProperties
bool ChatterObject3DMixEvent::saveProperties(moe::DBPropertyBag& bag) {
    save3D(bag, m_3d);
    return ChatterObjEvent::saveProperties(bag);
}

// --- ChatterObjectMusicEvent -------------------------------------------------------------

// MA 0x00180180 ChatterObjectMusicEvent::ChatterObjectMusicEvent
ChatterObjectMusicEvent::ChatterObjectMusicEvent() {
    setFlags(flags() | 0x11);
}

// MA 0x001801d0 ChatterObjectMusicEvent::Create
std::unique_ptr<engine::RuntimeObj> ChatterObjectMusicEvent::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObjectMusicEvent>();
}

std::uint32_t ChatterObjectMusicEvent::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObjectMusicEvent");
    return id;
}

// MA 0x00180030 ChatterObjectMusicEvent::GetRuntimeClass
const moe::ClassInfo& ChatterObjectMusicEvent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObjectMusicEvent");
    return info;
}

// MA 0x001804a0 ChatterObjectMusicEvent::LoadProperties
bool ChatterObjectMusicEvent::loadProperties(const moe::DBPropertyBag& bag) {
    m_fadeRate = bag.get("Fade Rate", Variant::makeInt32(m_fadeRate)).asInt32();
    m_interruptible = bag.get("Interruptible", Variant::makeInt32(m_interruptible ? 1 : 0)).asInt32() != 0;
    return ChatterObjEvent::loadProperties(bag);
}

// MA 0x00180310 ChatterObjectMusicEvent::SaveProperties
bool ChatterObjectMusicEvent::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("Fade Rate", Variant::makeInt32(m_fadeRate));
    bag.set("Interruptible", Variant::makeBool(m_interruptible));
    return ChatterObjEvent::saveProperties(bag);
}

// MA 0x00180080 ChatterObjectMusicEvent::GetFadeSeconds
float ChatterObjectMusicEvent::fadeSeconds() const {
    switch (m_fadeRate) {
    case kFadeSlow:
        return 5.0f;
    case kFadeMedium:
        return 3.0f;
    case kFadeFast:
        return 1.0f;
    default:
        return 0.0f;
    }
}

} // namespace ma::game
