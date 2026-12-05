#include "engine/scene/Subject.h"

#include <iterator>

namespace ma::engine {

// MA 0x00035d90 (Subject slot 1)
bool Subject::attachObserver(SceneObserver* observer) {
    m_observers.push_back(observer);
    return true;
}

// MA 0x002031c0 Subject::Detach
bool Subject::detachObserver(SceneObserver* observer) {
    m_observers.remove(observer);
    return true;
}

// MA 0x00203110 Subject::NotifyAll
bool Subject::notifyObservers(std::int32_t event) {
    for (auto it = m_observers.begin(); it != m_observers.end();) {
        SceneObserver* observer = *it;
        it = std::next(it);
        observer->notify(this, event);
    }
    return true;
}

} // namespace ma::engine
