// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Earthquakes as UZDoom works them out (src/playsim/mapthinkers/a_quake.cpp at uzdoom@62afe5f0a9): the scaled intensity with its
// high point, the falloff, the wave, a viewer's summed shake and roll, the damage and thrust, and the layout SVC_EARTHQUAKE carries.

#ifndef ZX_QUAKE_COMPUTE_H
#define ZX_QUAKE_COMPUTE_H

namespace zx { namespace quake {

// [Doruk-Aksoy] QuakeEx's and A_QuakeEx's flags, UZDoom's bits.
enum Flag
{
	kRelative = 1, kScaleDown = 1 << 1, kScaleUp = 1 << 2, kMax = 1 << 3, kFullIntensity = 1 << 4, kWave = 1 << 5,
	k3D = 1 << 6, kGroundOnly = 1 << 7, kAffectActors = 1 << 8, kShakeOnly = 1 << 9, kDamageFalloff = 1 << 10,
};

// [Doruk-Aksoy] A quake's clock: tics left and begun with, the tic its intensity peaks at and the tics left before it does, and its flags.
struct Clock
{
	int countdown, countdownStart, highpoint, miniCount, flags;
};

// [Doruk-Aksoy] An intensity scaled by the clock as QF_SCALEDOWN, QF_SCALEUP, QF_MAX and QF_FULLINTENSITY ask, always doubled; `fake` leaves out the full-intensity doubling.
double ComputeModIntensity(const Clock &c, double intensity, bool fake);

// [Doruk-Aksoy] How much of a quake reaches `dist` within `radius`: all of it inside the falloff distance, then down to none at the radius.
double ComputeFalloff(double falloff, double dist, double radius);

// [Doruk-Aksoy] The QF_WAVE sine at the frame's point through the tic, `waveMultiplier` full waves a second.
double ComputeModWave(int countdown, double ticFrac, double waveMultiplier);

// [Doruk-Aksoy] One quake as a viewer feels it: its clock, its intensities and wave speeds (x, y, z), its roll, and the viewer's falloff from its distance.
struct Shake
{
	Clock clock;
	double intensity[3];
	double waveSpeed[3];
	double rollIntensity, rollWave;
	double falloff;
};

// [Doruk-Aksoy] The shake a viewer's quakes add up to: the largest random intensities, the summed wave offsets, each absolute and view-relative, and the roll.
struct Jiggers
{
	double intensity[3], relIntensity[3], offset[3], relOffset[3];
	double rollIntensity, rollWave;
};

// [Doruk-Aksoy] Sums the shakes into pre-zeroed jiggers as UZDoom's StaticGetQuakeIntensities does, and returns how many there were.
int ComputeJiggers(const Shake *shakes, unsigned count, double ticFrac, Jiggers &j);

// [Doruk-Aksoy] Whether a quake shakes a viewer: a QF_GROUNDONLY quake only one on the ground.
bool ComputeShakesViewer(int flags, bool onGround);

// [Doruk-Aksoy] A hit's damage: the quake's own when it gives one, else the hit dice, scaled by the falloff and the multiplier, and never under 1.
int ComputeQuakeDamage(int damage, int hitDice, double falloff, double multiplier);

// [Doruk-Aksoy] The velocity a hit adds, from the x and y intensities at `angleRad`, scaled by the thrust multiplier and the falloff.
void ComputeQuakeThrust(double intensityX, double intensityY, double angleRad, double multiplier, double falloff, double &dvx, double &dvy);

// [Doruk-Aksoy] What SVC_EARTHQUAKE carries after the centre's net id and the sound's name: everything a client's view needs, none of the damage.
struct QuakeWire
{
	int intensity[3];   // [Doruk-Aksoy] in 256ths, 0 to 9 whole
	int duration;
	float tremorRadius;
	int flags;
	float waveSpeed[3];
	float falloff;
	int highpoint;
	float rollIntensity, rollWave;
};

// [Doruk-Aksoy] An intensity in the 256ths the wire carries, clamped to UZDoom's 0 to 9.
int ComputeWireIntensity(double intensity);

// [Doruk-Aksoy] The fields in SVC_EARTHQUAKE's order, to anything with shortValue, longValue and floatValue.
template <class Sink> void ComputeWriteQuake(Sink &out, const QuakeWire &q)
{
	for (int k = 0; k < 3; k++) out.shortValue(q.intensity[k]);
	out.shortValue(q.duration);
	out.floatValue(q.tremorRadius);
	out.longValue(q.flags);
	for (int k = 0; k < 3; k++) out.floatValue(q.waveSpeed[k]);
	out.floatValue(q.falloff);
	out.shortValue(q.highpoint);
	out.floatValue(q.rollIntensity);
	out.floatValue(q.rollWave);
}

// [Doruk-Aksoy] The fields back, from anything with shortValue, longValue and floatValue.
template <class Source> void ComputeReadQuake(Source &in, QuakeWire &q)
{
	for (int k = 0; k < 3; k++) q.intensity[k] = in.shortValue();
	q.duration = in.shortValue();
	q.tremorRadius = in.floatValue();
	q.flags = in.longValue();
	for (int k = 0; k < 3; k++) q.waveSpeed[k] = in.floatValue();
	q.falloff = in.floatValue();
	q.highpoint = in.shortValue();
	q.rollIntensity = in.floatValue();
	q.rollWave = in.floatValue();
}

}} // namespace zx::quake

#endif
