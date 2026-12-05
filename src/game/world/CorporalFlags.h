#pragma once

// MA 0x000cec00 (unnamed; OpenMA: MACorporal::SetFlag12): a MACorporal
// method the compiler emitted among the Game's code. It sets bit 12 of the
// corporal's flag word (+0x9c) to `on` (the visual-sync opt-out
// MAGameState::ShouldSyncVisual tests); MAModSubObjectMoeEFX::Update (G23)
// and MAPowerupDrop::SpawnPowerups (G21) call it. The flag word is unit
// G04's: when MACorporal lands this becomes its member.

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

void setCorporalFlag12(engine::MoeEntity* corporal, bool on);

} // namespace ma::game
