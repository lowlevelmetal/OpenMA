#include "game/mission/actions/MAActionNationWin.h"

#include "game/entity/MAEntity.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "moe/PropertyBag.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {
std::int32_t g_winningNation = 0; // 0x388b18
} // namespace

// MA 0x001046b0 (unnamed; the constructor)
MAActionNationWin::MAActionNationWin() {
    markAsSubclass();
}

// MA 0x001047d0 MAActionNationWin::Create
std::unique_ptr<MoeEntity> MAActionNationWin::create() {
    return std::make_unique<MAActionNationWin>();
}

// MA 0x001046e0 (scalar deleting), MA 0x001044a0 (the destructor)
MAActionNationWin::~MAActionNationWin() = default;

// MA 0x00104510
const char* MAActionNationWin::typeName() const {
    return "Action - Nation Win";
}

// MA 0x001044d0 MAActionNationWin::CopyFrom. OpenMA: the fields are taken
// from an MAActionNationWin only (the original asks, ignores the answer and
// reads src's +0x74 and +0x78 whatever src is).
void MAActionNationWin::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionNationWin"))) {
        const auto& s = static_cast<const MAActionNationWin&>(src);
        m_nation = s.m_nation;
        m_useTriggerNation = s.m_useTriggerNation;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00104490 MAActionNationWin::GetClassInfo
const moe::ClassInfo* MAActionNationWin::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionNationWin");
    return info;
}

// MA 0x00104640 MAActionNationWin::Execute
void MAActionNationWin::perform(MoeEntity* source) {
    if (!m_useTriggerNation || source == nullptr || !source->isKindOf(action_ids::MATrigger())) {
        g_winningNation = m_nation;
        return;
    }
    MoeEntity* triggering = static_cast<MATrigger*>(source)->triggeringEntity(); // MA 0x00175980
    if (triggering == nullptr || !triggering->isKindOf(action_ids::MAEntity()))
        return;
    // OpenMA: a stand-in of an MAEntity subclass is no MAEntity here.
    if (const MAEntity* entity = asMAEntity(triggering))
        g_winningNation = entity->nation();
}

// MA 0x001048a0 MAActionNationWin::SaveProperties
bool MAActionNationWin::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nWinNation", Variant::makeInt32(m_nation));
    bag.set("m_bUseTriggerNation", Variant::makeInt32(m_useTriggerNation ? 1 : 0));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00104a20 MAActionNationWin::LoadProperties
bool MAActionNationWin::loadProperties(const moe::PropertyBag& bag) {
    m_nation = bag.get("m_nWinNation", Variant::makeInt32(m_nation)).asInt32();
    m_useTriggerNation =
        bag.get("m_bUseTriggerNation", Variant::makeInt32(m_useTriggerNation ? 1 : 0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

std::int32_t MAActionNationWin::winningNation() {
    return g_winningNation;
}

void MAActionNationWin::setWinningNation(std::int32_t nation) {
    g_winningNation = nation;
}

} // namespace ma::game
