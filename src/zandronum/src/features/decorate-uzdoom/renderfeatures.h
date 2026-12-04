// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_RENDERFEATURES_H
#define ZX_RENDERFEATURES_H

#include <cstdint>

struct PClass;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The RFF_ features the running renderer has, as UZDoom's r_renderercaps for a hardware renderer.
uint32_t RendererCaps();

// [Doruk-Aksoy] Whether a class's RenderRequired or RenderHidden keeps the running renderer from drawing it.
bool RenderFeatureHides(const PClass *type);

}} // namespace zx::decorateuzdoom

#endif
