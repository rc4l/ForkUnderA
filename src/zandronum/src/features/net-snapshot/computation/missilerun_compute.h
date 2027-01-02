// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The arithmetic of a player's missile run through the tics its shooter was behind:
// how many, where each of them has the other players and the planes, and how a client slides the
// missile out from its muzzle. Pure: missilerun.cpp, unlagged.cpp and ghostactor.cpp ask it.
//

#ifndef __SNAP_MISSILERUN_COMPUTE_H__
#define __SNAP_MISSILERUN_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The steps of a tic a drawn one is told in, drawntic_compute.h's SNAP_DRAWN_STEPS.
static const int SNAP_RUN_STEPS = 16;
// [Kaori-Chani] The tics a client's buffers may draw the others behind, past the ping measured.
static const int SNAP_RUN_BUFFER = 7;

// [Kaori-Chani] A missile's extra tics, whether the tic told was held nearer than told, and the
// earliest tic, in sixteenths, a player or a plane is put back to before the first of them.
struct SnapRunPlan
{
	int		tics;
	bool	bCut;
	int		floor16;
};

// [Kaori-Chani] By the tic now, the one the shooter drew the others on in sixteenths, their ping in
// ms, the tics their command waited here, and the most tics allowed. The nearest whole tic, a half
// down; one told further back than the ping, the wait and the buffers come to is held to that.
SnapRunPlan ComputeRunPlan(int gameTic, int drawn16, int pingMs, int waited, int most);

// [Kaori-Chani] The tic, in sixteenths, extra tic `step` meets a player drawn on `drawn16` at, and
// the one it meets the planes the shooter had from tic `echo` at: neither past the tic now.
int ComputeRunPlayerTic(const SnapRunPlan& p, int gameTic, int drawn16, int step);
int ComputeRunPlaneTic(const SnapRunPlan& p, int gameTic, int echo, int step);

// [Kaori-Chani] The tic extra tic `step` of `tics` stands for, the last being the one before now,
// and the one the missile was fired in by them.
int ComputeRunStepTic(int gameTic, int tics, int step);
int ComputeRunFiredTic(int gameTic, int tics);

// [Kaori-Chani] A muzzle's distance on one axis as an enter carries it, in half units held to what
// 16 bits take, and back.
short ComputeFlightQuant(long long raw);
long long ComputeFlightRaw(short q);

// [Kaori-Chani] The tics from the muzzle an enter tells of a missile fired in `fired`: to `now`, or
// to `ended` for one that has, -1 for none; 0 past `most`, where nothing is told.
int ComputeFlightTics(int fired, int now, int ended, int most);

// [MGOOOOOO] How far a random start cut a missile's first stay of stateTics, 0 to 3 and 0 where that stay is random itself, told in the two bits the tics' byte leaves, with no tics too; and the byte's two halves.
int ComputeFlightCut(int stateTics, int stateRange, int tics);
unsigned char ComputeFlightPack(int tics, int cut);
int ComputeFlightPackedTics(unsigned char packed);
int ComputeFlightPackedCut(unsigned char packed);

// [Kaori-Chani] Where on one axis the way from the muzzle has a missile `at` tics from it, of the
// `tics` to where it was told.
double ComputeFlightAt(double muzzle, double told, int at, int tics);

// [Kaori-Chani] What is left of a new mirror's distance back to its muzzle `since` tics after it
// was first drawn there: half goes each tic, all of one's told ended in its first, and none is left
// under half a unit.
double ComputeFlightSlide(double lag, double since, bool bEnded);

// [Kaori-Chani] The smoke tics a sliding mirror's advance stands for: its own, or as many as cover
// it at `speed` a tic, up to `most`.
int ComputeFlightSmokeTics(double length, double speed, int elapsedTics, int most);

}} // namespace zx::netsnapshot

#endif // __SNAP_MISSILERUN_COMPUTE_H__
