#include "game/world/terrain/G17Pending.h"

#include "core/Pending.h"

namespace ma::game::g17_pending {

// --- fmt -----------------------------------------------------------------------------------------

moe::Variant mgBitmap_saveToVariant(const fmt::PicImage& /*bitmap*/) {
    MA_PENDING(0x001fd710, "mgBitmap::SaveToVariant (fmt)");
    return moe::Variant::makeBlob({});
}

} // namespace ma::game::g17_pending
