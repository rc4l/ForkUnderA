// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [Doruk-Aksoy] Whether a frame with nothing of its own to draw keeps the last picture.

#ifndef ZX_OVERLAYPICTURE_COMPUTE_H
#define ZX_OVERLAYPICTURE_COMPUTE_H

namespace zx { namespace frame {

// [rc4l] Whether a 2D-only frame with nothing recorded keeps the last picture instead of clearing to black: only an offscreen target painted since it was made has one to keep.
bool ComputeOverlayKeepsPicture(bool offscreen, bool painted, int quads2D);

}} // namespace zx::frame

#endif // ZX_OVERLAYPICTURE_COMPUTE_H
