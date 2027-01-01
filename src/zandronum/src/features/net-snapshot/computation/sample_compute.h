// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: sample_compute.h
//
// Description: The client's sampler: where a ghost is drawn at a render
// time, from its newest records, extrapolated where the server flagged the
// motion predictable, and the dated-ahead curve between two records. Pure:
// entities.cpp gathers the ghost's inputs and counts what the sampler
// returns.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_SAMPLE_COMPUTE_H__
#define __SNAP_SAMPLE_COMPUTE_H__

#include "basictypes.h"
#include "tables.h"
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/clock_compute.h"

// Recent states each ghost keeps for the sampler's differences, a power of two
// so the index is a mask.
#define CLENT_GHOST_HISTORY		4
#define CLENT_GHOST_HISTORY_MASK	(CLENT_GHOST_HISTORY - 1)

// Settled sampler parameters.
#define CLENT_VELEXTRAP_MS		100		// a wire velocity is carried this far past its position

// Sampled pose of a ghost at a render time: the newest state, plus
// extrapolation where the server flagged the motion predictable.
struct SnapGhostPose
{
	fixed_t		x, y, z;
	// Velocity as the wire last reported it, which effects such as a rocket's
	// trail read off the actor.
	fixed_t		vx, vy, vz;

	angle_t		angle;
	fixed_t		pitch;
	WORD		spriteframe;	// SpriteFromPack / FrameFromPack to split
	DWORD		renderstate;
	// 16 bits, matching the wire: a narrower field drops the high bits after
	// the checksum has verified the record, where nothing can see it.
	WORD		misc;
	BYTE		effects;		// packed; UnpackEffects to apply
	SDWORD		health;			// less the class base, as the wire carries it (QuantHealth)
	SDWORD		tid;			// [Kaori-Chani] the server's TID, else 0 (QuantTid)
	SDWORD		fuaIndex;		// [Doruk-Aksoy] the server's actor index, else 0 (FuaIndexOf)
	SWORD		sizeR, sizeH;	// [Kaori-Chani] radius and height less the class's (QuantSize)
	SWORD		floorclip;		// [Kaori-Chani] the server's floorclip (QuantFloorClip)
	BYTE		tics;			// remaining tics in the wire's state; 255 = unknown
	BYTE		subPhase;		// [Doruk-Aksoy] features/subtic: the state's phase plus one, 0 for none told
	BYTE		subCarry;		// [Doruk-Aksoy] and its carry in 1/256 tic
	WORD		stateIdx;		// index into the class's OwnedStates; 0xFFFF unknown
	BYTE		eventSeq;		// bumped per branch event; a change forces a resync
	bool		extrapolated;	// carried past the newest record; the mirror clamps it to the floor
	bool		dated;			// its ages dated by the clock model, not by arrival
	// The extrapolation's origin, Z acceleration and cap, for the wall clamp
	// (exCapMS 0: no wire-velocity path).
	fixed_t		ox, oy, oz;
	double		exAccelZ;
	unsigned int exCapMS;
	// [Kaori-Chani] And its path's turn, in radians a tic, 0 for a straight one, and the tics it is
	// carried along it (turn_compute).
	double		exTurn;
	double		exTics;
	// Since the newest sample's time: its date under fua_csnap_age_servertime,
	// else its arrival. arrivalAgeMS is always since its arrival.
	unsigned int ageMS;
	unsigned int arrivalAgeMS;
	// [Kaori-Chani] How far the newest position's date stands past the render time, 0 once reached.
	unsigned int posAheadMS;
	unsigned int ageTics;		// server tics since capture; EXACT, no conversion
	// Server tics since qstate and qtics were carried, the phase's age.
	unsigned int appearAgeTics;
	// [Kaori-Chani] Server tics since the capture that carried them, whose qtics already count the
	// frozen ones before it, so a freeze holds the state only on the tics after.
	unsigned int appearToldTics;
	// [Kaori-Chani] Server tics since its actor spawned, which a new mirror replays from (v42).
	unsigned int spawnAgeTics;

