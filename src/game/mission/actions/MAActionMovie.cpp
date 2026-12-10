#include "game/mission/actions/MAActionMovie.h"

#include "engine/moe/AppBase.h"
#include "moe/PropertyBag.h"
#include "game/mission/actions/MAAction.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {
std::string upToNul(const std::string& s) {
    return s.substr(0, s.find('\0'));
}
} // namespace

// MA 0x0016d950 MAActionMovie::MAActionMovie
MAActionMovie::MAActionMovie() {
    markAsSubclass();
}

// MA 0x0016da40 MAActionMovie::Create
std::unique_ptr<MoeEntity> MAActionMovie::create() {
    return std::make_unique<MAActionMovie>();
}

// MA 0x0016daf0 (scalar deleting), MA 0x0016d9d0 (the destructor)
MAActionMovie::~MAActionMovie() = default;

// MA 0x0016d840
const char* MAActionMovie::typeName() const {
    return "Action Movie";
}

// MA 0x0016db10 MAActionMovie::CopyFrom. OpenMA: from an MAActionMovie only
// (the original reads src's strings unchecked).
void MAActionMovie::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionMovie")) && &src != this) {
        const auto& s = static_cast<const MAActionMovie&>(src);
        m_movie = s.m_movie;
        m_target = s.m_target;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016d830 MAActionMovie::GetClassInfo
const moe::ClassInfo* MAActionMovie::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionMovie");
    return info;
}

// MA 0x0016d920 MAActionMovie::Execute
void MAActionMovie::perform(MoeEntity* /*source*/) {
    engine::AppBase* app = engine::AppBase::instance(); // 0x368618
    if (app == nullptr)
        return;
    app->handleMessage(1, reinterpret_cast<std::uintptr_t>(m_movie.c_str()),
                       reinterpret_cast<std::uintptr_t>(m_target.c_str()));
}

// MA 0x0016dc20 MAActionMovie::SaveProperties
bool MAActionMovie::saveProperties(moe::PropertyBag& bag) {
    bag.set("Movie", Variant::makeString(m_movie.c_str()));
    bag.set("Target", Variant::makeString(m_target.c_str()));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016dd50 MAActionMovie::LoadProperties
bool MAActionMovie::loadProperties(const moe::PropertyBag& bag) {
    m_movie = upToNul(bag.get("Movie", Variant::makeString(m_movie.c_str())).asString());
    m_target = upToNul(bag.get("Target", Variant::makeString(m_target.c_str())).asString());
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
