#pragma once

// Unit G17's calls into original functions not ported yet
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The owner replaces the callers with the real call and
// deletes the stub; search for "MA_PENDING(0x<address>".

#include "moe/Variant.h"

namespace ma::fmt {
struct PicImage;
}

namespace ma::game::g17_pending {

// --- fmt: missing from the PIC port (docs/parity/fmt.md) ---------------------------------------
// MA 0x001fd710 (unnamed; mgBitmap's SaveToVariant): the variant made a blob
// holding the bitmap written as a PIC chunk file (MA 0x001fc720, the writer
// beside MA 0x001fb980 mgBitmap::WriteMGP, which fmt does not port). Only the
// SaveProperties slots call it (the editor's level save). Neutral: an empty
// blob.
moe::Variant mgBitmap_saveToVariant(const fmt::PicImage& bitmap);

} // namespace ma::game::g17_pending
