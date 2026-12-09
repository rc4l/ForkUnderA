// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's line specials 2048-2056 and 2082-2086, the engine side.

#ifndef ZX_ID24SPECIALS_H
#define ZX_ID24SPECIALS_H

struct line_t;

namespace zx { namespace id24specials {

// [Doruk-Aksoy] Static_Init's Init_ID24FlatTransform: offsets and turns the textures of the sectors tagged args[0] as args[2] names.
void ApplyFlatTransform(line_t *line);

} }

#endif
