// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/burrow/burrow.h"

#include "d_player.h"
#include "farchive.h"
#include "network.h"
#include "p_3dfloors.h"
#include "p_local.h"
#include "p_lnspec.h"
#include "r_sky.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace zx { namespace burrow {

static_assert(FUAF_CANBURROWFLOORS == FUAF_CANBURROWWALLS * SURF_Floor && FUAF_CANBURROWCEILINGS == FUAF_CANBURROWWALLS * SURF_Ceiling
	&& FUAF_CANBURROW3DFLOORS == FUAF_CANBURROWWALLS * SURF_3DFloor && FUAF_CANBURROW == FUAF_CANBURROWWALLS * SURF_All,
	"the CANBURROW flags keep zx::burrow::Surface's order");

namespace
{
// [MGOOOOOO] The line the path crosses into a cell and from which side, with the sector it enters (NULL outside the map), so a face can name its texture.
struct Crossing
{
	line_t *line;
	int from;
	sector_t *sector;
};

// [MGOOOOOO] Two ways out nearer than this along the path, a few of the wire's 16.16 steps, are the same one.
const double kSameWayOut = 1.0 / 256;

double Dbl(fixed_t v)
{
	return FIXED2DBL(v);
}

fixed_t Fix(double v)
{
	return fixed_t::FromRaw((int64_t)std::llround(v * 65536.0));
}

Plane PlaneOf(const secplane_t &p)
{
	return ComputePlaneFromFixed((double)p.a, (double)p.b, (double)p.ic, (double)p.d);
}

// [MGOOOOOO] A line no burrow passes: one blocking projectiles or everything, a horizon, or a polyobject's.
bool Sealed(const line_t *ld)
{
	return (ld->flags & (ML_BLOCKPROJECTILE | ML_BLOCKEVERYTHING)) || ld->special == Line_Horizon
		|| (ld->sidedef[0] != NULL && (ld->sidedef[0]->Flags & WALLF_POLYOBJ));
}

Cell CellOf(const sector_t *sec, double u0)
{
	Cell c;
	c.u0 = u0;
	if (sec == NULL)
	{
		c.isVoid = true;
		return c;
	}
	c.floor = PlaneOf(sec->floorplane);
	c.ceiling = PlaneOf(sec->ceilingplane);
	c.skyFloor = sec->GetTexture(sector_t::floor) == skyflatnum;
	c.skyCeiling = sec->GetTexture(sector_t::ceiling) == skyflatnum;
	for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *rover = sec->e->XFloor.ffloors[i];
		if ((rover->flags & FF_EXISTS) && (rover->flags & FF_SOLID))
			c.slabs.push_back({ PlaneOf(*rover->bottom.plane), PlaneOf(*rover->top.plane) });
	}
	return c;
}

// [MGOOOOOO] The cells the path's line crosses from the impact point in sector sec out to uMax: the side a line is crossed into decides the sector, so behind a one-sided line is outside the map.
void BuildCells(fixed_t x, fixed_t y, sector_t *sec, const Flight &f, double uMax, std::vector<Cell> &cells, std::vector<Crossing> &crossings)
{
	cells.assign(1, CellOf(sec, 0));
	crossings.assign(1, Crossing{ NULL, 0, sec });
	const fixed_t dx = Fix(f.vx * uMax), dy = Fix(f.vy * uMax);
	if (dx == 0 && dy == 0)
		return;
	FPathTraverse it(x, y, x + dx, y + dy, PT_ADDLINES);
	intercept_t *in;
	while ((in = it.Next()) != NULL)
	{
		line_t *ld = in->d.line;
		const int from = P_PointOnLineSidePrecise(x, y, ld);
		sector_t *into = (from == 0) ? ld->backsector : ld->frontsector;
		Cell c = CellOf(into, Dbl(in->frac) * uMax);
		const double len = std::sqrt(Dbl(ld->dx) * Dbl(ld->dx) + Dbl(ld->dy) * Dbl(ld->dy));
		if (len > 0)
		{
			c.nx = Dbl(ld->dy) / len;
			c.ny = -Dbl(ld->dx) / len;
		}
		c.sealed = Sealed(ld);
		cells.push_back(c);
		crossings.push_back(Crossing{ ld, from, into });
	}
}

