// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A player's missile run through the tics its shooter was behind
// (missilerun_compute.h).
//

#include "missilerun_compute.h"

#include <algorithm>
#include <cmath>

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Half a map unit in 16.16, the step a muzzle's distance is told in.
static const long long FLIGHT_STEP = 0x8000;
static const long long FLIGHT_MOST = 32767;
static const double FLIGHT_HALF_UNIT = 32768.0;

SnapRunPlan ComputeRunPlan(int gameTic, int drawn16, int pingMs, int waited, int most)
{
	const int now16 = gameTic * SNAP_RUN_STEPS;
	const int pingTics = (std::max(pingMs, 0) * 35 + 999) / 1000;
	const int allowed16 = (pingTics + SNAP_RUN_BUFFER + std::max(waited, 0)) * SNAP_RUN_STEPS;
	const int told16 = std::max(now16 - drawn16, 0);
	SnapRunPlan p;
	p.bCut = told16 > allowed16;
	const int behind16 = p.bCut ? allowed16 : told16;
	const int nearest = (behind16 + SNAP_RUN_STEPS / 2 - 1) / SNAP_RUN_STEPS;
	p.tics = std::min(nearest, std::max(most, 0));
	// [Kaori-Chani] Only where it was cut or capped: else half a tic would be lost to the rounding.
	p.floor16 = (p.bCut || (nearest > p.tics)) ? now16 - (p.tics * SNAP_RUN_STEPS) : 0;
	return p;
}

int ComputeRunPlayerTic(const SnapRunPlan& p, int gameTic, int drawn16, int step)
{
	return std::min(std::max(drawn16, p.floor16) + (step * SNAP_RUN_STEPS),
		gameTic * SNAP_RUN_STEPS);
}

int ComputeRunPlaneTic(const SnapRunPlan& p, int gameTic, int echo, int step)
{
	return std::min(std::max(echo, p.floor16 / SNAP_RUN_STEPS) + step, gameTic);
}

int ComputeRunStepTic(int gameTic, int tics, int step)
{
	return gameTic - tics - 1 + step;
}

int ComputeRunFiredTic(int gameTic, int tics)
{
	return gameTic - tics;
}

short ComputeFlightQuant(long long raw)
{
	const long long half = (raw < 0) ? -(FLIGHT_STEP / 2) : (FLIGHT_STEP / 2);
	return (short)std::min(std::max((raw + half) / FLIGHT_STEP, -FLIGHT_MOST), FLIGHT_MOST);
}

long long ComputeFlightRaw(short q)
{
	return (long long)q * FLIGHT_STEP;
}

int ComputeFlightTics(int fired, int now, int ended, int most)
{
	if ((now < fired) || (now - fired > most))
		return 0;
	return ((ended >= 0) ? std::min(ended, now) : now) - fired + 1;
}

// [MGOOOOOO] The tics of a flight's byte, which SNAP_SPAWNAGE_HORIZON keeps under it.
static const int FLIGHT_TICS_MASK = 63;
static const int FLIGHT_CUT_SHIFT = 6;

int ComputeFlightCut(int stateTics, int stateRange, int tics)
{
	return (stateRange != 0) ? 0 : std::min(std::max(stateTics - tics, 0), 3);
}

unsigned char ComputeFlightPack(int tics, int cut)
{
	return (unsigned char)((tics & FLIGHT_TICS_MASK) | (cut << FLIGHT_CUT_SHIFT));
}

int ComputeFlightPackedTics(unsigned char packed)
{
	return packed & FLIGHT_TICS_MASK;
}

int ComputeFlightPackedCut(unsigned char packed)
{
	return packed >> FLIGHT_CUT_SHIFT;
}

double ComputeFlightAt(double muzzle, double told, int at, int tics)
{
	if ((tics <= 0) || (at >= tics))
		return told;
	return muzzle + ((told - muzzle) * (double)std::max(at, 0) / (double)tics);
}

double ComputeFlightSlide(double lag, double since, bool bEnded)
{
	const double t = std::max(since, 0.0);
	const double left = lag * (bEnded ? std::max(1.0 - t, 0.0) : std::pow(0.5, t));
	return (std::fabs(left) < FLIGHT_HALF_UNIT) ? 0.0 : left;
}

int ComputeFlightSmokeTics(double length, double speed, int elapsedTics, int most)
{
	const int own = std::max(elapsedTics, 1);
	if (speed <= 0.0)
		return std::min(own, most);
	return (int)std::min(std::max(std::floor((length / speed) + 0.5), (double)own), (double)most);
}

}} // namespace zx::netsnapshot