	// The tic this state was captured on, for comparing two records.
	int			serverTic;
	// [Kaori-Chani] And the record's game tic, which the server's own reports count by.
	int			gameTic;
	// Game tics between the newest position and the one before, at least 1.
	unsigned int posGapTics;
	// [Kaori-Chani] The last teleport told, whether the newest position reached it, and whether the
	// step into that position crossed it.
	int			teleportTic;
	bool		teleported;
	bool		teleportStep;
};

// A ghost's ring of recent samples, `head` the newest, with aliases of the two
// newest for the debug accessor and the ingest.
struct SnapGhostSample
{
	SnapEntityState	state;
	unsigned int	wallMS;		// client arrival time
	int				serverTic;
	int				gameTic;	// the record's game tic, which the clock model dates
	// The arrival of the last record that carried position, apart from wallMS,
	// which an appearance-only record advances.
	unsigned int	posMS;
	// The same clock in game tics, for differencing two records.
	int				posTic;
	int				angleTic;	// [MGOOOOOO] and the one its angle and pitch were last told on
	int				eventTic;	// [MGOOOOOO] and the one an event last placed it on, which no older record's place replaces
	// The same for appearance in server tics, as old as the last record or
	// event that carried qstate and qtics.
	int				appearTic;
	// [Kaori-Chani] The tic of the capture that carried them, past appearTic for a late one.
	int				appearToldTic;
	// [Kaori-Chani] The state this sample's record showed, or the one before carried, which an
	// event or a late record's merge into state leaves alone (c44d13b).
	WORD			recordQState;
	// [Kaori-Chani] A dying actor's chain head its record or a branch event told, and the tic as
	// appearTic is, SNAP_STATE_UNKNOWN for none (c44d15).
	WORD			headQState;
	int				headTic;
	// [Doruk-Aksoy] The turns a Death took from that head to its last branch, 0 where none are told (v53).
	WORD			wayTurns;
};

// The ghost as the sampler reads it: its history ring, the fields beside it,
// and its ages' origins, which the caller dates.
struct SnapSampleGhost
{
	const SnapGhostSample*	hist;		// CLENT_GHOST_HISTORY entries
	unsigned int	head;				// index of the newest sample
	unsigned int	count;				// valid samples
	unsigned int	enterMS;			// arrival of the first sample
	BYTE			eventSeq;
	double			accelZ;				// measured, units per tic per tic
	int				velZTic;			// the game tic of the velocity the law runs from
	bool			bOther;				// neither the local player nor a remote one
	bool			bRidden;			// [Kaori-Chani] something rides it, as a stuck drill
	bool			bHoming;			// [Kaori-Chani] a missile no gravity pulls, which may turn
	// [Kaori-Chani] A homing one's turn, in radians a tic (ComputeTurnRate).
	double			turn;
	int				spawnTic;			// [Kaori-Chani] the game tic its actor spawned on
	unsigned int	newestAt;			// the newest record's age origin
	unsigned int	posAt;				// its position's
	bool			bDated;				// both dated by the clock model
	// [Kaori-Chani] The last teleport told and its game tic, which no pose is drawn across.
	bool			haveTeleport;
	int				teleportTic;
	// [MGOOOOOO] The tic a missile ended on in flight, till which its path is where its record before leads (ComputeLead), and the tic of the velocity that tells.
	bool			haveLead;
	int				leadTo;
	int				leadVelTic;
	// [Kaori-Chani] A death event newer than its velocity ended its flight, so it is held where
	// that said.
	bool			bFlightOver;
};

// What every ghost in a frame shares.
struct SnapSampleContext
{
	const SnapClockModel*	clock;		// dates the ahead pair under bDated
	bool			bHaveServerTic;
	int				newestServerTic;
	int				newestGameTic;
	unsigned int	missileCapMS;		// MissileCapMS, 0 off
	// The gravity law's lookup (SetLawGravity), or NULL.
	bool			(*lawGravity)(unsigned int classId, fixed_t x, fixed_t y, double& g,
						bool& bOldZ);
};

