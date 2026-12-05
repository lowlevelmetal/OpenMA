#include "engine/core/GameTimer.h"

namespace ma::engine {

Timer& gameTimer() {
    static Timer timer;
    return timer;
}

} // namespace ma::engine
