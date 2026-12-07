// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missileprobe_compute.h
//
// Description: The missile probe (fua_csnap_missileprobe): per missile mirror,
// its stop, when Death's state came and how it was set, its MF_MISSILE clear
// and the trail it ran at the stop, with its gravity and its turns; and on the
// server, the turns in flight that would re-send a velocity's remainders. Pure:
// ghostactor.cpp and capture.cpp feed it and print the lines it writes.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MISSILEPROBE_COMPUTE_H__
#define __SNAP_MISSILEPROBE_COMPUTE_H__

#include "basictypes.h"		// fixed_t

// [Kaori-Chani] The per-stop lines one report window writes at most.
#define SNAP_PROBE_STOP_LINES	8
// [Kaori-Chani] Client tics after a stop before a mirror still standing is judged.
#define SNAP_PROBE_SETTLE_TICS	70
// [Kaori-Chani] The drawn places a mirror keeps, half a tic apart, for a record a ping late.
#define SNAP_PROBE_DRAWN		16

// [Kaori-Chani] How Death's state was set on the mirror: by an event, a record, or a hard resync.
enum
{
	SNAPPROBE_ROUTE_NONE,
	SNAPPROBE_ROUTE_EVENT,
	SNAPPROBE_ROUTE_RECORD,
	SNAPPROBE_ROUTE_HARD,
	SNAPPROBE_ROUTES
};

// [Kaori-Chani] The verdict ms_RecordSet gave the record that set Death's state.
enum
{
	SNAPPROBE_V_NONE,
	SNAPPROBE_V_JUMP,
	SNAPPROBE_V_SEED,
	SNAPPROBE_V_RESYNC,
	SNAPPROBE_V_BEHIND,
	SNAPPROBE_V_UNDECIDED,
	SNAPPROBE_V_HARD,
	SNAPPROBE_V_UNNAMED,
	SNAPPROBE_VERDICTS
};

// [Kaori-Chani] How a record's law bits read against its class's MF_NOGRAVITY, or agree with it.
enum
{
	SNAPPROBE_LAW_AGREE,
	SNAPPROBE_LAW_GRAV,		// gravity bits on a class without gravity
	SNAPPROBE_LAW_STRAIGHT,	// straight bits on a class with gravity
	SNAPPROBE_LAWS
};

// [Kaori-Chani] The early test at the frame Death's record reached the advance, and why it spawned.
enum
{
	SNAPPROBE_EARLY_HELD,
	SNAPPROBE_EARLY_EMPTY,		// a fresh ring, read as seeded while empty before the fix
	SNAPPROBE_EARLY_RESEEDED,	// a gap had re-seeded the ring
	SNAPPROBE_EARLY_EXPLAINED,	// reachable, a resync, a rest ahead, or not on the wire
	SNAPPROBE_EARLY_UNTESTED,	// not run: no state change that frame, or no tics owed
	SNAPPROBE_EARLY_UNSEEN,		// no Death record reached an animating frame
	SNAPPROBE_EARLIES
};

// [Kaori-Chani] What ComputeProbeRecord saw in a record, as bits.
#define SNAPPROBE_STOPPED	1u
#define SNAPPROBE_TURNED	2u

// One fresh record of a missile mirror, as the probe reads it.
struct SnapProbeRecord
{
	int		tic;			// the server tic it was captured on
	int		clientTic;		// the client's game tic when it arrived
	fixed_t	v[3];			// its velocity, per tic
	double	lawG;			// [Kaori-Chani] the Z change per tic the law gives it, 0 for none
	bool	inDeath;		// its state is in a Death sequence or Burrow.DeadEnd
	bool	gravBits;		// IsGravBallistic(misc)
	bool	straightBits;	// IsSuppressible(misc)
	bool	classNoGravity;	// the class's MF_NOGRAVITY
	bool	offClassGravity;	// the mirror's gravity off its class's, from the props
	bool	hasDrawnOff;	// a drawn place was found for its tic
	double	drawnOff;		// that place's distance from the record's, in map units
};

// One missile mirror's probe.
struct SnapProbeTrack
{
	bool	moved = false;		// a moving record seen
	bool	stopped = false;	// its stop seen
	bool	hasLast = false;
	int		lastTic = -1;
	fixed_t	lastV[3] = { 0, 0, 0 };
	int		stopTic = -1, stopClientTic = -1;
	int		deathTic = -1, deathClientTic = -1;
	int		clearTic = -1;
	int		route = SNAPPROBE_ROUTE_NONE;
	int		verdict = SNAPPROBE_V_NONE;
	unsigned int	trail = 0;		// spawns its own actions made from the stop, before Death
	unsigned int	turns = 0;
	bool	counted = false;	// counted as a mirror on the gravity line
	bool	offCounted = false;
	bool	lawCounted = false;
	// [Kaori-Chani] The last record's law bits, which the flight after it is drawn by.
	int		lastLaw = SNAPPROBE_LAW_AGREE;
	int		early = SNAPPROBE_EARLY_UNSEEN;	// [Kaori-Chani] the early test's case at Death
	int		bornClientTic = -1;				// [Kaori-Chani] the client tic the probe began it
};

