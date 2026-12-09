// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's finale lumps (UMAPINFO endfinale) as intermissions: an art screen, the bunny scroller or a cast call.
#ifndef ZX_ID24_FINALE_H
#define ZX_ID24_FINALE_H

#include "name.h"
#include "zstring.h"

namespace zx { namespace id24finale {

// [Doruk-Aksoy] Reads a finale lump and registers it as the intermission @XFinale_<lump>, NAME_None with why in error when it cannot.
FName RegisterFinale(const char *lumpName, bool &doNextMap, FString &error);

}} // namespace zx::id24finale

#endif // ZX_ID24_FINALE_H
