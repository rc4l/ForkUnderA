// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/renderfeatures.h"

#include "c_cvars.h"
#include "c_dispatch.h"
#include "doomtype.h"
#include "dobject.h"
#include "info.h"
#include "features/decorate-uzdoom/computation/decorateprops_compute.h"

EXTERN_CVAR(Bool, r_drawvoxels)
// [Doruk-Aksoy] uzdoom@b6c15b997a: draws every actor whatever it requires of the renderer, a debug switch.
CVAR(Bool, r_debug_disable_vis_filter, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace decorateuzdoom {

uint32_t RendererCaps()
{
	return ComputeRendererCaps(r_drawvoxels);
}

bool RenderFeatureHides(const PClass *type)
{
	const FActorInfo *const info = type != NULL ? type->ActorInfo : NULL;
	if (info == NULL || (info->RenderRequired == 0 && info->RenderHidden == 0)) return false;
	return ComputeRenderFeatureHidden(info->RenderRequired, info->RenderHidden, RendererCaps(), r_debug_disable_vis_filter);
}

}} // namespace zx::decorateuzdoom

// [Doruk-Aksoy] uzdoom@1bfc2faa49: lists the running renderer's features, as UZDoom's r_showcaps does.
CCMD(r_showcaps)
{
	const uint32_t caps = zx::decorateuzdoom::RendererCaps();
	Printf("Renderer capabilities:\n");
	for (int i = 0; i < zx::decorateuzdoom::kRenderFeatureCount; i++)
		Printf("%s: %s\n", zx::decorateuzdoom::kRenderFeatureNames[i], (caps & (1u << i)) ? "Yes" : "No");
}
