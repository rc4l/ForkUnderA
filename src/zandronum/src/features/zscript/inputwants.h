// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What script event handlers ask of the input system, declared alone so every platform's input code, Objective-C++ included, can ask.
#pragma once

namespace zs {

// [rc4l] Whether a handler is a UI processor, which takes keys and the mouse as GUI events, as UZDoom's CheckUiProcessors.
bool WantsGuiCapture();

// [rc4l] Whether a UI processor requires the mouse, which then shows the system pointer, as UZDoom's CheckRequireMouse.
bool WantsNativeMouse();

} // namespace zs
