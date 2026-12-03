// [Doruk-Aksoy] fua_SetHudHidden's rules: which of the engine's own HUD parts a call hides, see ../README.md.
#pragma once

namespace zx { namespace hudhidden {

// [Doruk-Aksoy] The ACS function's number, and the parts a script names, FUA_HUD_* in fua.acs and zt-bcc's zcommon.bcs.
enum : int { kSetHudHidden = 24080 };
enum : int { kCoopInfo = 1, kTargetName = 2, kAllParts = kCoopInfo | kTargetName };

// [Doruk-Aksoy] The parts left hidden after a call naming `parts`: the known ones, and none on a machine without a HUD.
int ComputeHiddenParts(int parts, bool hasHud);

// [Doruk-Aksoy] Whether `part` is among the hidden ones.
bool ComputePartHidden(int hidden, int part);

}} // namespace zx::hudhidden
