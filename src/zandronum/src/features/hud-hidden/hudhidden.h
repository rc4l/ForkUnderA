// [Doruk-Aksoy] fua_SetHudHidden (24080): a script hides the engine's own HUD parts on its machine until it shows them again or the level changes, see README.md.
#pragma once

#include "features/hud-hidden/computation/hudhidden_compute.h"

namespace zx { namespace hudhidden {

// [Doruk-Aksoy] Hides `parts` (and shows the rest) on this machine; the parts hidden before.
int SetHidden(int parts);

// [Doruk-Aksoy] Whether a script has `part` hidden on this machine.
bool Hides(int part);

// [Doruk-Aksoy] Shows every part again, at each level's setup.
void Reset();

}} // namespace zx::hudhidden
