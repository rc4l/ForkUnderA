// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A fast projectile's trail and a rocket's or grenade's smoke, which each client makes
// itself: whether a server's spawn inside the projectile's Effect is left to clients, whether a
// machine makes smoke, and where along a mirror's drawn advance its own Effect runs and its smoke
// goes. Pure: capture.cpp asks the first two and ghostactor.cpp the rest.
//

#ifndef __SNAP_TRAIL_COMPUTE_H__
#define __SNAP_TRAIL_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a server's spawn takes neither a net id nor an event: with the snapshot on,
// one made in a networked fast projectile's Effect, which its client copy or mirror makes too.
bool ComputeTrailLeftToClients(bool gateOn, bool inEffect, bool projectileHasNetID);

// [Kaori-Chani] Stock's spacing between trail spawns, eight a tic along the xy velocity, or along
// the class's speed where a mirror holds no velocity.
double ComputeTrailStep(double velX, double velY, double speed);

// [Kaori-Chani] A drawn advance's trail spawns: how many, the first's distance along it, and the
// distance past the last, carried to the next advance.
struct SnapTrailPoints
{
	unsigned int count;
	double first;
	double carry;
};

// [Kaori-Chani] The most tics a drawn advance is taken as, and one of a mirror sliding from its
// missile's muzzle, a bit each in SnapSmokeTics.
static const int SNAP_TRAIL_TICS = 8;
static const int SNAP_FLIGHT_TICS = 32;

// [Kaori-Chani] The spawns step apart along an advance, carry past the last one, where an advance
// longer than one tic more than the elapsed tics' travel is a correction and spawns none.
SnapTrailPoints ComputeTrailPoints(bool flying, double length, double step, double carry,
	int elapsedTics, int most = SNAP_TRAIL_TICS, bool straightOn = false);

// [Kaori-Chani] Whether an advance is a correction, not travel: past its tics' travel at eight
// steps a tic and one tic more, where neither the trail nor the smoke places anything.
// [MGOOOOOO] One straight on is travel up to SNAP_TRAIL_TICS_ON tics, as a far mirror's is, moved one frame in eight, or one after a late frame.
static const int SNAP_TRAIL_TICS_ON = 16;
bool ComputeTrailCorrection(double length, double step, int elapsedTics,
	int most = SNAP_TRAIL_TICS, bool straightOn = false);

// [MGOOOOOO] Whether an advance goes on along the velocity, within a sixteenth to either side.
bool ComputeTrailStraightOn(double dx, double dy, double velX, double velY);

// [Kaori-Chani] Whether a machine makes rocket and grenade smoke in its actors' Tick: never a
// server, as each client makes its own, hidden or shown by its own cl_rockettrails.
bool ComputeMakesSmokeTrails(bool isServer);

// [Kaori-Chani] Stock's smoke cadence in tics for an actor's trail bits, a rocket's winning as in
// AActor::Tick, else 0 for none.
int ComputeSmokePeriod(bool rocket, bool grenade);

// [Kaori-Chani] Whether stock's Tick reaches its smoke: a cadence, and not NOINTERACTION, an
// unmorphed body, or frozen time without NOTIMEFREEZE.
bool ComputeSmokes(int period, bool noInteraction, bool frozen, bool noTimeFreeze, bool unmorphed);

// [Kaori-Chani] How many of an advance's `tics` a mirror flew in, the rest spent waiting at its
// path's stop where `held` there: a tic's step or less is none, nor is less than a whole tic for
// one that `waited` before it too, which a new record slid. Only those flown smoke.
int ComputeTicsFlown(bool held, bool waited, double length, double step, int tics);

// [Kaori-Chani] A smoke counter run over a drawn advance's tics, `most` of them: the count after,
// the tics run, and a bit for each, the first lowest, on which stock's Tick would spawn.
struct SnapSmokeTics
{
	int counter;
	int tics;
	unsigned int due;
};
SnapSmokeTics ComputeSmokeTics(int counter, int period, int elapsedTics,
	int most = SNAP_TRAIL_TICS);

// [Kaori-Chani] A stand-in for stock's 0-255 smoke draws, from the mirror's id, the tic and which
// draw, so every client makes the same puffs.
unsigned int ComputeSmokeJitter(unsigned int id, int tic, unsigned int draw);

// [Kaori-Chani] Where stock puts a rocket's smoke: a tic's velocity behind where the tic started,
// in raw units.
void ComputeRocketSmokeAt(const double start[3], const double vel[3], double out[3]);

// [Kaori-Chani] Where stock puts a grenade's smoke: two radii back along its heading, jittered, and
// up by its height less its fall, in raw units.
void ComputeGrenadeSmokeAt(const double start[3], const double vel[3], double radius,
	double height, unsigned int jitterX, unsigned int jitterY, double out[3]);

}} // namespace zx::netsnapshot

#endif // __SNAP_TRAIL_COMPUTE_H__
