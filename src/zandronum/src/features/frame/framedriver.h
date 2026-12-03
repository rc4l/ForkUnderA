// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's renderer: the level half once, each frame set up once, then the backend renderer's view.

#ifndef ZX_FRAMEDRIVER_H
#define ZX_FRAMEDRIVER_H

struct FRenderer;   // [rc4l] a struct, as r_renderer.h defines it, or MSVC links a different name

namespace zx { namespace frame {

// [Doruk-Aksoy] The driver over `renderer`, which it owns.
FRenderer *CreateFrameDriver(FRenderer *renderer);

// [rc4l] The renderer the backend draws the world with (backendrenderer.cpp).
FRenderer *CreateBackendRenderer();

// [rc4l] The renderer a launch draws with, which every platform's I_CreateRenderer asks for: the backend's under the frame driver.
FRenderer *CreateLaunchRenderer();

}} // namespace zx::frame

#endif // ZX_FRAMEDRIVER_H
