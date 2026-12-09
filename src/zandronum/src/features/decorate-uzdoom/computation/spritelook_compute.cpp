// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/spritelook_compute.h"

#include <cmath>
#include <cstdint>

#include "features/sprite-roll/computation/spriteroll_compute.h"

namespace zx { namespace decorateuzdoom {

static const double kPi = 3.14159265358979323846;

bool ComputeKeepsShownStart(uint32_t renderflags, uint32_t renderflags2)
{
	return (renderflags & kRfInterpolateAngles) != 0 || (renderflags2 & (kRf2InterpolateScale | kRf2InterpolateAlpha)) != 0;
}

bool ComputeLooksPerFrame(uint32_t renderflags, uint32_t renderflags2)
{
	return (renderflags & (kRfMaskRotation | kRfInterpolateAngles | kRfDontInterpolate)) != 0 ||
		(renderflags2 & (kRf2IsometricSprites | kRf2AngledRoll | kRf2InterpolateScale | kRf2InterpolateAlpha)) != 0;
}

double ComputeUzDeltaAngle(double from, double to)
{
	// [Doruk-Aksoy] TAngle::BAMs is RoundHalfEven's llrint cut to 32 bits, and Normalized180 reads it signed.
	const int32_t bam = static_cast<int32_t>(static_cast<uint32_t>(std::llrint((to - from) * (0x40000000 / 90.))));
	return (90. / 0x40000000) * bam;
}

VisibleRange ComputeSetVisibleRange(const VisibleRange &current, const VisibleRange &wanted, int flags)
{
	VisibleRange out = current;
	if (!(flags & kVrfNoAngleStart)) out.startAngle = wanted.startAngle;
	if (!(flags & kVrfNoAngleEnd)) out.endAngle = wanted.endAngle;
	if (!(flags & kVrfNoPitchStart)) out.startPitch = wanted.startPitch;
	if (!(flags & kVrfNoPitchEnd)) out.endPitch = wanted.endPitch;
	return out;
}

bool ComputeSameVisibleRange(const VisibleRange &a, const VisibleRange &b)
{
	return a.startAngle == b.startAngle && a.endAngle == b.endAngle && a.startPitch == b.startPitch && a.endPitch == b.endPitch;
}

bool ComputeInsideVisibleAngles(const VisibleRange &range, double dx, double dy, double dz, double yawDeg, double pitchDeg, bool absAngle, bool absPitch)
{
	double angleStart = range.startAngle, angleEnd = range.endAngle;
	double pitchStart = range.startPitch, pitchEnd = range.endPitch;
	if (angleStart > angleEnd) { const double t = angleStart; angleStart = angleEnd; angleEnd = t; }
	if (pitchStart > pitchEnd) { const double t = pitchStart; pitchStart = pitchEnd; pitchEnd = t; }
	double to = std::atan2(dy, dx) * (180. / kPi);
	if (!absAngle) to = ComputeUzDeltaAngle(yawDeg, to);
	if (!(to >= angleStart && to <= angleEnd)) return false;
	// [Doruk-Aksoy] DVector3::Pitch, the negated angle up from the flat.
	to = -(std::atan2(dz, std::sqrt(dx * dx + dy * dy)) * (180. / kPi));
	if (!absPitch) to = ComputeUzDeltaAngle(pitchDeg, to);
	return to >= pitchStart && to <= pitchEnd;
}

uint32_t ComputeShownAngle(uint32_t prev, uint32_t cur, int32_t ticFrac, bool interpolate)
{
	return interpolate ? zx::InterpolateSpriteRoll(prev, cur, ticFrac) : cur;
}

int64_t ComputeShownFixed(int64_t prev, int64_t cur, int32_t ticFrac, bool interpolate)
{
	if (!interpolate) return cur;
	return prev + (((cur - prev) * ticFrac) >> 16);
}

ShownStarts ComputeShownStarts(const ShownStartsIn &in)
{
	const bool turns = in.keptThisTic && (in.renderflags & kRfInterpolateAngles) != 0;
	const bool grows = in.keptThisTic && !in.isPlayer
		&& (in.renderflags2 & kRf2InterpolateScale) != 0;
	const bool fades = in.keptThisTic && in.ownAlpha
		&& (in.renderflags2 & kRf2InterpolateAlpha) != 0;
	ShownStarts out;
	out.pitch = turns ? in.keptPitch : in.pitch;
	out.scaleX = grows ? in.keptScaleX : in.scaleX;
	out.scaleY = grows ? in.keptScaleY : in.scaleY;
	out.alpha = fades ? in.keptAlpha : in.alpha;
	return out;
}

int32_t ComputePositionFrac(int32_t ticFrac, bool dontInterpolate)
{
	return dontInterpolate ? 0x10000 : ticFrac;
}

int ComputeActorLightLevel(int spriteLight, int lightLevel, bool addLightLevel)
{
	if (addLightLevel) return spriteLight + lightLevel;
	return lightLevel > -1 ? lightLevel : spriteLight;
}

}} // namespace zx::decorateuzdoom