// A window's totals, the lines' numbers.
struct SnapProbeTotals
{
	unsigned int	stops = 0;
	unsigned int	deathWith = 0, deathAfter = 0, deathNever = 0;
	unsigned int	afterSum = 0, afterMax = 0;
	unsigned int	route[SNAPPROBE_ROUTES] = { 0 };
	unsigned int	verdict[SNAPPROBE_VERDICTS] = { 0 };
	unsigned int	clearWith = 0, clearBefore = 0, clearAfter = 0, clearNever = 0;
	unsigned int	trailMirrors = 0, trailSpawns = 0;
	// [Kaori-Chani] The stops, trailing mirrors and their spawns, by the early test's case.
	unsigned int	earlyStops[SNAPPROBE_EARLIES] = { 0 };
	unsigned int	earlyTrails[SNAPPROBE_EARLIES] = { 0 }, earlySpawns[SNAPPROBE_EARLIES] = { 0 };
	unsigned int	gravMirrors = 0, gravOffClass = 0, gravLawBits = 0, gravLawGrav = 0;
	unsigned int	onN = 0, offN = 0;
	double			onSum = 0, onMax = 0, offSum = 0, offMax = 0;
	unsigned int	lawN[SNAPPROBE_LAWS] = { 0 };	// [Kaori-Chani] by the bits before the record
	double			lawSum[SNAPPROBE_LAWS] = { 0 }, lawMax[SNAPPROBE_LAWS] = { 0 };
	unsigned int	turnMirrors = 0, turns = 0;
	unsigned int	turnN = 0, straightN = 0;
	double			turnSum = 0, turnMax = 0, straightSum = 0;
};

// One place a mirror was drawn at, and the server tic it stood for.
struct SnapProbeDrawn
{
	double	tic;
	fixed_t	x, y, z;
};

// The server's view of one missile's velocity from tic to tic.
struct SnapTurnTrack
{
	bool	hasLast = false;
	bool	hasDVelZ = false;
	bool	turned = false;
	fixed_t	lastV[3] = { 0, 0, 0 };
	fixed_t	lastDVelZ = 0;
};

// [Kaori-Chani] What ComputeFlightTurn saw: none, a turn, or this missile's first.
enum
{
	SNAPTURN_NONE,
	SNAPTURN_TURN,
	SNAPTURN_FIRST
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The early test's case from its inputs and its decision, spawns: held, else what
// besides the ring let it spawn, else the ring, fresh (empty) or re-seeded.
int ComputeProbeEarlyCase(bool spawns, bool wireKnown, bool fresh, bool restsAhead, bool resyncs,
	bool reachable);

// [Kaori-Chani] Notes the early test's case on a track, the first frame's alone.
void ComputeProbeEarly(SnapProbeTrack &t, int earlyCase);

// [Kaori-Chani] Whether a velocity differs by more than a QuantVel step from the last one's carried
// `tics` on by the law, whose Z change per tic is lawG.
bool ComputeProbeTurned(const fixed_t last[3], const fixed_t now[3], int tics, double lawG);

// [Kaori-Chani] Takes one fresh record into the track and the window's gravity and seeker totals,
// returning SNAPPROBE_STOPPED for its stop and SNAPPROBE_TURNED for a turn.
unsigned int ComputeProbeRecord(SnapProbeTrack &t, const SnapProbeRecord &r, SnapProbeTotals &tot);

// [Kaori-Chani] Notes how Death's state was first set on the mirror, and the verdict it took.
void ComputeProbeDeathSet(SnapProbeTrack &t, int route, int verdict);

// [Kaori-Chani] Notes the server tic of the mirror's first MF_MISSILE clear.
void ComputeProbeMissileClear(SnapProbeTrack &t, int tic);

// [Kaori-Chani] Counts a spawn the mirror's own action made, when it has stopped and is not yet in
// Death, and says whether it counted.
bool ComputeProbeTrailSpawn(SnapProbeTrack &t, bool inDeath);

// [Kaori-Chani] Whether a stopped mirror still standing has waited long enough to be judged.
bool ComputeProbeSettled(const SnapProbeTrack &t, int clientTic);

// [Kaori-Chani] Adds a finished track's stop to the totals, returning whether it earns a per-stop
// line: a Death after the stop or none, or a trail.
bool ComputeProbeFinish(const SnapProbeTrack &t, SnapProbeTotals &tot);

// [Kaori-Chani] Keeps a drawn place in the ring, the oldest out, or over the newest when it stands
// for less than half a tic after it.
void ComputeProbeDrawnKeep(SnapProbeDrawn *drawn, unsigned int &n, const SnapProbeDrawn &d);

// [Kaori-Chani] How far the place drawn for `tic` was from (x, y, z) in map units, between the two
// drawn places around it, else the nearest within a tic; false for none.
bool ComputeProbeDrawnOff(const SnapProbeDrawn *drawn, unsigned int n, int tic,
	fixed_t x, fixed_t y, fixed_t z, double &off);

// [Kaori-Chani] The server's turn test for one missile this tic: a change other than the steady Z
// change of the tics before, while it moved on both.
int ComputeFlightTurn(SnapTurnTrack &t, fixed_t vx, fixed_t vy, fixed_t vz);

// [Kaori-Chani] The window's stops line, with `top` the classes most often late, missing or
// trailing.
void ComputeProbeStopsText(const SnapProbeTotals &tot, const char *top, char *text,
	unsigned int size);

// [Kaori-Chani] One stop's own line, for a late or missing Death or a trail.
void ComputeProbeStopText(const SnapProbeTrack &t, unsigned int id, const char *cls, char *text,
	unsigned int size);

// [Kaori-Chani] The window's gravity line, with `top` the classes whose gravity was off theirs and
// `lawTop` those whose law bits disagreed with their class.
void ComputeProbeGravityText(const SnapProbeTotals &tot, const char *top, const char *lawTop,
	char *text, unsigned int size);

// [Kaori-Chani] The window's seekers line, with `top` the classes that turned most.
void ComputeProbeSeekersText(const SnapProbeTotals &tot, const char *top, char *text,
	unsigned int size);

// [Kaori-Chani] The server's turns line: its turns, the missiles that made them and the tics.
void ComputeFlightTurnsText(unsigned int turns, unsigned int missiles, unsigned int tics,
	char *text, unsigned int size);

}} // namespace zx::netsnapshot

#endif
