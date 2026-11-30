// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/quake/computation/quake_compute.h"

#include <cmath>

namespace zx { namespace quake {

namespace {
const double kTicRate = 35.0;
const double kPi = 3.14159265358979323846;
double Larger(double a, double b) { return a > b ? a : b; }
}

double ComputeModIntensity(const Clock &c, double intensity, bool fake)
{
	intensity += intensity;
	if (!(c.flags & (kScaleDown | kScaleUp)))
		return intensity;
	// [Doruk-Aksoy] A high point between the start and the end divides the scale; past it the scale runs over what is left.
	const bool check = c.highpoint > 0 && c.highpoint < c.countdownStart;
	int divider = check ? c.highpoint : c.countdownStart;
	int scalar;
	if ((c.flags & (kScaleDown | kScaleUp)) == (kScaleDown | kScaleUp))
	{
		if (check)
		{
			if (c.miniCount > 0)
				scalar = (c.flags & kMax) ? c.miniCount : (c.highpoint - c.miniCount);
			else
			{
				divider = c.countdownStart - c.highpoint;
				scalar = (c.flags & kMax) ? (divider - c.countdown) : c.countdown;
			}
		}
		else
		{
			divider = c.countdownStart;
			const int left = c.countdown, gone = c.countdownStart - c.countdown;
			scalar = (c.flags & kMax) ? (left > gone ? left : gone) : (left < gone ? left : gone);
		}
		if (scalar > divider) scalar = divider;
		if (!fake && (c.flags & kFullIntensity))
			scalar *= 2;
	}
	else
	{
		if (c.flags & kScaleDown)
			scalar = c.countdown;
		else
		{
			scalar = c.countdownStart - c.countdown;
			if (c.highpoint > 0)
				scalar = (c.highpoint - c.miniCount) < divider ? c.highpoint - c.miniCount : divider;
		}
		if (scalar > divider) scalar = divider;
	}
	return divider > 0 ? intensity * scalar / divider : 0.0;
}

double ComputeFalloff(double falloff, double dist, double radius)
{
	if (dist < falloff || falloff >= radius || falloff <= 0 || radius - falloff <= 0)
		return 1.0;
	if (dist > falloff && dist < radius)
		return 1.0 - (dist - falloff) / (radius - falloff);
	return 1.0;
}

double ComputeModWave(int countdown, double ticFrac, double waveMultiplier)
{
	return sin(waveMultiplier * (countdown - ticFrac) * (kPi * 2 / kTicRate));
}

int ComputeJiggers(const Shake *shakes, unsigned count, double ticFrac, Jiggers &j)
{
	for (unsigned i = 0; i < count; i++)
	{
		const Shake &s = shakes[i];
		const double r = ComputeModIntensity(s.clock, s.rollIntensity, false);
		const double strength = ComputeModIntensity(s.clock, 1.0, true);
		double in[3];
		for (int k = 0; k < 3; k++) in[k] = ComputeModIntensity(s.clock, s.intensity[k], false);
		if (!(s.clock.flags & kWave))
		{
			// [Doruk-Aksoy] UZDoom scales the running largest roll by this quake's falloff, kept for parity.
			j.rollIntensity = Larger(r, j.rollIntensity) * s.falloff;
			double *into = (s.clock.flags & kRelative) ? j.relIntensity : j.intensity;
			for (int k = 0; k < 3; k++) into[k] = Larger(in[k] * s.falloff, into[k]);
		}
		else
		{
			j.rollWave = r * ComputeModWave(s.clock.countdown, ticFrac, s.rollWave) * s.falloff * strength;
			double *into = (s.clock.flags & kRelative) ? j.relOffset : j.offset;
			for (int k = 0; k < 3; k++) into[k] += in[k] * ComputeModWave(s.clock.countdown, ticFrac, s.waveSpeed[k]) * strength * s.falloff;
		}
	}
	return (int)count;
}

bool ComputeShakesViewer(int flags, bool onGround)
{
	return !(flags & kGroundOnly) || onGround;
}

int ComputeQuakeDamage(int damage, int hitDice, double falloff, double multiplier)
{
	const int got = (int)((damage < 1 ? hitDice : damage) * falloff * multiplier);
	return got < 1 ? 1 : got;
}

void ComputeQuakeThrust(double intensityX, double intensityY, double angleRad, double multiplier, double falloff, double &dvx, double &dvy)
{
	dvx = intensityX * cos(angleRad) * multiplier * falloff;
	dvy = intensityY * sin(angleRad) * multiplier * falloff;
}

int ComputeWireIntensity(double intensity)
{
	const double clamped = intensity < 0 ? 0 : (intensity > 9 ? 9 : intensity);
	return (int)floor(clamped * 256 + 0.5);
}

}} // namespace zx::quake
