// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Keeps the startup window answering and saying what it does while a long step runs (README.md).

#ifndef ZX_STARTUP_H
#define ZX_STARTUP_H

namespace zx { namespace startup {

// [Doruk-Aksoy] The startup window is up from Begin to End; a beat outside them, such as a restart's, does nothing.
void Begin();
void End();

// [Doruk-Aksoy] Called from the main thread for each item of a long step, `total` 0 when it is not known.
void Beat(const char *work, unsigned done, unsigned total = 0);

}} // namespace zx::startup

#endif // ZX_STARTUP_H
