#include "engine/fx/Controller.h"

#include "core/Random.h"
#include "core/Scalar.h"
#include "engine/core/Memory.h"

#include <bit>
#include <new>

namespace ma::engine::mgfx {

namespace {

// The "mgFX\Controller" heap, MA 0x00525458.
mem::Heap* g_controllerHeap = nullptr;

// The constants as stored in the executable.
inline constexpr float kSineTwoPi = std::bit_cast<float>(0x40c90fd0u);   // 6.28318f, MA 0x31fe34
inline constexpr float kTenth = std::bit_cast<float>(0x3dcccccdu);       // 0.1f, MA 0x2e8678
inline constexpr float kMinDuration = std::bit_cast<float>(0x358637bdu); // 1e-6f, MA 0x2ea0d0
inline constexpr float kNoDuration = std::bit_cast<float>(0x7e967699u);  // 1e38f (stored as an immediate)
inline constexpr float kExpRate = -7.0f;                                 // MA 0x31fe74
inline constexpr float kExpBias = std::bit_cast<float>(0x40138ef3u);     // 2.3056f, MA 0x31fe70
inline constexpr float kExpTop = 10.0f;                                  // MA 0x2e8548
inline constexpr float kHalf = 0.5f;                                     // MA 0x2e9e64

// The jitter the exponential fade adds to an end (SetParam 3 and 4): rand()
// scaled to [0, 1], times the width, less half the width.
X87 jitter(float width) {
    const int r = crtRand().next();
    return static_cast<X87>(r) * kRandScale * width - static_cast<X87>(width) * kHalf;
}

} // namespace

// The heap's creation is inlined in MA 0x0020df60
// mgFX::StdCtrlModule::CreateController.
void* Controller::operator new(std::size_t size) {
    mem::createHeapOnce(g_controllerHeap, 0x7fffffff, "mgFX\\Controller", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void Controller::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x002123c0 mgFX::Controller::QueryInterface
std::int32_t Controller::queryInterface(const std::uint32_t* id, void** out) {
    if (*id == iid::kUnknown || *id == iid::kController || *id == iid::kParameters)
        *out = this;
    else
        *out = nullptr;
    return 0;
}

// MA 0x00212400 mgFX::Controller::Destroy
void Controller::destroy() {
    delete this;
}

// --- SineWaveController ------------------------------------------------------------------

// MA 0x00212470 mgFX::SineWaveController::GetParam
std::int32_t SineWaveController::getParameter(std::uint32_t id, float* out) {
    switch (id) {
    case 0:
        *out = m_amplitude;
        break;
    case 1:
        *out = m_frequency;
        break;
    case 2:
        *out = m_phase;
        break;
    case 3:
        *out = m_noise;
        break;
    default:
        break;
    }
    return 0;
}

// MA 0x002124d0 mgFX::SineWaveController::SetParam
std::int32_t SineWaveController::setParameter(std::uint32_t id, const float* value) {
    switch (id) {
    case 0:
        m_amplitude = *value;
        break;
    case 1:
        m_frequency = *value;
        break;
    case 2:
        m_phase = *value;
        break;
    case 3:
        m_noise = *value;
        break;
    default:
        break;
    }
    return 0;
}

// MA 0x00212530 mgFX::SineWaveController::Evaluate
X87 SineWaveController::evaluate(float t) {
    const int r = crtRand().next();
    const float noise = static_cast<float>(static_cast<X87>(r) * kRandScale * m_noise);
    const float x = static_cast<float>(static_cast<X87>(t) * m_frequency * kSineTwoPi + m_phase);
    return math::sin(x) * m_amplitude + noise;
}

// --- LinearFadeController ----------------------------------------------------------------

// MA 0x00212610 mgFX::LinearFadeController::GetParam
std::int32_t LinearFadeController::getParameter(std::uint32_t id, float* out) {
    switch (id) {
    case 0:
        *out = m_v0;
        break;
    case 1:
        *out = m_v1;
        break;
    case 2:
        *out = m_t0;
        break;
    case 3:
        *out = m_t1;
        break;
    default:
        break;
    }
    return 0;
}

// MA 0x00212670 mgFX::LinearFadeController::SetParam
std::int32_t LinearFadeController::setParameter(std::uint32_t id, const float* value) {
    switch (id) {
    case 0:
        m_v0 = *value;
        break;
    case 1:
        m_v1 = *value;
        break;
    case 2: {
        const float t0 = *value;
        m_t0 = t0;
        m_inv = static_cast<float>(1.0 / (static_cast<X87>(m_t1) - t0));
        break;
    }
    case 3: {
        const float t1 = *value;
        m_t1 = t1;
        m_inv = static_cast<float>(1.0 / (static_cast<X87>(t1) - m_t0));
        break;
    }
    default:
        break;
    }
    return 0;
}

// MA 0x002126f0 mgFX::LinearFadeController::Evaluate
X87 LinearFadeController::evaluate(float t) {
    if (t > m_t1)
        return m_v1;
    if (t < m_t0)
        return m_v1;
    return (static_cast<X87>(t) - m_t0) * m_inv * (static_cast<X87>(m_v1) - m_v0) + m_v0;
}

// --- ExpFadeController -------------------------------------------------------------------

// MA 0x002128e0 mgFX::ExpFadeController::ExpFadeController
ExpFadeController::ExpFadeController() {
    m_invDuration = kNoDuration;
    // The two ends "jittered" by a width of 0: rand() * k * 0.0f, with no
    // half-width term (the compiler folded it), so the values stay 1.
    const X87 v0 = static_cast<X87>(crtRand().next()) * kRandScale * 0.0f + m_v0;
    m_v0 = static_cast<float>(v0);
    m_scale = static_cast<float>((static_cast<X87>(m_v1) - v0) * kTenth);
    const X87 v1 = static_cast<X87>(crtRand().next()) * kRandScale * 0.0f + m_v1;
    m_v1 = static_cast<float>(v1);
    m_scale = static_cast<float>((v1 - m_v0) * kTenth);
}

// MA 0x00212760 mgFX::ExpFadeController::GetParam
std::int32_t ExpFadeController::getParameter(std::uint32_t id, float* out) {
    if (id == 0)
        *out = m_v0;
    else if (id == 1)
        *out = m_v1;
    else if (id == 2)
        *out = m_duration;
    return 0;
}

// MA 0x002127a0 mgFX::ExpFadeController::SetParam. The new end stays
// unrounded in the scale's difference.
std::int32_t ExpFadeController::setParameter(std::uint32_t id, const float* value) {
    switch (id) {
    case 0:
    case 3: {
        const X87 v0 = id == 0 ? static_cast<X87>(*value) : jitter(*value) + m_v0;
        m_v0 = static_cast<float>(v0);
        m_scale = static_cast<float>((static_cast<X87>(m_v1) - v0) * kTenth);
        break;
    }
    case 1:
    case 4: {
        const X87 v1 = id == 1 ? static_cast<X87>(*value) : jitter(*value) + m_v1;
        m_v1 = static_cast<float>(v1);
        m_scale = static_cast<float>((v1 - m_v0) * kTenth);
        break;
    }
    case 2: {
        const float duration = *value;
        m_duration = duration;
        if (duration < kMinDuration)
            m_invDuration = kNoDuration;
        else
            m_invDuration = static_cast<float>(1.0 / static_cast<X87>(duration));
        break;
    }
    default:
        break;
    }
    return 0;
}

// MA 0x00212890 mgFX::ExpFadeController::Evaluate
X87 ExpFadeController::evaluate(float t) {
    if (t > m_duration)
        return m_v1;
    const float x = static_cast<float>(static_cast<X87>(t) * m_invDuration * kExpRate + kExpBias);
    const X87 e = math::fastExpSSE(x);
    return (kExpTop - e) * m_scale + m_v0;
}

} // namespace ma::engine::mgfx
