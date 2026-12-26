// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Pure rules for a burrowing missile: its path through solid geometry, where it comes out, and where it is on each tic.
#ifndef ZX_BURROW_COMPUTE_H
#define ZX_BURROW_COMPUTE_H

#include <cstddef>
#include <functional>
#include <vector>

namespace zx { namespace burrow {

// [MGOOOOOO] The surfaces a missile may burrow through, one bit each in the order of the CANBURROW* flags.
enum Surface { SURF_None = 0, SURF_Wall = 1, SURF_Floor = 2, SURF_Ceiling = 4, SURF_3DFloor = 8, SURF_All = 15 };

// [MGOOOOOO] A non-vertical plane in map units, z = a*x + b*y + c.
struct Plane { double a = 0, b = 0, c = 0; };

// [MGOOOOOO] The plane's height at a point.
double ComputePlaneZ(const Plane &p, double x, double y);

// [MGOOOOOO] A secplane_t's raw 16.16 a, b, ic and d as a Plane in map units, in double precision so a far point keeps its height.
Plane ComputePlaneFromFixed(double a, double b, double ic, double d);

// [MGOOOOOO] A solid 3D floor in a cell: everything between its bottom and top planes.
struct Slab { Plane bottom, top; };

// [MGOOOOOO] One stretch of the path's straight line seen from above, in one sector or outside the map, from the parameter its centre enters at through a line of this unit normal.
struct Cell
{
	double u0 = 0;
	bool isVoid = false;
	bool sealed = false;
	double nx = 0, ny = 0;
	Plane floor, ceiling;
	bool skyFloor = false, skyCeiling = false;
	std::vector<Slab> slabs;
};

// [MGOOOOOO] The missile at the impact: its bottom centre, its velocity and gravity a tic, and its box.
struct Flight
{
	double x = 0, y = 0, z = 0;
	double vx = 0, vy = 0, vz = 0;
	double gravity = 0;
	double radius = 0, height = 0;
};

// [MGOOOOOO] Its bottom centre after u tics of free flight, as P_ZMovement steps it: a tic moves by velz, then gravity takes its share.
void ComputeFlightPos(const Flight &f, double u, double &x, double &y, double &z);

// [MGOOOOOO] Its velocity after u tics of free flight, which is what it flies on with when it comes out there.
void ComputeFlightVel(const Flight &f, double u, double &vx, double &vy, double &vz);

// [MGOOOOOO] The path's direction of travel at u, its derivative, which with gravity runs half a tic's gravity ahead of the velocity.
void ComputePathSlope(const Flight &f, double u, double &dx, double &dy, double &dz);

// [MGOOOOOO] The length of the path from u1 to u2, negative when u2 is before u1.
double ComputeArcLength(const Flight &f, double u1, double u2);

// [MGOOOOOO] The parameter at which the path has run length past from.
double ComputeParamAtLength(const Flight &f, double from, double length);

// [MGOOOOOO] The real roots of a*u*u + b*u + c, in out, and how many there are.
int ComputeQuadraticRoots(double a, double b, double c, double out[2]);

// [MGOOOOOO] What the box's column at its centre meets: open space, outside the map, a floor, a ceiling or a solid 3D floor.
enum Material { MAT_Open, MAT_Void, MAT_Floor, MAT_Ceiling, MAT_Slab };
Material ComputeMaterial(const Cell &c, double x, double y, double zb, double height);

// [MGOOOOOO] Whether that column lies wholly inside the solid, outside the map, under a floor, over a ceiling or within a solid 3D floor.
bool ComputeWhollyInside(const Cell &c, double x, double y, double zb, double height);

// [MGOOOOOO] A face crossed between two materials: its surface, whether it is burrow-proof, and its unit normal (vertical for a line).
struct Face
{
	int surface = SURF_None;
	bool sealed = false;
	double nx = 0, ny = 0, nz = 0;
};

// [MGOOOOOO] A stretch of the path in one material, wholly inside it or not, with the face crossed at its start (none for the first).
struct Segment
{
	double u0 = 0, u1 = 0;
	Material material = MAT_Open;
	bool wholly = false;
	Face face;
};

// [MGOOOOOO] The path from uMin to uMax cut where the column changes, at each line it crosses and where its bottom or top passes a plane.
std::vector<Segment> ComputeSegments(const Flight &f, const std::vector<Cell> &cells, double uMin, double uMax);

// [MGOOOOOO] The cell the path is in at u: the last that starts at or before it, else the first.
size_t ComputeCellAt(const std::vector<Cell> &cells, double u);

// [MGOOOOOO] Whether the whole box fits the cell's open space at u, its corners clear of the floor, the ceiling and every solid 3D floor.
bool ComputeBoxFits(const Flight &f, const Cell &c, double u);

// [MGOOOOOO] How many tics before its centre crosses a line the box first touches it, and after, it is wholly across; 0 for a plane, whose crossing the column already measures.
double ComputeFaceClearance(const Flight &f, const Face &face);

// [MGOOOOOO] The longest solid a burrow crosses when the author sets no BurrowDistance, and how soon after the impact the face it burrows must touch the box.
enum { TRACE_CAP = 4096 };
const double TOUCH_TICS = 2.0;

// [MGOOOOOO] What the missile asks of a burrow: the surfaces it may pass, the solid it may cross (0 for the cap), how soon the face must touch it, for a re-trace from inside where on the path it is and how much it crossed already, and the map's own word on room at a way out.
struct Request
{
	int surfaces = SURF_None;
	double maxDistance = 0;
	double approach = TOUCH_TICS;
	bool alreadyInside = false;
	double startU = 0;
	double distanceUsed = 0;
	// [MGOOOOOO] Whether the box has room at u by what the cells cannot show (lines beside its path, every sector it overlaps); empty trusts the cells.
	std::function<bool(double u)> roomAt;
};

// [MGOOOOOO] The solid it may still cross: BurrowDistance or the cap, less what it already crossed.
double ComputeBudget(const Request &r);

// [MGOOOOOO] How far along the path the trace must reach: the solid it may cross, the way to it and room past the far face for its box.
double ComputeTraceReach(const Flight &f, const Request &r);

// [MGOOOOOO] A burrow's outcome: nothing solid it touches, refused (a surface it may not pass or a burrow-proof face), no way out in reach, or a tunnel.
enum Outcome { OUT_NothingSolid, OUT_Refused, OUT_DeadEnd, OUT_Tunnel };

// [MGOOOOOO] What a missile stopped by geometry does about it: nothing (it explodes or bounces), a client's wait at the face for the server's word, or a burrow.
enum Entry { ENTRY_None, ENTRY_Hold, ENTRY_Burrow };

// [MGOOOOOO] A planned burrow's entry: a tunnel, or a dead end it may dig, begins; else a client holds a server's missile that does not bounce, as it may see the map a moment apart.
Entry ComputeEntry(Outcome outcome, bool deadEnds, bool authority, bool bounces);

// [MGOOOOOO] The state sub-label a face takes: Wall for a line, Floor for a face under the missile's open side and Ceiling for one over it.
enum Side { SIDE_Wall = 0, SIDE_Floor = 1, SIDE_Ceiling = 2 };

// [MGOOOOOO] A face's side, from whether it is a plane and which way the path runs through it (dz) going in or coming out.
int ComputeFaceSide(const Face &face, double dz, bool leaving);

// [MGOOOOOO] The decided path in path parameters: the entry face, the box wholly in, starting out, wholly out and fitting, and the exit face; a dead end stops at uOut.
struct Plan
{
	Outcome outcome = OUT_NothingSolid;
	int entrySurface = SURF_None, exitSurface = SURF_None;
	int entrySide = SIDE_Wall, exitSide = SIDE_Wall;
	double uEntry = 0, uIn = 0, uOutStart = 0, uOut = 0, uExit = 0;
};

// [MGOOOOOO] Decides the burrow along the cells the path crosses, up to uMax.
Plan ComputeBurrowPath(const Flight &f, const std::vector<Cell> &cells, double uMax, const Request &r);

// [MGOOOOOO] When, in tics from the impact, the box is wholly in, starts out and is wholly out.
struct Timeline { double tIn = 0, tOutStart = 0, tOut = 0; };

// [MGOOOOOO] The plan's timeline: the author's enter and exit times, or flight speed for a time of 0, and flight speed inside.
Timeline ComputeBurrowSchedule(const Plan &p, int enterTics, int exitTics);

// [MGOOOOOO] The path parameter the missile is at t tics after the impact.
double ComputeBurrowStep(const Plan &p, const Timeline &tl, double t);

// [MGOOOOOO] What the missile is doing t tics after the impact: sinking in, inside, coming out, or done.
enum Phase { PHASE_None = 0, PHASE_Entering = 1, PHASE_Inside = 2, PHASE_Emerging = 3 };
Phase ComputeBurrowPhase(const Timeline &tl, double t);

// [MGOOOOOO] How far the centre is past the face it sinks into (or, coming out, short of the face it leaves) along its path, negative on the open side.
double ComputeBurrowDepth(const Flight &f, const Plan &p, Phase phase, double u);

// [MGOOOOOO] Whether the missile walks what it touches in this phase: in every phase of a run, as part of it is in the open sinking in, coming out, or crossing a gap too narrow for it, on the server, which strikes, and on a client only for a ripper, whose rips there are its own as in flight.
bool ComputeBurrowChecksThings(Phase phase, bool authority, bool rips);

// [MGOOOOOO] Whether a mover passes a thing because both are burrowing: wherever two burrowers meet, one of them is inside the solid, and nothing there strikes or is struck.
bool ComputeRunsPass(bool moverBurrows, bool thingBurrows);

// [MGOOOOOO] How far past a face, in tics of the path, a point is taken to be on its far side, as the wire's rounding may put the face a hair short of its line.
const double kFaceNudge = 1.0 / 64;

// [MGOOOOOO] Whether the box's column at its centre has no open part: outside the map, or its height between the floor and ceiling all within solid 3D floors.
bool ComputeEnclosed(const Cell &c, double x, double y, double zb, double height);

// [MGOOOOOO] Where a struck missile explodes: the parameter between its impact and its way out, along the cells its path crosses, at which its box's middle passes nearest the middle (x, y, z) of what it struck with its column not enclosed, a hair into the open when that is at a face, or the nearest of all when no point is open.
double ComputeStrikeParam(const Flight &f, const Plan &p, const std::vector<Cell> &cells, double x, double y, double z);

// [MGOOOOOO] Whether a missile flying f from the open meets, within r.approach tics, a face it does not get through (refused, or a dead end unless deadEnds digs it), where a snapshot mirror must stop as the server's does; false from inside the solid, where the server's is mid-run.
bool ComputeStoppedAhead(const Flight &f, const std::vector<Cell> &cells, double uMax, const Request &r, bool deadEnds);

// [MGOOOOOO] A running burrow as its actor keeps it: the flight and plan it follows, its timeline and time on it, and its RUN_ flags.
struct BurrowRun
{
	Flight flight;
	Plan plan;
	Timeline timeline;
	double t = 0;
	int flags = 0;
};

// [MGOOOOOO] A run's flags: in a Burrow state it entered, in its Burrow.Exit state, its way out checked again, or dying at its dead end.
enum { RUN_InBurrowState = 1, RUN_InExitState = 2, RUN_ExitChecked = 4, RUN_DiesInside = 8 };

// [MGOOOOOO] Whether a run that ends with its missile in the open (out of the solid, or stuck where it struck) puts it back in its Spawn state: a Burrow state took it and no Burrow.Exit state did.
bool ComputeBackToSpawn(int runFlags);

// [MGOOOOOO] A run starting at the impact with this plan and the author's enter and exit times.
BurrowRun ComputeRunStart(const Flight &f, const Plan &p, int enterTics, int exitTics);

// [MGOOOOOO] What a run's current tic asks of its actor: where on the path it is, its phase, whether it is coming out (or came out at once), whether it is done, and its depth.
struct RunTic
{
	double u = 0;
	Phase phase = PHASE_None;
	bool emerging = false;
	bool finished = false;
	double depth = 0;
};
RunTic ComputeRunTic(const BurrowRun &run);

// [MGOOOOOO] Whether a BurrowCount is spent; 0 is unlimited.
bool ComputeBurrowSpent(int burrowCount, int burrowsDone);

// [MGOOOOOO] Whether a +BOUNCEBEFOREBURROW bounce takes an impact before any burrow: one off a surface its bounce flags cover, and not its last of a limited bouncecount (1), which would end it.
bool ComputeBounceGoesFirst(bool bounceBeforeBurrow, bool bouncesOffIt, int bounceCount);

// [MGOOOOOO] The ACS functions' and properties' numbers, which mods compile in.
enum : int { kBurrowProbe = 24090, kBurrowTexture = 24091, kBurrowAbort = 24092 };
enum : int { kAPropBurrowDistance = 57, kAPropBurrowEnterTime = 58, kAPropBurrowExitTime = 59, kAPropBurrowCount = 60 };

// [MGOOOOOO] fua_BurrowProbe's answers other than a thickness, fua_BurrowTexture's faces and fua_BurrowAbort's ways to end.
enum { PROBE_NothingSolid = 0, PROBE_DeadEnd = -1, PROBE_Refused = -2 };
enum { FACE_Entry = 0, FACE_Exit = 1 };
enum { ABORT_DieInside = 0, ABORT_ComeOut = 1 };

// [MGOOOOOO] A probe's flight: the box at (x, y, z) moving a unit a tic along an angle and a pitch in turns, as ACS gives them (pitch down positive).
Flight ComputeProbeFlight(double x, double y, double z, double radius, double height, double angle, double pitch);

// [MGOOOOOO] A probe's request: a face within distance of the box, a solid at most distance thick (0 or past the cap for the cap), on these surfaces.
Request ComputeProbeRequest(double distance, int surfaces);

// [MGOOOOOO] What a probe answers for its plan: the solid's thickness along the path from face to face, or a PROBE_ code.
double ComputeProbeAnswer(const Flight &f, const Plan &p);

// [MGOOOOOO] A run as SVC2_FUATHINGBURROW carries it: each value as raw 16.16, the two faces' surfaces and sides packed a byte each.
struct WireRun
{
	int x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, gravity = 0;
	int outcome = 0, faces = 0, sides = 0;
	int uEntry = 0, uIn = 0, uOutStart = 0, uOut = 0, uExit = 0;
	int tIn = 0, tOutStart = 0, tOut = 0, t = 0;
	int flags = 0;
};

// [MGOOOOOO] A value as the nearest raw 16.16, held to what 32 bits carry.
int ComputeToRaw16(double v);

// [MGOOOOOO] The run for the wire.
WireRun ComputeRunToWire(const BurrowRun &run);

// [MGOOOOOO] The run a client follows from the wire, with its own actor's box.
BurrowRun ComputeRunFromWire(const WireRun &w, double radius, double height);

}} // namespace zx::burrow

#endif // ZX_BURROW_COMPUTE_H