// The exit a sample took.
enum
{
	SNAP_SAMPLE_ABSENT,		// before the ghost entered: not drawn
	SNAP_SAMPLE_AHEAD,		// dated after now, drawn between two records
	SNAP_SAMPLE_EXTRAP,		// ballistic, along its velocity
	SNAP_SAMPLE_EXTRAPVEL,	// a non-player along a fresh wire velocity
	SNAP_SAMPLE_HELDNEW,	// one sample, held
	SNAP_SAMPLE_HELDMOVE,	// held while its last two positions differ
	SNAP_SAMPLE_HELD,		// held at rest
	SNAP_SAMPLE_CARRIED,	// [Doruk-Aksoy] a non-player moving steadily with a wire velocity, as a conveyor carries it
};

// How a dated-ahead attempt ended.
enum
{
	SNAP_AHEAD_NONE,		// not attempted
	SNAP_AHEAD_INTERP,		// drawn between two records
	SNAP_AHEAD_JUMP,		// the pair is too far apart for flight: held
	SNAP_AHEAD_FIRST,		// no position dated at or before now: held
};

// Whether a ballistic gravity sample ran on the law.
enum
{
	SNAP_LAW_NONE,			// not a gravity sample
	SNAP_LAW_USED,			// the law's lookup answered
	SNAP_LAW_NOFN,			// no lookup, or it did not answer: the measured acceleration
};

// What a sample did beyond its pose, for the caller's censuses.
struct SnapSampleOut
{
	int				exit;			// SNAP_SAMPLE_*
	int				ahead;			// SNAP_AHEAD_*
	bool			bCapped;		// a ballistic sample held at the missile cap
	int				law;			// SNAP_LAW_*
	double			lawG;			// the law's gravity, under SNAP_LAW_USED
	bool			bVelCapped;		// the extrapvel exit held at its cap
	bool			bVelCell;		// it kept x/y to their record's rounding cell
	bool			bVelCellEdge;	// and reached the cell's edge
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] How long in ms a ballistic missile is carried past its newest record: the setting,
// at least SNAP_BALLISTIC_CARRY_TICS, or 0 for one that turns it off.
unsigned int ComputeMissileCapMS(int settingMS);
// [Kaori-Chani] And one not flagged ballistic: a homing missile as long, on along its turn, and any
// other, as a monster's charge, CLENT_VELEXTRAP_MS.
unsigned int ComputeVelocityCapMS(bool bHoming, unsigned int missileCapMS);

// [Kaori-Chani] Whether a ghost's flight is over: a death told on `diedTic`, no older than the
// tic of the velocity it holds, and that velocity still a missile's.
bool ComputeFlightOver(bool bDied, int diedTic, int velTic, WORD misc);
// [Kaori-Chani] And its state as such a death left it: no missile, still, with no smoke of its own.
void ComputeFlightEnds(SnapEntityState& st);

// The newest state's pose, unextrapolated.
void ComputePoseFromState(const SnapEntityState& st, SnapGhostPose& out);

// Draws a ballistic ghost dated after now where it was at now, between the
// positions either side, leaving `out` alone unless SNAP_AHEAD_INTERP.
// [Doruk-Aksoy] Its steady motion per game tic from the last three positions, false unless they lie within a quantum of one line at one speed.
bool ComputeSteadyRate(const SnapSampleGhost& g, double& vx, double& vy);

// [Kaori-Chani] Whether an exit draws a ghost past its newest record, which a left one's held
// mirror is not: ballistic, along a wire velocity, or carried.
bool ComputeSampleRunsPast(int exit);
// [Kaori-Chani] Whether a held exit's pose serves atMS too, as it is the same at any moment once
// its ghost has entered, so a second sample there can be skipped.
bool ComputeHeldSampleKeeps(int exit, unsigned int atMS, unsigned int enterMS);

