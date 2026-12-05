#include "engine/moe/MoeEntityModifier.h"

#include "core/Crc32.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "moe/PropertyBag.h"

namespace ma::engine {
namespace {

using moe::Variant;

// The respond helpers' root (0x525468) and count (0x52546c).
const MoeEntity* g_respondRoot = nullptr;
int g_respondCount = 0;

// MA 0x002143f0 (named SubModifierTree::DescendFilter): the root, MoeSubObject
// (id global 0x525494) and MoeEntityReference (0x525480) nodes.
bool respondDescendFilter(MoeEntity& e) {
    if (&e == g_respondRoot)
        return true;
    if (e.isKindOf(classId("MoeSubObject")))
        return true;
    return e.isKindOf(classId("MoeEntityReference"));
}

// The callbacks' test: a sub-modifier (id global 0x525474) that can respond
// and has the state.
MoeEntitySubModifier* respondingSubModifier(MoeEntity& e, std::int32_t state) {
    if (!e.isKindOf(classId("MoeEntitySubModifier")))
        return nullptr;
    auto& m = static_cast<MoeEntitySubModifier&>(e);
    if (!m.respondCapable() || m.respondState() != state)
        return nullptr;
    return &m;
}

} // namespace

// --- MoeEntityModifier -------------------------------------------------------------

// MA 0x00213880 MoeEntityModifier::MoeEntityModifier
MoeEntityModifier::MoeEntityModifier() {
    m_flags = (m_flags & ~moe_flag::Templated) | moe_flag::Flag100;
}

// MA 0x00213a90 MoeEntityModifier::Create
std::unique_ptr<MoeEntity> MoeEntityModifier::create() {
    return std::make_unique<MoeEntityModifier>();
}

// MA 0x002138e0 MoeEntityModifier::~MoeEntityModifier
MoeEntityModifier::~MoeEntityModifier() = default;

// MA 0x00213900 MoeEntityModifier::Reset
bool MoeEntityModifier::activate() {
    if (!MoeEntity::activate())
        return false;
    m_reschedule = true;
    return true;
}

// MA 0x00213a60 MoeEntityModifier::ReplaceSetMember
void MoeEntityModifier::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (m_target == oldUid)
        m_target = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid);
}

// MA 0x00213a10 MoeEntityModifier::CopyFrom. OpenMA: the times are taken from
// a modifier only (the original reads src's +0x74.. whatever src is).
void MoeEntityModifier::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MoeEntityModifier"))) {
        const auto& m = static_cast<const MoeEntityModifier&>(src);
        m_startTime = m.m_startTime;
        m_duration = m.m_duration;
        m_timingFlags = m.m_timingFlags;
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x00213870 MoeEntityModifier::GetClassInfo
const moe::ClassInfo* MoeEntityModifier::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeEntityModifier");
    return info;
}

// MA 0x002139c0 (unnamed): the empty string 0x2e8393.
const char* MoeEntityModifier::targetLabel() const {
    return "";
}

// MA 0x00069c50 (GoGuiComponent::GetHelpText, a shared body)
const char* MoeEntityModifier::helpText() const {
    return "No description is available";
}

// MA 0x00213cb0 MoeEntityModifier::IsActiveNow
bool MoeEntityModifier::isActiveNow() {
    return computeActiveNow();
}

bool MoeEntityModifier::computeActiveNow() {
    const std::uint32_t now = gameTimer().gameTimeMs(); // 0x364608
    if (m_reschedule) {
        if ((m_timingFlags & kUseStartTime) == 0)
            m_windowStart = now;
        else
            m_windowStart = m_startTime + now;
        m_windowEnd = m_duration + m_windowStart;
        m_reschedule = false;
    }
    if (now < m_windowStart)
        return false;
    if ((m_timingFlags & kUseDuration) != 0 && m_windowEnd < now)
        return false;
    return true;
}

// MA 0x00011690
bool MoeEntityModifier::shouldRun() {
    return true;
}

// MA 0x00213d20 MoeEntityModifier::SaveProperties
bool MoeEntityModifier::saveProperties(moe::PropertyBag& bag) {
    bag.set("StartTime", Variant::makeUInt32(m_startTime));
    bag.set("Duration", Variant::makeUInt32(m_duration));
    bag.set("TimingFlags", Variant::makeUInt32(m_timingFlags));
    return MoeEntity::saveProperties(bag);
}

// MA 0x00213f30 MoeEntityModifier::LoadProperties
bool MoeEntityModifier::loadProperties(const moe::PropertyBag& bag) {
    m_startTime = bag.get("StartTime", Variant::makeUInt32(m_startTime)).asUInt32();
    m_duration = bag.get("Duration", Variant::makeUInt32(m_duration)).asUInt32();
    m_timingFlags = bag.get("TimingFlags", Variant::makeUInt32(m_timingFlags)).asUInt32();
    return MoeEntity::loadProperties(bag);
}

// MA 0x002139d0 MoeEntityModifier::GetTarget
MoeEntity* MoeEntityModifier::target() const {
    return m_library->findByUid(m_target, true);
}

// MA 0x002139f0 MoeEntityModifier::SetTarget
void MoeEntityModifier::setTarget(const MoeEntity* entity) {
    if (!entity) {
        m_target = 0;
        return;
    }
    m_target = entity->uid();
}

// --- MoeEntitySubModifier ----------------------------------------------------------

// MA 0x00214590 MoeEntitySubModifier::MoeEntitySubModifier
MoeEntitySubModifier::MoeEntitySubModifier() {
    m_flags |= moe_flag::Flag100;
}

