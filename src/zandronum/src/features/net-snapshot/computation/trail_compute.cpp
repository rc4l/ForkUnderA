// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "trail_compute.h"
#include <algorithm>
#include <cmath>

namespace zx { namespace netsnapshot {

bool ComputeTrailLeftToClients(bool gateOn, bool inEffect, bool projectileHasNetID)
{
	return gateOn && inEffect && projectileHasNetID;
}

double ComputeTrailStep(double velX, double velY, double speed)
{
	const double along = std::sqrt((velX * velX) + (velY * velY));
	return ((along > 0.0) ? along : std::fabs(speed)) / 8.0;
}

bool ComputeTrailCorrection(double length, double step, int elapsedTics, int most, bool straightOn)
{
	const int told = std::min(std::max(elapsedTics, 1), most);
	const int tics = straightOn ? std::max(told, SNAP_TRAIL_TICS_ON) : told;
	return length > step * 8.0 * (double)(tics + 1);
}

bool ComputeTrailStraightOn(double dx, double dy, double velX, double velY)
{
	const double on = (dx * velX) + (dy * velY);
	return (on > 0.0) && (std::fabs((dx * velY) - (dy * velX)) * 16.0 <= on);
}

SnapTrailPoints ComputeTrailPoints(bool flying, double length, double step, double carry,
	int elapsedTics, int most, bool straightOn)
{
	SnapTrailPoints out = { 0, 0.0, 0.0 };
	if (!flying || !(step > 0.0))
		return out;
	// [Kaori-Chani] A carry out of range, as from a step that changed, starts the spacing over.
	if (!(carry >= 0.0) || (carry >= step))
		carry = 0.0;
	if (!(length > 0.0))
	{
		out.carry = carry;
		return out;
	}
	if (ComputeTrailCorrection(length, step, elapsedTics, most, straightOn))
		return out;
	const double first = step - carry;
	if (first > length)
	{
		out.carry = carry + length;
		return out;
	}
	// [Kaori-Chani] The tolerance keeps a spawn that lands on the advance's end from rounding away.
	out.count = (unsigned int)std::floor(((length - first) / step) + 1e-9) + 1;
	out.first = first;
	out.carry = length - (first + (step * (double)(out.count - 1)));
	if (out.carry < 0.0)
		out.carry = 0.0;
	return out;
}

bool ComputeMakesSmokeTrails(bool isServer)
{
	return !isServer;
}

int ComputeSmokePeriod(bool rocket, bool grenade)
{
	return rocket ? 4 : (grenade ? 8 : 0);
}

bool ComputeSmokes(int period, bool noInteraction, bool frozen, bool noTimeFreeze, bool unmorphed)
{
	return (period > 0) && !noInteraction && !unmorphed && !(frozen && !noTimeFreeze);
}

int ComputeTicsFlown(bool held, bool waited, double length, double step, int tics)
{
	if ((held == false) || (step <= 0.0))
		return tics;
	// [Kaori-Chani] A tic is eight steps.
	const double steps = length / step;
	return std::min(tics, (int)(waited ? floor(steps / 8.0) : ceil((steps - 1.0) / 8.0)));
}

SnapSmokeTics ComputeSmokeTics(int counter, int period, int elapsedTics, int most)
{
	SnapSmokeTics out = { counter, std::min(std::max(elapsedTics, 1), most), 0 };
	if (period <= 0)
		return out;
	// [Kaori-Chani] A count out of range, as from a cadence that changed, starts over.
	if ((out.counter < 0) || (out.counter >= period))
		out.counter = 0;
	for (int t = 0; t < out.tics; ++t)
	{
		if (++out.counter == period)
		{
			out.counter = 0;
			out.due |= 1u << t;
		}
	}
	return out;
}

unsigned int ComputeSmokeJitter(unsigned int id, int tic, unsigned int draw)
{
	unsigned int h = (id * 0x9E3779B1u) ^ ((unsigned int)tic * 0x85EBCA77u)
		^ ((draw + 1u) * 0xC2B2AE3Du);
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h & 255u;
}

void ComputeRocketSmokeAt(const double start[3], const double vel[3], double out[3])
{
	for (int a = 0; a < 3; ++a)
		out[a] = start[a] - vel[a];
}

void ComputeGrenadeSmokeAt(const double start[3], const double vel[3], double radius,
	double height, unsigned int jitterX, unsigned int jitterY, double out[3])
{
	const double heading = std::atan2(vel[1], vel[0]);
	out[0] = start[0] - (std::cos(heading) * radius * 2.0) + (double)(jitterX << 10);
	out[1] = start[1] - (std::sin(heading) * radius * 2.0) + (double)(jitterY << 10);
	// [Kaori-Chani] Stock's integer steps: an eighth of the height and the fall in whole units,
	// each shifted down, so floored, and two thirds of the height divided, so truncated.
	out[2] = start[2] - (std::floor(height / 8.0) * std::floor(vel[2] / 65536.0))
		+ std::trunc((2.0 * height) / 3.0);
}

}} // namespace zx::netsnapshot
