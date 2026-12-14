// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's progress and setup lines (pipelines made ahead, what a map baked, the swapchain it got), printed only with fua_dg_verbose, so a public build's console carries its failures alone.

#ifndef ZX_DGREPORT_H
#define ZX_DGREPORT_H

#include "doomtype.h"   // [Doruk-Aksoy] GCCPRINTF

namespace zx { namespace hwrender {

// [Doruk-Aksoy] Printf when fua_dg_verbose is on (a dev-mode tool of diagnostics builds), nothing otherwise.
void DgReport(const char *format, ...) GCCPRINTF(1,2);

}} // namespace zx::hwrender

#endif // ZX_DGREPORT_H