// [MGOOOOOO] The solid 3D floor in a sector whose top (or bottom) lies nearest height z at a point, for the texture of the face the box meets.
const F3DFloor *NearestSlab(const sector_t *sec, double x, double y, double z, bool top)
{
	const F3DFloor *best = NULL;
	double bestDist = 0;
	for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *rover = sec->e->XFloor.ffloors[i];
		if (!(rover->flags & FF_EXISTS) || !(rover->flags & FF_SOLID))
			continue;
		const double dist = std::fabs((top ? rover->top.plane : rover->bottom.plane)->ZatPoint(x, y) - z);
		if (best == NULL || dist < bestDist)
		{
			best = rover;
			bestDist = dist;
		}
	}
	return best;
}

// [MGOOOOOO] The texture a face shows: a plane's flat, a 3D floor side's master line, or the part of a line's side the box meets on the open side.
FTextureID FaceTexture(const Flight &f, const std::vector<Cell> &cells, const std::vector<Crossing> &crossings, int surface, int side, double u, bool leaving)
{
	FTextureID none;
	none.SetNull();
	if (surface == SURF_None)
		return none;
	const size_t k = ComputeCellAt(cells, u);
	double x, y, z;
	ComputeFlightPos(f, u, x, y, z);
	if (side != SIDE_Wall)
	{
		const sector_t *sec = crossings[k].sector;
		const bool floorSide = side == SIDE_Floor;
		if (sec == NULL)
			return none;
		if (surface != SURF_3DFloor)
			return sec->GetTexture(floorSide ? sector_t::floor : sector_t::ceiling);
		const F3DFloor *rover = NearestSlab(sec, x, y, floorSide ? z : z + f.height, floorSide);
		return rover != NULL ? *(floorSide ? rover->top.texture : rover->bottom.texture) : none;
	}
	const Crossing &cr = crossings[k];
	if (cr.line == NULL)
		return none;
	const sector_t *solid = leaving ? crossings[k - 1].sector : cr.sector;
	if (surface == SURF_3DFloor && solid != NULL)
	{
		const F3DFloor *rover = NearestSlab(solid, x, y, z + f.height / 2, true);
		if (rover != NULL && rover->master != NULL && rover->master->sidedef[0] != NULL)
			return rover->master->sidedef[0]->GetTexture(side_t::mid);
	}
	const side_t *sd = cr.line->sidedef[leaving ? 1 - cr.from : cr.from];
	if (sd == NULL)
		return none;
	int part = side_t::mid;
	if (solid != NULL && solid->floorplane.ZatPoint(x, y) > z)
		part = side_t::bottom;
	else if (solid != NULL && solid->ceilingplane.ZatPoint(x, y) < z + f.height)
		part = side_t::top;
	return sd->GetTexture(part);
}

// [MGOOOOOO] The missile at the impact, which features/plane-impact puts where it first touched a floor or ceiling, its box put back between them where that spot was refused.
Flight FlightOf(const AActor *mo)
{
	Flight f;
	f.x = Dbl(mo->x);
	f.y = Dbl(mo->y);
	f.radius = Dbl(mo->radius);
	f.height = Dbl(mo->height);
	f.z = std::max(Dbl(mo->floorz), std::min(Dbl(mo->z), Dbl(mo->ceilingz) - f.height));
	f.vx = Dbl(mo->velx);
	f.vy = Dbl(mo->vely);
	f.vz = Dbl(mo->velz);
	f.gravity = (mo->fua_flags & FUAF_BURROWGRAVITY) ? Dbl(mo->GetGravity()) : 0;
	return f;
}

// [MGOOOOOO] Whether this machine decides the missile's burrow: offline, the server, or a client for its own client-side missile.
bool Authority(const AActor *mo)
{
	return !zx::net::InClientMode() || NETWORK_IsActorClientHandled(mo);
}