int ComputeAheadPose(const SnapSampleGhost& g, const SnapClockModel& clock,
	unsigned int renderMS, SnapGhostPose& out);

// The ghost's pose at renderMS and the exit that drew it; SNAP_SAMPLE_ABSENT
// sets only the pose's ages and tics.
SnapSampleOut ComputeSample(const SnapSampleGhost& g, const SnapSampleContext& c,
	unsigned int renderMS, SnapGhostPose& out);

// A ballistic ghost whose newest position is dated after now is drawn where it
// was at now: this fraction of the way from an earlier position dated at or
// before now to the next newer one.
double ComputeAheadFraction(double olderDate, double newerDate, double now);

// Cubic Hermite at fraction f between two records `spanTics` apart, with
// positions p0, p1 and velocities v0, v1 a tic.
double ComputeHermite(double p0, double v0, double p1, double v1, double spanTics, double f);

// Whether flight can join two positions `dist` units apart over `spanTics`,
// within twice the faster speed's reach plus 32 units.
bool ComputeFlightJoins(double dist, double speedA, double speedB, double spanTics);

// One definition: the blind-predict and interval censuses bucket the same gaps.
int ComputeTicBucket(int tics);

// [Doruk-Aksoy] The velocity a client keeps for one axis of a pose: its own exact one while that rounds to the wire's quarter-unit step, else the wire's.
fixed_t ComputeHeldVelocity(fixed_t held, fixed_t wire);

// [Kaori-Chani] The same for a player's pawn, but none at once where the wire has none, as the pawn
// a client watches ticks, and what it held on to would move it.
fixed_t ComputePawnVelocity(fixed_t held, fixed_t wire);

// [MGOOOOOO] What of a late record's groups is drawn, those of its place only where no event placed its actor since, as one no newer record brought stands still.
DWORD ComputeLateShown(DWORD groups, int recTic, int eventTic);

// [Kaori-Chani] The record tic to read a missile's path on for `tic`: its place's own from the tic
// `deadTic` its Death began on, as it stopped there and a record can bring the place tics later.
int ComputeDeadPlaceTic(bool bWasMissile, const SnapEntityState& now, int deadTic, int posTic,
	int tic);

// [Kaori-Chani] A ghost's place on its recorded path on record tic `tic`: between the two positions
// about it, past the newest along its velocity from the last tic a record had it there (a missile's
// from its place's own), or there once its flight is over, before the oldest back along that one's
// (c44d16), and on one side of a teleport told between two. With what was heard, one at rest is at
// the older one up to the last tic that came whole before the newer.
// [MGOOOOOO] And up to a tic its end is told for, where the older one leads, by the gravity law for its class.
typedef bool (*SnapLawGravity)(unsigned int classId, fixed_t x, fixed_t y, double& g, bool& bOldZ);
bool ComputeGhostPathAt(const SnapSampleGhost& g, const SnapHeard* pHeard, int tic, fixed_t& x,
	fixed_t& y, fixed_t& z, SnapLawGravity lawGravity = NULL);

// [MGOOOOOO] The tic a record's place is of: that it was told on for one the server leaves places out for, else the record's own, which would have told a newer one.
int ComputePlacedTic(const SnapGhostSample& s);

// [MGOOOOOO] Where a record's velocity leads its actor `tics` past its place, by the gravity law for its class, whose velocity is told `velTics` before that place.
void ComputeLead(const SnapEntityState& s, int tics, int velTics, SnapLawGravity lawGravity, double* at);

// [MGOOOOOO] The index of the newest of a ghost's records whose angle was told by the end of server tic `tic`, which a record of the tic after tells, or of its oldest.
unsigned int ComputeAngleRecord(const SnapGhostSample* hist, unsigned int head, unsigned int count, int tic);

}} // namespace zx::netsnapshot

#endif // __SNAP_SAMPLE_COMPUTE_H__
