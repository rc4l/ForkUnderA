// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which of Diligent's own messages the console shows.

#ifndef ZX_DILIGENTMESSAGE_COMPUTE_H
#define ZX_DILIGENTMESSAGE_COMPUTE_H

namespace zx { namespace hwrender {

enum class DiligentMessage { Info, Warning, Error };

// [Doruk-Aksoy] Errors always show, warnings when asked for or when the validation layer reports through them, and the rest only when verbose.
bool ComputeDiligentMessageShown(DiligentMessage kind, bool verbose, bool warnings, bool validation);

// [Doruk-Aksoy] The word a message is printed under, which fuactl reads a run's validation messages by.
const char *ComputeDiligentMessageTag(DiligentMessage kind);

}} // namespace zx::hwrender

#endif // ZX_DILIGENTMESSAGE_COMPUTE_H
