// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_SPRITELOOK_COMPUTE_H
#define ZX_SPRITELOOK_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] UZDoom's render flag bits these decisions read, renderflags then renderflags2.
enum SpriteLookFlags : uint32_t
{
	kRfMaskRotation = 0x00200000,
	kRfAbsMaskAngle = 0x00400000,
	kRfAbsMaskPitch = 0x00800000,
	kRfInterpolateAngles = 0x01000000,
	kRfDontInterpolate = 0x04000000,
	kRf2IsometricSprites = 0x0080,
	kRf2AngledRoll = 0x0800,
	kRf2InterpolateScale = 0x1000,
	kRf2InterpolateAlpha = 0x2000,
};

// [Doruk-Aksoy] Whether an actor keeps its pitch, scale and alpha at each tic's start, which only a flag interpolating them reads.
bool ComputeKeepsShownStart(uint32_t renderflags, uint32_t renderflags2);

// [Doruk-Aksoy] Whether an actor's sprite changes within a tic or with the view in ways the tic stream's shader cannot follow, so it is derived each frame.
bool ComputeLooksPerFrame(uint32_t renderflags, uint32_t renderflags2);

// [Doruk-Aksoy] UZDoom's deltaangle: the turn from one angle to another in degrees, held within -180..180 through its BAM rounding.
double ComputeUzDeltaAngle(double from, double to);

// [Doruk-Aksoy] An actor's VisibleAngles and VisiblePitch in degrees, as UZDoom keeps them.
struct VisibleRange
{
	float startAngle, endAngle, startPitch, endPitch;
};

// [Doruk-Aksoy] uzdoom@dfa4f38c8f: A_SetVisibleRotation's VRF_ flags, each keeping one bound as it is.
enum VisibleRotationFlags
{
	kVrfNoAngleStart = 1,
	kVrfNoAngleEnd = 2,
	kVrfNoPitchStart = 4,
	kVrfNoPitchEnd = 8,
};

// [Doruk-Aksoy] The range A_SetVisibleRotation leaves: each bound the wanted one unless its VRF_ flag keeps the current.
VisibleRange ComputeSetVisibleRange(const VisibleRange &current, const VisibleRange &wanted, int flags);

// [Doruk-Aksoy] Whether two ranges hold the same four bounds, so a set that changes nothing sends nothing.
bool ComputeSameVisibleRange(const VisibleRange &a, const VisibleRange &b);

// [Doruk-Aksoy] UZDoom's IsInsideVisibleAngles for a +MASKROTATION actor: whether the viewer, at (dx, dy, dz) from it, sees it within its ranges, taken from its own yaw and pitch unless +ABSMASKANGLE and +ABSMASKPITCH.
bool ComputeInsideVisibleAngles(const VisibleRange &range, double dx, double dy, double dz, double yawDeg, double pitchDeg, bool absAngle, bool absPitch);

// [Doruk-Aksoy] An angle (BAM) as a sprite shows it ticFrac (16.16) through its tic: turned the short way from where it was under +INTERPOLATEANGLES, else where it is.
uint32_t ComputeShownAngle(uint32_t prev, uint32_t cur, int32_t ticFrac, bool interpolate);

// [Doruk-Aksoy] A scale or alpha (16.16) as a sprite shows it ticFrac through its tic: blended from what it was under +INTERPOLATESCALE or +INTERPOLATEALPHA, else what it is.
int64_t ComputeShownFixed(int64_t prev, int64_t cur, int32_t ticFrac, bool interpolate);

// [Kaori-Chani] A sprite's shown pitch, scale and alpha (16.16 raws), the starts its tic kept, and
// what decides which it blends from.
struct ShownStartsIn
{
	uint32_t renderflags = 0, renderflags2 = 0;
	bool keptThisTic = false, isPlayer = false, ownAlpha = true;
	int64_t pitch = 0, scaleX = 0, scaleY = 0, alpha = 0;
	int64_t keptPitch = 0, keptScaleX = 0, keptScaleY = 0, keptAlpha = 0;
};

// [Kaori-Chani] Where a sprite's pitch, scale and alpha blend from this tic, as 16.16 raws.
struct ShownStarts
{
	int64_t pitch, scaleX, scaleY, alpha;
};

// [Kaori-Chani] Each value's kept start under its flag when kept this tic, else the value shown,
// never for a player's scale nor for an alpha that is not the actor's own.
ShownStarts ComputeShownStarts(const ShownStartsIn &in);

// [Doruk-Aksoy] uzdoom@7a1f36bfb0: the tic fraction an actor's position is drawn at, the tic's end under +DONTINTERPOLATE.
int32_t ComputePositionFrac(int32_t ticFrac, bool dontInterpolate);

// [Doruk-Aksoy] UZDoom's AActor::GetLightLevel: the sector's sprite light, its own LightLevel instead when set, or the two added under +ADDLIGHTLEVEL (uzdoom@3d14cec191).
int ComputeActorLightLevel(int spriteLight, int lightLevel, bool addLightLevel);

}} // namespace zx::decorateuzdoom

#endif // ZX_SPRITELOOK_COMPUTE_H
