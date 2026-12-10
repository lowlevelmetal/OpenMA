#pragma once

// One animation of an animation node (0x40 bytes, no vtable; constructor MA
// 0x00058c00; local/re/maps/scene.md 7, render.md 8.3): the settings of an
// [animationN] section of a .node file, the animation resource, and while it
// plays the Granny control that drives the node's model instance (ma::model
// replaces the runtime). Its handle in the node is its index plus one.
//
// The control's clock is the game clock (Timer 0x00364610, seconds) as a
// float. A primary animation replaces the one playing; a non-primary one is
// played over it for its loops and completes on its own. A reversed
// animation plays at minus its speed.

#include "core/X87.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace ma::fmt {
class IniFile;
}
namespace ma::model {
class Control;
class ModelInstance;
} // namespace ma::model

namespace ma::engine {

class AnimationMgr;
class GrannyAnimationResource;

class AnimControl {
public:
    // The defaults (MA 0x00058c00: 0xbf800000, 0x3e4ccccd).
    static constexpr float kNoSynchPoint = -1.0f;
    static constexpr float kDefaultBlend = 0.2f;

    // MA 0x00058c00 (named maybe__STL__template_fn_58c00; no unit's list has
    // it): the handle, no name, one loop count of 0, not primary, no synch
    // point, speed and weight 1, not reversed, blends of 0.2 s, no animation.
    explicit AnimControl(std::int32_t id);
    // MA 0x00058e90: a copy (the string made, then MA 0x00058cb0).
    AnimControl(const AnimControl& other);
    // OpenMA: a move keeps the control (a vector growing moves its
    // elements); the original never grows the vector while one plays.
    AnimControl(AnimControl&& other) noexcept;
    // MA 0x00058ee0 (a self-assignment check), MA 0x00058cb0: every setting,
    // the flags and the animation (AddRef'd); not the control.
    AnimControl& operator=(const AnimControl& other);
    // MA 0x00058c50: the animation released when it was loaded. (The control
    // is not freed by the original; OpenMA frees it with the member.)
    ~AnimControl();

    // MA 0x00058820 AnimControl::SetWeight: kept, and the control's
    // (GrannySetControlWeight) while playing. Returns true.
    bool setWeight(float weight);
    // MA 0x00058850 AnimControl::SetSpeed: kept, and the control's (negated
    // when reversed) while playing. Returns true.
    bool setSpeed(float speed);
    // MA 0x00058890: whether it still plays; a complete control is freed
    // (GrannyFreeControl) first.
    bool updatePlaying();
    // MA 0x000588d0 AnimControl::GetProgress: the local clock over the
    // duration (from the end when reversed, the clock rounded to float);
    // 0 when not playing or at or past the end (a NaN divides). Unrounded.
    X87 progress() const;
    // MA 0x00058930: reads the control's duration (MA 0x00071b10) and keeps
    // nothing: no effect.
    void reset() const;
    // MA 0x00058940: playing, and for a single loop not yet at its end (a
    // NaN clock counts as running).
    bool running() const;
    // MA 0x00058990 AnimControl::Play: on the model instance at the game
    // clock (GrannyPlayControlledAnimation); false when a non-primary
    // animation is playing already (a primary one restarts) or no control is
    // made. Eased in over the blend-in time when it is positive; a loop count
    // of -1 loops forever, otherwise `loopCount` loops (and a non-primary
    // animation completes after them).
    bool play(model::ModelInstance* instance, float weight, float speed, std::int32_t loopCount);
    // MA 0x00058ab0 AnimControl::Stop: completes the control at the end of
    // an ease-out (when `ease` and the blend-out time is positive) or at the
    // game clock; freed at once when that is reached. False when not playing.
    bool stop(bool ease);
    // MA 0x00058b30: -1 (none) or a progress in [0, 1]; false otherwise.
    bool setSynchPoint(float point);
    // MA 0x00058b80: the `animation` key's file through the manager
    // (GetAnimation); loaded when found.
    bool loadAnimation(fmt::IniFile& ini, AnimationMgr* manager, float version);
    // MA 0x00058d30: `name`, `loop_count`, `primary` ("true" or "false") and
    // `synch_point` required; `blend_in_duration`, `blend_out_duration` and
    // `reversed` optional.
    bool loadSettings(fmt::IniFile& ini);
    // MA 0x00058f00: the settings, then the animation.
    bool load(fmt::IniFile& ini, AnimationMgr* manager, float version);

    // OpenMA: the animation a test or a tool gives it (what loadAnimation
    // takes from the resource cache), with a new reference.
    void setAnimation(GrannyAnimationResource* animation);

    std::int32_t id() const { return m_id; }
    const std::string& name() const { return m_name; }
    std::int32_t loopCount() const { return m_loopCount; }
    bool primary() const { return m_primary; }
    float synchPoint() const { return m_synchPoint; }
    float speed() const { return m_speed; }
    float weight() const { return m_weight; }
    bool reversed() const { return m_reversed; }
    float blendIn() const { return m_blendIn; }
    float blendOut() const { return m_blendOut; }
    bool loaded() const { return m_loaded; }
    bool playing() const { return m_playing; }
    GrannyAnimationResource* animation() const { return m_animation; }
    model::Control* control() const { return m_control.get(); }
    float unknown1c() const { return m_unknown1c; }

private:
    // GrannyFreeControl (MA 0x00071a60).
    void freeControl();

    std::int32_t m_id = 0;                          // +0x00
    std::string m_name;                             // +0x04
    std::int32_t m_loopCount = 0;                   // +0x10
    bool m_primary = false;                         // +0x14
    float m_synchPoint = kNoSynchPoint;             // +0x18
    float m_unknown1c = 0.0f;                       // +0x1c (copied, never read)
    float m_speed = 1.0f;                           // +0x20
    float m_weight = 1.0f;                          // +0x24
    bool m_reversed = false;                        // +0x28
    float m_blendIn = kDefaultBlend;                // +0x2c
    float m_blendOut = kDefaultBlend;               // +0x30
    bool m_loaded = false;                          // +0x34
    bool m_playing = false;                         // +0x35
    GrannyAnimationResource* m_animation = nullptr; // +0x38
    std::unique_ptr<model::Control> m_control;      // +0x3c
};

} // namespace ma::engine