// [MGOOOOOO] Puts the missile at u on its path, its velocity the step it took there so it is drawn moving.
void Place(AActor *mo, const Flight &f, double u)
{
	double x, y, z;
	ComputeFlightPos(f, u, x, y, z);
	const fixed_t nx = Fix(x), ny = Fix(y), nz = Fix(z);
	mo->velx = nx - mo->x;
	mo->vely = ny - mo->y;
	mo->velz = nz - mo->z;
	mo->SetOrigin(nx, ny, nz);
}

// [MGOOOOOO] What DECORATE and ACS read of the run this tic.
void Show(ZxActorExt &ext, const RunTic &rt)
{
	ext.BurrowPhase = rt.phase;
	ext.BurrowDepth = Fix(rt.depth);
	ext.BurrowSurface = (rt.phase == PHASE_None) ? SURF_None : (rt.phase == PHASE_Emerging) ? ext.BurrowRun.plan.exitSurface : ext.BurrowRun.plan.entrySurface;
}

void Clear(ZxActorExt &ext)
{
	ext.BurrowRun = BurrowRun();
	ext.BurrowPhase = PHASE_None;
	ext.BurrowDepth = 0;
	ext.BurrowSurface = SURF_None;
}

// [MGOOOOOO] Puts the missile in its Burrow state for the face it sinks into, or in Burrow.Exit for the face it leaves when it has one: false when the state ended it.
bool EnterState(AActor *mo, bool exiting)
{
	static const FName sides[] = { NAME_Wall, NAME_Floor, NAME_Ceiling };
	const Plan &p = mo->Ext().BurrowRun.plan;
	FState *state;
	if (exiting)
	{
		// [MGOOOOOO] Burrow.Exit.<side> exactly, else Burrow.Exit exactly, never the bare Burrow state.
		FName names[] = { NAME_Burrow, NAME_Exit, sides[p.exitSide] };
		state = mo->FindState(3, names, true);
		if (state == NULL)
			state = mo->FindState(2, names, true);
	}
	else
	{
		FName names[] = { NAME_Burrow, sides[p.entrySide] };
		state = mo->FindState(2, names);
	}
	if (state == NULL)
		return true;
	mo->ExtW().BurrowRun.flags |= exiting ? RUN_InExitState : RUN_InBurrowState;
	mo->SetState(state);
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

// [MGOOOOOO] Starts a run on this plan, at the impact or (a re-trace) where the missile already is inside, and shows it.
void Start(AActor *mo, const Flight &f, const Plan &p, bool retrace, FTextureID entryTex, FTextureID exitTex)
{
	ZxActorExt &ext = mo->ExtW();
	const int kept = retrace ? (ext.BurrowRun.flags & RUN_InBurrowState) : 0;
	BurrowRun run = ComputeRunStart(f, p, retrace ? 0 : ext.BurrowEnterTime, ext.BurrowExitTime);
	run.flags = kept;
	if (retrace)
		run.t = run.timeline.tIn;
	else
	{
		ext.BurrowsDone++;
		ext.BurrowEntryTexture = entryTex;
	}
	// [MGOOOOOO] Rounded as the wire rounds it, so a client rebuilding the run from the server's record steps the very same path.
	ext.BurrowRun = ComputeRunFromWire(ComputeRunToWire(run), f.radius, f.height);
	ext.BurrowExitTexture = exitTex;
	double x, y, z;
	ComputeFlightPos(f, p.uOut, x, y, z);
	ext.BurrowExitX = Fix(x);
	ext.BurrowExitY = Fix(y);
	ext.BurrowExitZ = Fix(z);
	Place(mo, ext.BurrowRun.flight, ComputeBurrowStep(ext.BurrowRun.plan, ext.BurrowRun.timeline, ext.BurrowRun.t));
	mo->velx = mo->vely = mo->velz = 0;
	Show(ext, ComputeRunTic(ext.BurrowRun));
	zx::netreplication::SendThingBurrow(mo, -1);
	if (!retrace)
		EnterState(mo, false);
}

// [MGOOOOOO] A client's hold: a run refused, so it stays at the face, its velocity spent, until the server's burrow or explosion replaces it.
void Hold(AActor *mo, const Flight &f)
{
	ZxActorExt &ext = mo->ExtW();
	ext.BurrowRun = BurrowRun();
	ext.BurrowRun.flight = f;
	ext.BurrowRun.plan.outcome = OUT_Refused;
	Place(mo, f, 0);
	mo->velx = mo->vely = mo->velz = 0;
}

// [MGOOOOOO] Ends a burrow at its dead end, or wherever its way out is gone: the missile explodes there, into Burrow.DeadEnd when it has one.
void DieInside(AActor *mo)
{
	mo->ExtW().BurrowRun.flags |= RUN_DiesInside;
	// [MGOOOOOO] Clients hear of it before the explosion, so their copies die inside and stay buried too.
	zx::netreplication::SendThingBurrow(mo, -1);
	P_ExplodeMissile(mo, NULL, NULL);
}

// [MGOOOOOO] Ends the run where the missile is, its Burrow.Exit state entered if it never was and its Spawn state back if a Burrow state took it and no exit state did.
void EndRun(AActor *mo)
{
	ZxActorExt &ext = mo->ExtW();
	if (ext.BurrowRun.plan.outcome == OUT_Tunnel && !(ext.BurrowRun.flags & RUN_ExitChecked))
	{
		ext.BurrowRun.flags |= RUN_ExitChecked;
		if (!EnterState(mo, true))
			return;
	}
	const int flags = ext.BurrowRun.flags;
	Clear(ext);
	if (ComputeBackToSpawn(flags))
		mo->SetState(mo->SpawnState);
}

// [MGOOOOOO] Out of the solid: the missile flies on from its way out with the velocity it would have there, back in its Spawn state if a Burrow state took it and no Burrow.Exit did.
void Finish(AActor *mo)
{
	ZxActorExt &ext = mo->ExtW();
	const BurrowRun run = ext.BurrowRun;
	Place(mo, run.flight, run.plan.uOut);
	double vx, vy, vz;
	ComputeFlightVel(run.flight, run.plan.uOut, vx, vy, vz);
	mo->velx = Fix(vx);
	mo->vely = Fix(vy);
	mo->velz = Fix(vz);
	Clear(ext);
	// [MGOOOOOO] The cleared run first, which ends a client's own however far behind it runs, then the place it came out at.
	zx::netreplication::SendThingBurrow(mo, -1);
	zx::netreplication::SendBurrowedOut(mo);
	if (ComputeBackToSpawn(run.flags))
		mo->SetState(mo->SpawnState);
}

// [MGOOOOOO] The part of the missile in the open meets what it touches, as a flying missile would, a rip entering its Rip state, and on the server a strike explodes it at the point of its run nearest what it struck where its column is not enclosed: true when it exploded or its Rip state destroyed it.
bool Strike(AActor *mo, bool authority)
{
	FCheckPosition tm(!!(mo->flags2 & MF2_RIP));
	mo->BlockingMobj = NULL;
	if (P_CheckPosition(mo, mo->x, mo->y, tm, true) || mo->BlockingMobj == NULL || !authority)
		return P_EnterRipState(mo, tm);
	AActor *hit = mo->BlockingMobj;
	const BurrowRun &run = mo->Ext().BurrowRun;
	const fixed_t x = Fix(run.flight.x), y = Fix(run.flight.y);
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	BuildCells(x, y, P_PointInSector(x, y), run.flight, run.plan.uOut, cells, crossings);
	Place(mo, run.flight, ComputeStrikeParam(run.flight, run.plan, cells, Dbl(hit->x), Dbl(hit->y), Dbl(hit->z) + Dbl(hit->height) / 2));
	if ((mo->STFlags & STFL_EXPLODEONDEATH) == false)
		PLAYER_CheckStruckPlayer(mo->target);
	P_ExplodeMissile(mo, NULL, hit);
	return true;
}

// [MGOOOOOO] Whether the box has room at u on the map itself: no line in the way and its box between the floor and ceiling of every sector it overlaps, actors aside, leaving the actor as it was.
bool RoomAt(AActor *mo, const Flight &f, double u)
{
	double x, y, z;
	ComputeFlightPos(f, u, x, y, z);
	const fixed_t oldz = mo->z;
	const ActorFlags2 oldflags2 = mo->flags2;
	line_t *const oldLine = mo->BlockingLine;
	AActor *const oldMobj = mo->BlockingMobj;
	mo->z = Fix(z);
	mo->flags2 |= MF2_THRUACTORS;
	FCheckPosition tm;
	const bool clear = P_CheckPosition(mo, Fix(x), Fix(y), tm, false);
	mo->flags2 = oldflags2;
	mo->z = oldz;
	mo->BlockingLine = oldLine;
	mo->BlockingMobj = oldMobj;
	return clear && tm.floorz <= Fix(z) && Fix(z) + mo->height <= tm.ceilingz;
}

// [MGOOOOOO] The map's word on room for this missile's box along f, for the search for a way out.
std::function<bool(double)> RoomAlong(AActor *mo, const Flight &f)
{
	return [mo, f](double u) { return RoomAt(mo, f, u); };
}

// [MGOOOOOO] Whether the way out still has room for the box, as a door or lift may have closed it since.
bool ExitFits(AActor *mo, const BurrowRun &run)
{
	return RoomAt(mo, run.flight, run.plan.uOut);
}

// [MGOOOOOO] The same path walked again from where it is inside, when its way out closed (a door, a lift): on to the next way out, or it dies there.
bool Retrace(AActor *mo, double u)
{
	ZxActorExt &ext = mo->ExtW();
	const BurrowRun run = ext.BurrowRun;
	Place(mo, run.flight, u);
	Request r;
	r.surfaces = Surfaces(mo);
	r.maxDistance = Dbl(ext.BurrowDistance);
	r.alreadyInside = true;
	r.startU = u;
	r.distanceUsed = std::max(0.0, ComputeArcLength(run.flight, run.plan.uEntry, u));
	r.roomAt = RoomAlong(mo, run.flight);
	const double uMax = ComputeTraceReach(run.flight, r);
	const fixed_t x = Fix(run.flight.x), y = Fix(run.flight.y);
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	BuildCells(x, y, P_PointInSector(x, y), run.flight, uMax, cells, crossings);
	Plan p = ComputeBurrowPath(run.flight, cells, uMax, r);
	// [MGOOOOOO] The way out it just found shut again would only send it back here every tic, so that is the end of it too.
	if (p.outcome != OUT_Tunnel || std::fabs(p.uOut - run.plan.uOut) < kSameWayOut)
	{
		DieInside(mo);
		return false;
	}
	p.uEntry = run.plan.uEntry;
	p.entrySurface = run.plan.entrySurface;
	p.entrySide = run.plan.entrySide;
	Start(mo, run.flight, p, true, ext.BurrowEntryTexture, FaceTexture(run.flight, cells, crossings, p.exitSurface, p.exitSide, p.uExit, true));
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

// [MGOOOOOO] The run's two faces' textures, traced on this machine, as a client learns a burrow from the server's run.
void TraceTextures(ZxActorExt &ext)
{
	// [MGOOOOOO] Past each face by a hair, as the wire's rounding may put the face a hair short of the line this trace crosses there.
	const double nudge = kFaceNudge;
	const BurrowRun &run = ext.BurrowRun;
	const fixed_t x = Fix(run.flight.x), y = Fix(run.flight.y);
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	BuildCells(x, y, P_PointInSector(x, y), run.flight, std::max(run.plan.uExit, run.plan.uOut) + 1, cells, crossings);
	ext.BurrowEntryTexture = FaceTexture(run.flight, cells, crossings, run.plan.entrySurface, run.plan.entrySide, run.plan.uEntry + nudge, false);
	ext.BurrowExitTexture = FaceTexture(run.flight, cells, crossings, run.plan.exitSurface, run.plan.exitSide, run.plan.uExit + nudge, true);
}

// [MGOOOOOO] What a missile stopped by geometry sees ahead: its flight, the cells and lines that crosses, and the burrow planned through them.
struct Look
{
	Flight flight;
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	Plan plan;
};

// [MGOOOOOO] Looks ahead from where the missile is, and says what it does about it (ComputeEntry).
Entry LookAhead(AActor *mo, Look &l)
{
	const int surfaces = Surfaces(mo);
	if (!(mo->flags & MF_MISSILE) || (mo->flags & MF_NOCLIP) || surfaces == SURF_None)
		return ENTRY_None;
	const ZxActorExt &ext = mo->Ext();
	if (ComputeBurrowSpent(ext.BurrowCount, ext.BurrowsDone))
		return ENTRY_None;
	l.flight = FlightOf(mo);
	Request r;
	r.surfaces = surfaces;
	r.maxDistance = Dbl(ext.BurrowDistance);
	r.roomAt = RoomAlong(mo, l.flight);
	const double uMax = ComputeTraceReach(l.flight, r);
	BuildCells(mo->x, mo->y, mo->Sector, l.flight, uMax, l.cells, l.crossings);
	l.plan = ComputeBurrowPath(l.flight, l.cells, uMax, r);
	return ComputeEntry(l.plan.outcome, (mo->fua_flags & FUAF_BURROWDEADENDS) != 0, Authority(mo), mo->BounceFlags != 0);
}
} // namespace

int Surfaces(const AActor *mo)
{
	return (mo->fua_flags / FUAF_CANBURROWWALLS) & SURF_All;
}

bool TryBegin(AActor *mo)
{
	Look l;
	const Entry entry = LookAhead(mo, l);
	if (entry == ENTRY_Hold)
		Hold(mo, l.flight);
	else if (entry == ENTRY_Burrow)
		Start(mo, l.flight, l.plan, false, FaceTexture(l.flight, l.cells, l.crossings, l.plan.entrySurface, l.plan.entrySide, l.plan.uEntry, false),
			FaceTexture(l.flight, l.cells, l.crossings, l.plan.exitSurface, l.plan.exitSide, l.plan.uExit, true));
	return entry != ENTRY_None;
}

bool WouldBegin(AActor *mo)
{
	Look l;
	return LookAhead(mo, l) != ENTRY_None;
}

bool BounceFirst(const AActor *mo, int bounceSurfaces)
{
	return ComputeBounceGoesFirst(!!(mo->fua_flags & FUAF_BOUNCEBEFOREBURROW), (mo->BounceFlags & bounceSurfaces) != 0, mo->bouncecount);
}

bool Tick(AActor *mo)
{
	ZxActorExt &ext = mo->ExtW();
	BurrowRun &run = ext.BurrowRun;
	run.t += 1;
	const RunTic rt = ComputeRunTic(run);
	const bool authority = Authority(mo);
	// [MGOOOOOO] The first tic it starts out, its way out is checked again and its Burrow.Exit state, if any, entered.
	const bool startsOut = rt.emerging && !(run.flags & RUN_ExitChecked);
	if (startsOut)
	{
		run.flags |= RUN_ExitChecked;
		if (authority && !ExitFits(mo, run))
			return Retrace(mo, std::min(rt.u, run.plan.uOutStart));
	}
	Place(mo, run.flight, rt.u);
	Show(ext, rt);
	if (ComputeBurrowChecksThings(rt.phase, authority, (mo->flags2 & MF2_RIP) != 0) && Strike(mo, authority))
		return !(mo->ObjectFlags & OF_EuthanizeMe);
	if (startsOut && !EnterState(mo, true))
		return false;
	if (rt.finished && run.plan.outcome == OUT_Tunnel)
		Finish(mo);
	else if (rt.finished && run.plan.outcome == OUT_DeadEnd && authority)
		DieInside(mo);
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

void ApplyFromServer(AActor *mo, const WireRun &w)
{
	if (mo == NULL || !(mo->flags & MF_MISSILE))
		return;
	// [MGOOOOOO] No run is the server's word that its missile came out: this client's ends now, wherever it got to, and the exact move after it places the missile.
	if (w.outcome == OUT_NothingSolid)
	{
		if (Running(mo))
			EndRun(mo);
		return;
	}
	ZxActorExt &ext = mo->ExtW();
	// [MGOOOOOO] A burrow this client already foresaw keeps the states it entered, so none runs twice; one it held at the face, or never saw, starts here.
	const bool foresaw = Running(mo) && ext.BurrowRun.plan.outcome != OUT_Refused;
	const int kept = foresaw ? (ext.BurrowRun.flags & (RUN_InBurrowState | RUN_InExitState | RUN_ExitChecked)) : 0;
	ext.BurrowRun = ComputeRunFromWire(w, Dbl(mo->radius), Dbl(mo->height));
	ext.BurrowRun.flags = kept | (w.flags & RUN_DiesInside);
	const bool fresh = !foresaw && ext.BurrowRun.t == 0;
	if (fresh)
		ext.BurrowsDone++;
	TraceTextures(ext);
	double x, y, z;
	ComputeFlightPos(ext.BurrowRun.flight, ext.BurrowRun.plan.uOut, x, y, z);
	ext.BurrowExitX = Fix(x);
	ext.BurrowExitY = Fix(y);
	ext.BurrowExitZ = Fix(z);
	const RunTic rt = ComputeRunTic(ext.BurrowRun);
	Place(mo, ext.BurrowRun.flight, rt.u);
	mo->velx = mo->vely = mo->velz = 0;
	Show(ext, rt);
	if (fresh)
		EnterState(mo, false);
}

void SendToJoiner(AActor *mo, int client)
{
	if (Running(mo))
		zx::netreplication::SendThingBurrow(mo, client);
}

FState *EndForExplosion(AActor *mo)
{
	if (!Running(mo))
		return NULL;
	const bool inside = (mo->Ext().BurrowRun.flags & RUN_DiesInside) != 0;
	Clear(mo->ExtW());
	if (!inside)
		return NULL;
	mo->ExtW().BurrowRun.flags = RUN_DiesInside;
	FName names[] = { NAME_Burrow, NAME_DeadEnd };
	return mo->FindState(2, names, true);
}

bool EndForStick(AActor *mo)
{
	if (!Running(mo))
		return true;
	const int flags = mo->Ext().BurrowRun.flags;
	Clear(mo->ExtW());
	if (ComputeBackToSpawn(flags))
		mo->SetState(mo->SpawnState);
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

void SerializeRun(FArchive &arc, AActor *mo)
{
	BurrowRun run = mo->Ext().BurrowRun;
	int outcome = run.plan.outcome;
	arc << run.flight.x << run.flight.y << run.flight.z << run.flight.vx << run.flight.vy << run.flight.vz << run.flight.gravity
		<< run.flight.radius << run.flight.height
		<< outcome << run.plan.entrySurface << run.plan.exitSurface << run.plan.entrySide << run.plan.exitSide
		<< run.plan.uEntry << run.plan.uIn << run.plan.uOutStart << run.plan.uOut << run.plan.uExit
		<< run.timeline.tIn << run.timeline.tOutStart << run.timeline.tOut << run.t << run.flags;
	run.plan.outcome = (Outcome)outcome;
	if (arc.IsLoading() && (outcome != OUT_NothingSolid || run.flags != 0 || mo->Ext().BurrowRun.plan.outcome != OUT_NothingSolid))
		mo->ExtW().BurrowRun = run;
}

double Probe(AActor *mo, double distance, double angle, double pitch, int surfaces)
{
	const double height = Dbl(mo->height);
	const double z = std::max(Dbl(mo->floorz), std::min(Dbl(mo->z), Dbl(mo->ceilingz) - height));
	const Flight f = ComputeProbeFlight(Dbl(mo->x), Dbl(mo->y), z, Dbl(mo->radius), height, angle, pitch);
	Request r = ComputeProbeRequest(distance, surfaces);
	r.roomAt = RoomAlong(mo, f);
	const double uMax = ComputeTraceReach(f, r);
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	BuildCells(mo->x, mo->y, mo->Sector, f, uMax, cells, crossings);
	return ComputeProbeAnswer(f, ComputeBurrowPath(f, cells, uMax, r));
}

// [MGOOOOOO] A snapshot mirror's flight from pos at vel: whether it meets, within tics, a face its missile does not get through, read from the hidden legacy copy's count and properties below level 3 (ComputeStoppedAhead).
static bool MirrorStopsAhead(AActor *mirror, const fixed_t pos[3], const fixed_t vel[3], double tics)
{
	const AActor *behind = zx::netsnapshot::ActorBehindMirror(mirror);
	const ZxActorExt &ext = (behind != NULL ? behind : mirror)->Ext();
	Flight f = FlightOf(mirror);
	f.x = Dbl(pos[0]);
	f.y = Dbl(pos[1]);
	f.z = Dbl(pos[2]);
	f.vx = Dbl(vel[0]);
	f.vy = Dbl(vel[1]);
	f.vz = Dbl(vel[2]);
	Request r;
	r.surfaces = ComputeBurrowSpent(ext.BurrowCount, ext.BurrowsDone) ? SURF_None : Surfaces(mirror);
	r.maxDistance = Dbl(ext.BurrowDistance);
	r.approach = tics;
	r.roomAt = RoomAlong(mirror, f);
	const double uMax = ComputeTraceReach(f, r);
	std::vector<Cell> cells;
	std::vector<Crossing> crossings;
	BuildCells(pos[0], pos[1], P_PointInSector(pos[0], pos[1]), f, uMax, cells, crossings);
	// [Kaori-Chani] A flight that first meets a one-sided line from behind starts outside the map,
	// mid-burrow, whatever sector its point falls in.
	if (crossings.size() > 1 && crossings[1].from != 0 && crossings[1].line->backsector == NULL)
		cells[0] = CellOf(NULL, 0);
	return ComputeStoppedAhead(f, cells, uMax, r, (mirror->fua_flags & FUAF_BURROWDEADENDS) != 0);
}

// [MGOOOOOO] net-snapshot asks this of a burrowing mirror's flight, so it need not know burrow.
static const bool s_stopsMirrors = (zx::netsnapshot::SetMirrorStopsAhead(&MirrorStopsAhead), true);

FTextureID TextureOf(const AActor *mo, int face)
{
	return (face == FACE_Exit) ? mo->Ext().BurrowExitTexture : mo->Ext().BurrowEntryTexture;
}

bool Abort(AActor *mo, int how)
{
	if (!Running(mo) || !Authority(mo))
		return false;
	BurrowRun &run = mo->ExtW().BurrowRun;
	if (how != ABORT_ComeOut || run.plan.outcome != OUT_Tunnel)
	{
		DieInside(mo);
		return true;
	}
	// [MGOOOOOO] Out at once, as at the end of its way out: the way checked again if it was not yet, its Burrow.Exit state entered, then flying on.
	if (!(run.flags & RUN_ExitChecked))
	{
		run.flags |= RUN_ExitChecked;
		if (!ExitFits(mo, run))
		{
			DieInside(mo);
			return true;
		}
		if (!EnterState(mo, true))
			return true;
	}
	if (Running(mo))
		Finish(mo);
	return true;
}

int GetProperty(const AActor *mo, int property)
{
	const ZxActorExt &ext = mo->Ext();
	switch (property)
	{
	case kAPropBurrowDistance: return (int)ext.BurrowDistance;
	case kAPropBurrowEnterTime: return ext.BurrowEnterTime;
	case kAPropBurrowExitTime: return ext.BurrowExitTime;
	case kAPropBurrowCount: return ext.BurrowCount;
	default: return 0;
	}
}

void SetProperty(AActor *mo, int property, int value)
{
	value = std::max(value, 0);
	if (GetProperty(mo, property) == value)
		return;
	switch (property)
	{
	case kAPropBurrowDistance: mo->SetExt(&ZxActorExt::BurrowDistance, fixed_t::FromRaw(value)); break;
	case kAPropBurrowEnterTime: mo->SetExt(&ZxActorExt::BurrowEnterTime, value); break;
	case kAPropBurrowExitTime: mo->SetExt(&ZxActorExt::BurrowExitTime, value); break;
	case kAPropBurrowCount: mo->SetExt(&ZxActorExt::BurrowCount, value); break;
	default: return;
	}
	zx::netreplication::SendThingProperty(mo, property);
}

}} // namespace zx::burrow