// MA 0x002146a0 MoeEntitySubModifier::Create
std::unique_ptr<MoeEntity> MoeEntitySubModifier::create() {
    return std::make_unique<MoeEntitySubModifier>();
}

// MA 0x00214630 MoeEntitySubModifier::~MoeEntitySubModifier
MoeEntitySubModifier::~MoeEntitySubModifier() = default;

// MA 0x00214180 MoeEntitySubModifier::GetDisplayName
const char* MoeEntitySubModifier::typeName() const {
    return "Sub-object Modifier";
}

// MA 0x002142e0 MoeEntitySubModifier::Tick (and its copy MA 0x00122570).
// IsActiveNow's answer is dropped.
void MoeEntitySubModifier::update(std::uint32_t dtMs) {
    if (shouldRun())
        isActiveNow();
    MoeEntityModifier::update(dtMs); // MA 0x00127c00 (no-op)
}

// MA 0x002148a0 MoeEntitySubModifier::CopyFrom. OpenMA: the fields are taken
// from a sub-modifier only (the original reads them whatever src is).
void MoeEntitySubModifier::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MoeEntitySubModifier"))) {
        const auto& m = static_cast<const MoeEntitySubModifier&>(src);
        if (&m != this)
            m_subObjectName = m.m_subObjectName;
        m_minDamagePercent = m.m_minDamagePercent;
        m_maxDamagePercent = m.m_maxDamagePercent;
        m_respondState = m.m_respondState;
        m_warningLevel = m.m_warningLevel;
        m_nameHash = m.m_nameHash;
    }
    MoeEntityModifier::copyFrom(src, keepIdentity);
}

// MA 0x00214160 MoeEntitySubModifier::GetClassInfo
const moe::ClassInfo* MoeEntitySubModifier::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeEntitySubModifier");
    return info;
}

// MA 0x00214310 MoeEntitySubModifier::Update
bool MoeEntitySubModifier::isActiveNow() {
    return computeActiveNow();
}

// MA 0x00214430 MoeEntitySubModifier::Activate
void MoeEntitySubModifier::activateRespond() {
    m_activated = true;
}

// MA 0x00214440 MoeEntitySubModifier::Deactivate
void MoeEntitySubModifier::deactivateRespond() {
    m_activated = false;
}

// MA 0x00011690
bool MoeEntitySubModifier::isDone() {
    return true;
}

// MA 0x00121020 MoeEntitySubModifier::GetNameHash
std::uint32_t MoeEntitySubModifier::nameHash() const {
    return m_nameHash;
}

// MA 0x00214930 MoeEntitySubModifier::SaveProperties
bool MoeEntitySubModifier::saveProperties(moe::PropertyBag& bag) {
    bag.set("SubObjectName", Variant::makeString(m_subObjectName));
    bag.set("MinDamagePercent", Variant::makeInt32(m_minDamagePercent));
    bag.set("MaxDamagePercent", Variant::makeInt32(m_maxDamagePercent));
    bag.set("RespondState", Variant::makeInt32(m_respondState));
    return MoeEntityModifier::saveProperties(bag);
}

// MA 0x00214bb0 MoeEntitySubModifier::LoadProperties. The name is taken up to
// its first NUL (the original copies AsString's characters with strlen).
bool MoeEntitySubModifier::loadProperties(const moe::PropertyBag& bag) {
    const std::string name = bag.get("SubObjectName", Variant::makeString(m_subObjectName)).asString();
    m_subObjectName = name.substr(0, name.find('\0'));
    m_minDamagePercent = bag.get("MinDamagePercent", Variant::makeInt32(m_minDamagePercent)).asInt32();
    m_maxDamagePercent = bag.get("MaxDamagePercent", Variant::makeInt32(m_maxDamagePercent)).asInt32();
    m_respondState = bag.get("RespondState", Variant::makeInt32(m_respondState)).asInt32();
    m_nameHash = crc32::hashStringNoCase(m_subObjectName, crc32::kSeed);
    return MoeEntityModifier::loadProperties(bag);
}

// MA 0x00214510, with the callback MA 0x002143b0
int MoeEntitySubModifier::countRespond(MoeEntity& root, std::int32_t state) {
    g_respondCount = 0;
    g_respondRoot = &root;
    traversePreOrder(
        root,
        [state](MoeEntity& e) {
            if (respondingSubModifier(e, state))
                ++g_respondCount;
            return true;
        },
        &respondDescendFilter);
    return g_respondCount;
}

// MA 0x00214540, with the callback MA 0x00214320
void MoeEntitySubModifier::activateRespondTree(MoeEntity& root, std::int32_t state) {
    g_respondRoot = &root;
    traversePreOrder(
        root,
        [state](MoeEntity& e) {
            if (MoeEntitySubModifier* m = respondingSubModifier(e, state))
                m->activateRespond();
            return true;
        },
        &respondDescendFilter);
}

// MA 0x00214560, with the callback MA 0x00214360
int MoeEntitySubModifier::countRespondDone(MoeEntity& root, std::int32_t state) {
    g_respondCount = 0;
    g_respondRoot = &root;
    traversePreOrder(
        root,
        [state](MoeEntity& e) {
            if (MoeEntitySubModifier* m = respondingSubModifier(e, state)) {
                if (m->isDone())
                    ++g_respondCount;
            }
            return true;
        },
        &respondDescendFilter);
    return g_respondCount;
}

} // namespace ma::engine
