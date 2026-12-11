// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's SBARDEF status bars: the lump read at startup and the status bar that draws it.
#ifndef ZX_SBARDEF_H
#define ZX_SBARDEF_H

class DBaseStatusBar;

namespace zx { namespace id24sbardef {

// [Doruk-Aksoy] Reads the last SBARDEF lump, printing why when the spec refuses it.
void Load();

// [Doruk-Aksoy] A status bar drawing SBARDEF for Doom when one loaded and no SBARINFO lump comes after it, else NULL.
DBaseStatusBar *CreateStatusBar();

}} // namespace zx::id24sbardef

#endif // ZX_SBARDEF_H
