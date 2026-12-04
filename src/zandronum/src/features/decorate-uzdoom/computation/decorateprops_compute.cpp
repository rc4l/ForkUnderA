// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/decorateprops_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeDecorateGroupStored(GroupKind kind, int value, int *stored)
{
	if (value < (kind == kProjectileGroup ? -1 : 0))
		return false;
	*stored = value;
	return true;
}

int ComputeRespawnTics(int skillRespawnTics, int minRespawnTics, int ticRate)
{
	if (minRespawnTics > 0)
		return minRespawnTics;
	if (minRespawnTics < 0)
		return -minRespawnTics * ticRate;
	return skillRespawnTics;
}

int ComputeSelfDamage(int damage, double selfDamageFactor, bool telefrag)
{
	return telefrag ? damage : static_cast<int>(damage * selfDamageFactor);
}

bool ComputeDistanceCheckHides(double dx, double dy, double dz, int check)
{
	if (check < 0) return false;
	const double far = static_cast<double>(check);
	return dx * dx + dy * dy + dz * dz >= far * far;
}

const char *const kRenderFeatureNames[kRenderFeatureCount] = { "Flat Sprites", "3D Models", "Sloped 3D floors", "Full Freelook", "Roll Sprites",
	"Unclipped Sprites", "Material Shaders", "Post-processing Shaders", "Brightmaps", "Custom COLORMAP lumps", "Uses Polygon rendering", "Truecolor Enabled", "Voxels" };

uint32_t ComputeRendererCaps(bool drawVoxels)
{
	const uint32_t hardware = kRffFlatSprites | kRffModels | kRffSlope3DFloors | kRffTiltPitch | kRffRollSprites | kRffPolygonal | kRffMatShader |
		kRffPostShader | kRffBrightmap | kRffTrueColor;
	return hardware | (drawVoxels ? kRffVoxels : 0u);
}

bool ComputeRenderFeatureHidden(uint32_t required, uint32_t hidden, uint32_t caps, bool filterOff)
{
	return (!filterOff && (required & ~caps) != 0) || (hidden & caps) != 0;
}

}} // namespace zx::decorateuzdoom
