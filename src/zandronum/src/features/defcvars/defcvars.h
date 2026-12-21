// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DEFCVARS lumps: an IWAD or engine file's own defaults for archived cvars.

#ifndef ZX_DEFCVARS_H
#define ZX_DEFCVARS_H

// [Doruk-Aksoy] Reads every DEFCVARS lump in the engine and IWAD files; D_DoomMain calls it once the files are loaded, as UZDoom does.
void D_GrabCVarDefaults();

#endif // ZX_DEFCVARS_H
