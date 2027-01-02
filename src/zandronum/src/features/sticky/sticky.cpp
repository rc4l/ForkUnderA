// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/sticky/sticky.h"

#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "deathmatch.h"
#include "network.h"
#include "p_3dfloors.h"
#include "p_local.h"
#include "po_man.h"
#include "features/burrow/burrow.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"
#include "features/own-eye/computation/owneye_compute.h"
#include "features/reverse-gravity/reversegravity.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace sticky {

static_assert(FUAF_STICKTOFLOORS == FUAF_STICKTOWALLS * SURF_Floor && FUAF_STICKTOCEILINGS == FUAF_STICKTOWALLS * SURF_Ceiling
	&& FUAF_STICKTOACTORS == FUAF_STICKTOWALLS * SURF_Actor && FUAF_STICKY == FUAF_STICKTOWALLS * SURF_All,
	"the STICKTO flags keep zx::sticky::Surface's order");

namespace
{
// [MGOOOOOO] Every actor a stick holds, for the end-of-tic pass.
std::vector<AActor *> g_stuck;

// [MGOOOOOO] The actor whose own movement (or spawn) is running, so its explosions are impacts, and the line its spawn ran into.
AActor *g_impactOf = NULL;
bool g_impactAtSpawn = false;
line_t *g_impactLine = NULL;

// [MGOOOOOO] Whether a respawn's pointer substitution is running (RespawnScope).
bool g_respawning = false;

// [MGOOOOOO] The end-of-tic pass's number, which each actor it placed keeps.
int g_pass = 0;

// [MGOOOOOO] How near a plane must lie to the floor or ceiling a missile came to rest against to be the one it stuck to.
const double kOnPlane = 1.0;

double Dbl(fixed_t v)
{
	return FIXED2DBL(v);
}

fixed_t Fix(double v)
{
	return fixed_t::FromRaw((int64_t)std::llround(v * 65536.0));
}

double Radians(angle_t a)
{
	return a * (6.283185307179586476925286766559 / 4294967296.0);
}

angle_t Bam(double radians)
{
	return (angle_t)(int64_t)std::llround(radians * (4294967296.0 / 6.283185307179586476925286766559));
}

Vec PosOf(const AActor *a)
{
	Vec v;
	v.x = Dbl(a->x);
	v.y = Dbl(a->y);
	v.z = Dbl(a->z);
	return v;
}

Vec PrevOf(const AActor *a)
{
	Vec v;
	v.x = Dbl(a->PrevX);
	v.y = Dbl(a->PrevY);
	v.z = Dbl(a->PrevZ);
	return v;
}

// [Doruk-Aksoy] The offset a stick keeps from its anchor.
Vec KeptOffset(const ZxActorExt &e)
{
	Vec v;
	v.x = Dbl(e.StuckOffsetX);
	v.y = Dbl(e.StuckOffsetY);
	v.z = Dbl(e.StuckOffsetZ);
	return v;
}

// [MGOOOOOO] The z a stick's offset is from, read off pose (its host, or the mirror drawing it) at z: that z, or for a host hung by reversed gravity the one its feet give at the height the offset goes with, so what rides it keeps to its feet as it crouches, morphs or dies.
fixed_t HostZ(const ZxActorExt &e, const AActor *pose, fixed_t z)
{
	return zx::reversegravity::FeetKeptZ(e.StickHost, z, pose->height, e.StickHostHeight);
}

// [MGOOOOOO] Where an actor host's pose holds a stick, now and a tic ago.
Vec HostPosOf(const ZxActorExt &e, const AActor *pose)
{
	Vec v = PosOf(pose);
	v.z = Dbl(HostZ(e, pose, pose->z));
	return v;
}

Vec HostPrevOf(const ZxActorExt &e, const AActor *pose)
{
	Vec v = PrevOf(pose);
	v.z = Dbl(HostZ(e, pose, pose->PrevZ));
	return v;
}

// [MGOOOOOO] The kept offset, which scripts read from its host's z, goes with the host's height as it is now.
void KeepOffset(ZxActorExt &e)
{
	const AActor *h = (e.StickAnchor == ANCHOR_Actor) ? (const AActor *)e.StickHost : NULL;
	if (h == NULL)
		return;
	e.StuckOffsetZ += HostZ(e, h, h->z) - h->z;
	e.StickHostHeight = h->height;
}

bool IsMirror(const AActor *a)
{
	return (a->NetworkFlags & NETFL_MIRROR) != 0;
}

bool IsHidden(const AActor *a)
{
	return (a->STFlags & STFL_SNAPGHOSTHIDDEN) != 0;
}

// [Doruk-Aksoy] The snapshot mirror drawing a, when a is a legacy copy hidden behind one.
AActor *MirrorOf(const AActor *a)
{
	return (IsHidden(a) && a->NetID != 0) ? zx::netsnapshot::MirrorForNetID(a->NetID, false) : NULL;
}

int Surfaces(const AActor *mo)
{
	return (mo->fua_flags / FUAF_STICKTOWALLS) & SURF_All;
}

// [MGOOOOOO] Whether this machine decides the actor's stick: offline, the server, or a client for its own client-side actor.
bool Authority(const AActor *mo)
{
	return !zx::net::InClientMode() || NETWORK_IsActorClientHandled(mo);
}

// [MGOOOOOO] A server tells its clients of a stick now, or at the tic's end when it began at a spawn its caller has yet to send.
void Send(AActor *mo)
{
	if (!zx::net::IsServer())
		return;
	if (g_impactAtSpawn && g_impactOf == mo)
		mo->ExtW().StickFlags |= STICK_SendPending;
	else
		zx::netreplication::SendThingStick(mo, WireOf(mo), -1);
}

// [MGOOOOOO] A server tells its clients an actor was let go, with Stick.Lost's flag when its host was lost, then where it is.
void SendRelease(AActor *mo, bool lost)
{
	WireStick w;
	w.flags = lost ? STICK_Lost : 0;
	zx::netreplication::SendThingStick(mo, w, -1);
	if (!lost)
		zx::netreplication::SendUnstuck(mo);
}

// [MGOOOOOO] The host a client's copy rides, the actor holding the net id or a snapshot mirror standing in for it.
AActor *HostFor(int netId)
{
	return netId > 0 ? zx::netsnapshot::ActorForNetID(unsigned(netId)) : NULL;
}

// [MGOOOOOO] A client's stick takes its host: an offset sent from the top of one that hangs becomes the one from its z, at the height this client holds it at.
void TakeHost(ZxActorExt &e, AActor *host)
{
	e.StickHost = host;
	if (e.StickFlags & STICK_Ceiling)
		e.StuckOffsetZ += host->height;
	e.StickHostHeight = host->height;
	e.StickFlags &= ~(STICK_HostPending | STICK_Ceiling);
	host->SetExt(&ZxActorExt::StuckCount, host->Ext().StuckCount + 1);
}

// [MGOOOOOO] A client's copy whose host had not arrived takes it once it has.
void ResolveHost(AActor *mo)
{
	ZxActorExt &e = mo->ExtW();
	AActor *host = HostFor(e.StickRef);
	if (host != NULL)
		TakeHost(e, host);
}

// [MGOOOOOO] The plane a plane anchor rides, NULL when its sector is out of range.
const secplane_t *PlaneOf(const ZxActorExt &e)
{
	if (e.StickRef < 0 || e.StickRef >= numsectors)
		return NULL;
	sector_t *sec = &sectors[e.StickRef];
	return (e.StickFlags & STICK_Ceiling) ? &sec->ceilingplane : &sec->floorplane;
}

// [MGOOOOOO] The polyobject whose line this is, NULL for none.
FPolyObj *PolyOf(const line_t *line)
{
	if (line->sidedef[0] == NULL || !(line->sidedef[0]->Flags & WALLF_POLYOBJ))
		return NULL;
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		for (unsigned j = 0; j < polyobjs[i].Linedefs.Size(); j++)
		{
			if (polyobjs[i].Linedefs[j] == line)
				return &polyobjs[i];
		}
	}
	return NULL;
}

// [MGOOOOOO] Where its anchor stands this tic and the way it faces, with an actor host's place a tic ago: false when there is nothing to read (a host gone).
bool HostPose(const AActor *mo, Vec &host, angle_t &angle, Vec &prev, bool drawn = true)
{
	const ZxActorExt &e = mo->Ext();
	host = Vec();
	prev = Vec();
	angle = 0;
	switch (e.StickAnchor)
	{
	case ANCHOR_Actor:
	{
		const AActor *h = e.StickHost;
		if (h == NULL)
			return false;
		// [Doruk-Aksoy] One drawn as itself rides the mirror a hidden host is drawn as, not the copy nobody sees.
		AActor *const mirror = MirrorOf(h);
		if (drawn && ComputeDrawnHost(IsMirror(mo), IsHidden(mo), IsMirror(h), false, IsHidden(h), mirror != NULL) == DRAWN_HostMirror)
			h = mirror;
		host = HostPosOf(e, h);
		prev = HostPrevOf(e, h);
		angle = h->angle;
		return true;
	}
	case ANCHOR_Static:
		return true;
	case ANCHOR_Plane:
	{
		// [MGOOOOOO] A plane anchor keeps where it stuck in x and y, so the plane's height there is its host.
		const secplane_t *p = PlaneOf(e);
		if (p == NULL)
			return false;
		host.z = Dbl(p->ZatPoint(e.StuckOffsetX, e.StuckOffsetY));
		return true;
	}
	case ANCHOR_Poly:
	{
		const FPolyObj *po = PO_GetPolyobj(e.StickRef);
		if (po == NULL)
			return false;
		host.x = Dbl(po->StartSpot.x);
		host.y = Dbl(po->StartSpot.y);
		angle = po->angle;
		return true;
	}
	default:
		return false;
	}
}

// [Doruk-Aksoy] features/own-eye: what is stuck to the local player, or to something that goes with them, is drawn with their view; the note one stuck to host gets for map tic `tic`.
uint32_t CarriedNote(const AActor *host, bool turns, int tic)
{
	if (host == NULL)
		return 0;
	if (host == players[consoleplayer].mo)
		return owneye::ComputeCarriedNote(tic, turns ? owneye::kCarriedTurning : owneye::kCarried);
	return owneye::ComputeCarriedNote(tic, owneye::ComputeCarriedAt(host->FuaCarried, tic, owneye::kCarriedTics));
}

// [MGOOOOOO] Puts a stuck actor where its anchor holds it; in the end-of-tic pass a stuck host goes first, and an actor host's move a tic ago becomes its own.
void Place(AActor *mo, bool endPass)
{
	ZxActorExt &e = mo->ExtW();
	if (endPass)
	{
		if (e.StickPass == g_pass)
			return;
		e.StickPass = g_pass;
		AActor *h = (e.StickAnchor == ANCHOR_Actor) ? (AActor *)e.StickHost : NULL;
		if (h != NULL && Stuck(h))
			Place(h, true);
	}
	KeepOffset(e);
	Vec host, prev;
	angle_t hostAngle;
	if (!HostPose(mo, host, hostAngle, prev))
		return;
	const bool turns = (e.StickFlags & STICK_Turns) != 0;
	const Vec at = ComputeStickPlace(host, Radians(hostAngle), KeptOffset(e), turns);
	const fixed_t nx = Fix(at.x), ny = Fix(at.y), nz = Fix(at.z);
	if (nx != mo->x || ny != mo->y || nz != mo->z)
		mo->SetOrigin(nx, ny, nz);
	mo->angle = ComputeStickAngle(mo->angle, hostAngle, e.StickAngle, turns);
	mo->velx = mo->vely = mo->velz = 0;
	if (endPass && e.StickAnchor == ANCHOR_Actor)
	{
		const Vec p = ComputeStickPrev(at, host, prev);
		mo->PrevX = Fix(p.x);
		mo->PrevY = Fix(p.y);
		mo->PrevZ = Fix(p.z);
		mo->FuaCarried = CarriedNote(e.StickHost, turns, level.maptime);
	}
}

void Register(AActor *mo)
{
	if (std::find(g_stuck.begin(), g_stuck.end(), mo) == g_stuck.end())
		g_stuck.push_back(mo);
}

// [MGOOOOOO] Ends a stick where the actor is, its host counting it no more.
void End(AActor *mo)
{
	ZxActorExt &e = mo->ExtW();
	AActor *h = (e.StickAnchor == ANCHOR_Actor) ? (AActor *)e.StickHost : NULL;
	if (h != NULL && h->Ext().StuckCount > 0)
		h->SetExt(&ZxActorExt::StuckCount, h->Ext().StuckCount - 1);
	g_stuck.erase(std::remove(g_stuck.begin(), g_stuck.end(), mo), g_stuck.end());
	e.StickAnchor = ANCHOR_None;
	e.StickHost = nullptr;
	e.StickFlags = 0;
	e.StickRef = -1;
	e.StickLine = -1;
	e.StickAngle = 0;
	e.StickHostHeight = 0;
	e.StuckTo = STUCK_None;
	e.StuckTics = 0;
	e.StuckOffsetX = e.StuckOffsetY = e.StuckOffsetZ = 0;
}

// [MGOOOOOO] The plane under (or over) a missile that came to rest on a floor (or against a ceiling): its sector's own, or a solid 3D floor's face there.
bool RestingPlane(const AActor *mo, bool ceiling, int &ref, int &flags)
{
	const fixed_t height = ceiling ? mo->ceilingz : mo->floorz;
	const sector_t *own = ceiling ? mo->ceilingsector : mo->floorsector;
	if (own != NULL)
	{
		const secplane_t &plane = ceiling ? own->ceilingplane : own->floorplane;
		if (std::fabs(Dbl(plane.ZatPoint(mo->x, mo->y)) - Dbl(height)) <= kOnPlane)
		{
			ref = int(own - sectors);
			if (ceiling)
				flags |= STICK_Ceiling;
			return true;
		}
	}
	const sector_t *sec = mo->Sector;
	for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *rover = sec->e->XFloor.ffloors[i];
		if (!(rover->flags & FF_EXISTS) || !(rover->flags & FF_SOLID))
			continue;
		// [MGOOOOOO] A floor comes to rest on a 3D floor's top, a ceiling under its bottom.
		const F3DFloor::planeref &face = ceiling ? rover->bottom : rover->top;
		if (std::fabs(Dbl(face.plane->ZatPoint(mo->x, mo->y)) - Dbl(height)) <= kOnPlane)
		{
			ref = int(face.model - sectors);
			if (face.isceiling)
				flags |= STICK_Ceiling;
			return true;
		}
	}
	return false;
}

// [MGOOOOOO] What carries a missile stuck to geometry: a polyobject, the far sector's floor or ceiling, a solid 3D floor's plane, or nothing.
int AnchorGeometry(const AActor *mo, int stuckTo, line_t *line, int &ref, int &flags)
{
	if (stuckTo != STUCK_Wall)
		return RestingPlane(mo, stuckTo == STUCK_Ceiling, ref, flags) ? ANCHOR_Plane : ANCHOR_Static;
	if (line == NULL)
		return ANCHOR_Static;
	if (const FPolyObj *po = PolyOf(line))
	{
		ref = po->tag;
		flags |= STICK_Turns;
		return ANCHOR_Poly;
	}
	sector_t *far = (P_PointOnLineSidePrecise(mo->x, mo->y, line) == 0) ? line->backsector : line->frontsector;
	std::vector<Span> spans;
	std::vector<const F3DFloor *> rovers;
	double farFloor = 0, farCeiling = 0;
	if (far != NULL)
	{
		farFloor = Dbl(far->floorplane.ZatPoint(mo->x, mo->y));
		farCeiling = Dbl(far->ceilingplane.ZatPoint(mo->x, mo->y));
		for (unsigned i = 0; i < far->e->XFloor.ffloors.Size(); i++)
		{
			const F3DFloor *rover = far->e->XFloor.ffloors[i];
			if (!(rover->flags & FF_EXISTS) || !(rover->flags & FF_SOLID))
				continue;
			Span s;
			s.bottom = Dbl(rover->bottom.plane->ZatPoint(mo->x, mo->y));
			s.top = Dbl(rover->top.plane->ZatPoint(mo->x, mo->y));
			spans.push_back(s);
			rovers.push_back(rover);
		}
	}
	int slab = -1;
	switch (ComputeWallPart(far != NULL, Dbl(mo->z) + Dbl(mo->height) / 2, farFloor, farCeiling, spans, slab))
	{
	case PART_FarFloor:
		ref = int(far - sectors);
		return ANCHOR_Plane;
	case PART_FarCeiling:
		ref = int(far - sectors);
		flags |= STICK_Ceiling;
		return ANCHOR_Plane;
	case PART_Slab:
		// [MGOOOOOO] A 3D floor's side rides its top, whose control sector moves the slab.
		ref = int(rovers[slab]->top.model - sectors);
		if (rovers[slab]->top.isceiling)
			flags |= STICK_Ceiling;
		return ANCHOR_Plane;
	default:
		return ANCHOR_Static;
	}
}

// [MGOOOOOO] Takes the stick: the anchor's fields, the offset that keeps the actor where it is, the angle it keeps, its host's count and the pass.
void Attach(AActor *mo, int anchor, int ref, int flags, AActor *host, int line, int stuckTo)
{
	ZxActorExt &e = mo->ExtW();
	e.StickAnchor = anchor;
	e.StickRef = ref;
	e.StickFlags = flags;
	e.StickHost = host;
	e.StickHostHeight = host != NULL ? host->height : fixed_t(0);
	e.StickLine = line;
	e.StuckTo = stuckTo;
	e.StuckTics = 0;
	// [MGOOOOOO] A plane's height is read where the actor is, which its offset keeps.
	e.StuckOffsetX = mo->x;
	e.StuckOffsetY = mo->y;
	Vec hostPos, prev;
	angle_t hostAngle = 0;
	// [Doruk-Aksoy] Kept from the host as scripts see it, which is where a given offset put it, not from the mirror drawing it.
	HostPose(mo, hostPos, hostAngle, prev, false);
	const bool turns = (flags & STICK_Turns) != 0;
	const Vec o = ComputeStickOffset(PosOf(mo), hostPos, Radians(hostAngle), turns);
	e.StuckOffsetX = Fix(o.x);
	e.StuckOffsetY = Fix(o.y);
	e.StuckOffsetZ = Fix(o.z);
	e.StickAngle = turns ? mo->angle - hostAngle : 0;
	if (host != NULL)
		host->SetExt(&ZxActorExt::StuckCount, host->Ext().StuckCount + 1);
	Register(mo);
	Place(mo, false);
}

// [MGOOOOOO] Enters Stick.<what it struck>, else Stick, else stays in its state: false when the state ended it.
bool EnterState(AActor *mo, int stuckTo)
{
	static const FName subs[] = { NAME_None, NAME_Actor, NAME_Wall, NAME_Floor, NAME_Ceiling };
	FName names[] = { NAME_Stick, subs[stuckTo] };
	FState *state = mo->FindState(2, names);
	if (state == NULL)
		return true;
	mo->SetState(state);
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

// [MGOOOOOO] Whether its host is gone, a spectator, or dead and not kept by +STICKPASTDEATH.
bool HostLost(const AActor *mo)
{
	const AActor *h = mo->Ext().StickHost;
	const bool dead = h != NULL && (h->health <= 0 || (h->flags & MF_CORPSE));
	const bool spectating = h != NULL && h->player != NULL && h->player->bSpectating;
	return ComputeHostLost(h != NULL, dead, spectating, (mo->fua_flags & FUAF_STICKPASTDEATH) != 0);
}

// [MGOOOOOO] Its host lost: into Stick.Lost when it has one, else a missile explodes (which its clients hear of) and anything else stays where it is.
bool Lose(AActor *mo)
{
	FName names[] = { NAME_Stick, NAME_Lost };
	FState *lost = mo->FindState(2, names, true);
	End(mo);
	if (lost != NULL)
	{
		SendRelease(mo, true);
		mo->SetState(lost);
	}
	else if (mo->flags & MF_MISSILE)
		P_ExplodeMissile(mo, NULL, NULL);
	else
		SendRelease(mo, false);
	return !(mo->ObjectFlags & OF_EuthanizeMe);
}

// [MGOOOOOO] Whether sticking mo to host would close a loop of hosts.
bool Loops(const AActor *mo, AActor *host)
{
	// [MGOOOOOO] The actors met along the chain stand in for ids, the first being mo itself.
	std::vector<const AActor *> seen;
	seen.push_back(mo);
	seen.push_back(host);
	return ComputeStickLoops(0, 1, [&seen](int at) -> int {
		const AActor *a = seen[at];
		const AActor *next = (a->Ext().StickAnchor == ANCHOR_Actor) ? (const AActor *)a->Ext().StickHost : NULL;
		if (next == NULL)
			return -1;
		const auto it = std::find(seen.begin(), seen.end(), next);
		if (it != seen.end())
			return int(it - seen.begin());
		seen.push_back(next);
		return int(seen.size()) - 1;
	});
}

// [MGOOOOOO] Whether the struck actor is on the shooter's side.
bool IsAlly(AActor *shooter, AActor *host)
{
	if (shooter == NULL)
		return false;
	AllyAsk a;
	a.same = shooter == host;
	a.teammates = shooter->IsTeammate(host);
	a.friends = shooter->IsFriend(host);
	a.shooterIsPlayer = shooter->player != NULL && shooter->player->mo == shooter;
	a.hostIsPlayer = host->player != NULL && host->player->mo == host;
	a.shooterFriendly = (shooter->flags & MF_FRIENDLY) != 0;
	a.hostFriendly = (host->flags & MF_FRIENDLY) != 0;
	a.deathmatch = !!deathmatch;
	a.belongs = (a.shooterIsPlayer && host->FriendPlayer == int(shooter->player - players) + 1)
		|| (a.hostIsPlayer && shooter->FriendPlayer == int(host->player - players) + 1);
	return ComputeIsAlly(a);
}
} // namespace

ImpactScope::ImpactScope(AActor *mo, bool atSpawn, line_t *spawnLine) : previous(g_impactOf), previousAtSpawn(g_impactAtSpawn), previousLine(g_impactLine), open(true)
{
	g_impactOf = mo;
	g_impactAtSpawn = atSpawn;
	g_impactLine = spawnLine;
}

void ImpactScope::Close()
{
	if (!open)
		return;
	open = false;
	g_impactOf = previous;
	g_impactAtSpawn = previousAtSpawn;
	g_impactLine = previousLine;
}

RespawnScope::RespawnScope() : previous(g_respawning)
{
	g_respawning = true;
}

RespawnScope::~RespawnScope()
{
	g_respawning = previous;
}

bool Struck(AActor *mo, AActor *target)
{
	if (target == NULL || !((target->flags & (MF_SHOOTABLE | MF_CORPSE)) || (target->flags6 & MF6_KILLED) || target->player))
		return false;
	if (mo->flags7 & MF7_HITTARGET)
		mo->target = target;
	if (mo->flags7 & MF7_HITMASTER)
		mo->master = target;
	if (mo->flags7 & MF7_HITTRACER)
		mo->tracer = target;
	return true;
}

bool TryBegin(AActor *mo, line_t *line, AActor *target)
{
	if (Stuck(mo))
	{
		End(mo);
		return false;
	}
	if (!(mo->fua_flags & FUAF_STICKY) || !(mo->flags & MF_MISSILE))
		return false;
	// [MGOOOOOO] Fired point-blank into a line, it sticks to the line its spawn ran into, so a door or lift carries it as one it flew into would.
	if (ComputeTakesSpawnLine(line != NULL, g_impactOf == mo && g_impactLine != NULL, mo->z < mo->floorz, mo->z + mo->height > mo->ceilingz))
		line = g_impactLine;
	Impact i;
	i.inMover = g_impactOf == mo;
	i.hasActor = target != NULL;
	i.hasLine = line != NULL;
	i.onFloor = mo->z <= mo->floorz;
	i.onCeiling = mo->z + mo->height >= mo->ceilingz;
	i.velz = Dbl(mo->velz);
	StickAsk a;
	a.stuckTo = ComputeImpactStuckTo(i);
	a.surfaces = Surfaces(mo);
	a.destroyed = (mo->ObjectFlags & OF_EuthanizeMe) != 0;
	a.diesInside = zx::burrow::Running(mo) && (mo->Ext().BurrowRun.flags & zx::burrow::RUN_DiesInside);
	if (target != NULL)
	{
		a.hostProof = (target->fua_flags & FUAF_STICKPROOF) != 0;
		a.enemiesOnly = (mo->fua_flags & FUAF_STICKENEMIESONLY) != 0;
		a.hostIsAlly = a.enemiesOnly && IsAlly(mo->target, target);
	}
	if (!ComputeStickAllowed(a) || (a.stuckTo == STUCK_Actor && Loops(mo, target)))
		return false;
	// [MGOOOOOO] A client's copy of the server's missile stays where it struck, in its state, until the server's stick or explosion arrives.
	if (!Authority(mo))
	{
		Attach(mo, ANCHOR_Static, -1, STICK_Held, NULL, -1, STUCK_None);
		return true;
	}

	// [MGOOOOOO] A burrow it struck from ends as one coming out does, its Burrow state left for Spawn.
	if (!zx::burrow::EndForStick(mo))
		return true;
	Struck(mo, target);
	int ref = -1, flags = 0, anchor = ANCHOR_Actor;
	if (a.stuckTo == STUCK_Actor)
	{
		if (mo->fua_flags & FUAF_STICKFOLLOWANGLE)
			flags |= STICK_Turns;
	}
	else
		anchor = AnchorGeometry(mo, a.stuckTo, line, ref, flags);
	if (mo->fua_flags & FUAF_STICKFACESURFACE)
	{
		const double fromX = target != NULL ? Dbl(target->Vec2To(mo).x) : 0, fromY = target != NULL ? Dbl(target->Vec2To(mo).y) : 0;
		const double dx = line != NULL ? Dbl(line->dx) : 0, dy = line != NULL ? Dbl(line->dy) : 0;
		const bool front = line == NULL || P_PointOnLineSidePrecise(mo->x, mo->y, line) == 0;
		mo->angle = Bam(ComputeFaceAngle(a.stuckTo, Radians(mo->angle), dx, dy, front, fromX, fromY));
	}
	Attach(mo, anchor, ref, flags, a.stuckTo == STUCK_Actor ? target : NULL, line != NULL ? int(line - lines) : -1, a.stuckTo);
	Send(mo);
	EnterState(mo, a.stuckTo);
	return true;
}

bool Tick(AActor *mo)
{
	ZxActorExt &e = mo->ExtW();
	if (e.StickFlags & STICK_HostPending)
		ResolveHost(mo);
	e.StuckTics++;
	// [MGOOOOOO] Only where the stick is decided is its host lost; a client hears of it.
	if (Authority(mo) && e.StickAnchor == ANCHOR_Actor && HostLost(mo))
		return Lose(mo);
	Place(mo, false);
	return true;
}

void EndOfTic()
{
	if (g_stuck.empty())
		return;
	++g_pass;
	for (size_t i = 0; i < g_stuck.size(); i++)
	{
		AActor *mo = g_stuck[i];
		ZxActorExt &e = mo->ExtW();
		if (e.StickFlags & STICK_HostPending)
			ResolveHost(mo);
		// [MGOOOOOO] A stick made at a spawn goes out now its caller has sent the spawn, and one whose host took a new body goes out quietly.
		if (e.StickFlags & STICK_SendPending)
		{
			WireStick w = WireOf(mo);
			w.flags = ComputePendingWireFlags(e.StickFlags | w.flags);
			e.StickFlags &= ~(STICK_SendPending | STICK_Rehosted);
			zx::netreplication::SendThingStick(mo, w, -1);
		}
		// [MGOOOOOO] A legacy copy hidden behind its snapshot mirror takes the mirror's pose instead.
		if (mo->STFlags & STFL_SNAPGHOSTHIDDEN)
			continue;
		Place(mo, true);
	}
}

void Forget(AActor *mo)
{
	if (Stuck(mo))
		End(mo);
}

void Loaded(AActor *mo)
{
	if (Stuck(mo))
		Register(mo);
}

void AllLoaded()
{
	for (AActor *mo : g_stuck)
	{
		if (const AActor *host = HostOf(mo))
			mo->ExtW().StickHostHeight = host->height;
	}
}

bool StickTo(AActor *mo, AActor *host, int flags, double x, double y, double z)
{
	if (mo == NULL || host == NULL || (mo->player != NULL && mo->player->mo == mo) || !Authority(mo) || Loops(mo, host))
		return false;
	if (Stuck(mo))
		End(mo);
	if (!zx::burrow::EndForStick(mo))
		return false;
	const bool turns = (flags & GIVEN_Turns) != 0;
	if (flags & GIVEN_Offset)
	{
		const Vec o = ComputeGivenOffset(x, y, z, (flags & GIVEN_Relative) != 0, turns, Radians(host->angle));
		const Vec at = ComputeStickPlace(PosOf(host), Radians(host->angle), o, turns);
		mo->SetOrigin(Fix(at.x), Fix(at.y), Fix(at.z));
	}
	const bool states = (flags & GIVEN_States) != 0;
	Attach(mo, ANCHOR_Actor, -1, (turns ? STICK_Turns : 0) | (states ? 0 : STICK_Quiet), host, -1, STUCK_Actor);
	Send(mo);
	if (states)
		EnterState(mo, STUCK_Actor);
	return true;
}

bool Unstick(AActor *mo)
{
	if (mo == NULL || !Stuck(mo) || !Authority(mo))
		return false;
	End(mo);
	mo->velx = mo->vely = mo->velz = 0;
	SendRelease(mo, false);
	return true;
}

AActor *HostOf(const AActor *mo)
{
	return (mo->Ext().StickAnchor == ANCHOR_Actor) ? (AActor *)mo->Ext().StickHost : NULL;
}

bool OneBody(const AActor *a, const AActor *b)
{
	const auto inChain = [](const AActor *x) { return x != NULL && (HostOf(x) != NULL || x->Ext().StuckCount > 0); };
	if (a == b || !inChain(a) || !inChain(b))
		return false;
	// [MGOOOOOO] The actors met along both chains stand in for ids, as in Loops.
	std::vector<const AActor *> seen;
	const auto idOf = [&seen](const AActor *x) -> int {
		const auto it = std::find(seen.begin(), seen.end(), x);
		if (it != seen.end())
			return int(it - seen.begin());
		seen.push_back(x);
		return int(seen.size()) - 1;
	};
	const int ia = idOf(a), ib = idOf(b);
	return ComputeOneBody(ia, ib, [&seen, &idOf](int at) -> int {
		const AActor *host = HostOf(seen[at]);
		return host != NULL ? idOf(host) : -1;
	});
}

bool Rehost(AActor *mo, AActor *old, AActor *now)
{
	if (!ComputeStickFollowsSubstitute(g_respawning, now != NULL))
		return false;
	ZxActorExt &e = mo->ExtW();
	e.StickHost = now;
	if (old != NULL && old->Ext().StuckCount > 0)
		old->SetExt(&ZxActorExt::StuckCount, old->Ext().StuckCount - 1);
	if (now == NULL)
		return true;
	now->SetExt(&ZxActorExt::StuckCount, now->Ext().StuckCount + 1);
	// [MGOOOOOO] Clients hear of the new body at the tic's end, once it holds the net id it keeps (a player's), without entering a Stick state again.
	if (zx::net::IsServer())
		e.StickFlags = ComputeRehostFlags(e.StickFlags);
	return true;
}

int Info(const AActor *mo, int what)
{
	const ZxActorExt &e = mo->Ext();
	switch (what)
	{
	case INFO_StuckTo: return e.StuckTo;
	case INFO_Tics: return e.StuckTics;
	case INFO_Line: return Stuck(mo) ? e.StickLine : -1;
	case INFO_Sector: return (e.StickAnchor == ANCHOR_Plane) ? e.StickRef : -1;
	case INFO_OffsetX: return (int)e.StuckOffsetX;
	case INFO_OffsetY: return (int)e.StuckOffsetY;
	case INFO_OffsetZ: return (int)e.StuckOffsetZ;
	case INFO_Count: return e.StuckCount;
	case INFO_Polyobj: return (e.StickAnchor == ANCHOR_Poly) ? e.StickRef : -1;
	default: return 0;
	}
}

WireStick WireOf(const AActor *mo)
{
	const ZxActorExt &e = mo->Ext();
	WireStick w;
	w.anchor = e.StickAnchor;
	w.stuckTo = e.StuckTo;
	const AActor *host = HostOf(mo);
	// [MGOOOOOO] From the top of a host that hangs, since a client may hold it at another height.
	const bool hung = host != NULL && zx::reversegravity::Reversed(host);
	w.flags = (e.StickFlags & STICK_WireFlags) | (hung ? STICK_Ceiling : 0);
	w.line = e.StickLine;
	w.ref = (e.StickAnchor == ANCHOR_Actor) ? (host != NULL ? int(host->NetID) : 0) : e.StickRef;
	w.ox = ComputeToWire16(e.StuckOffsetX.Raw());
	w.oy = ComputeToWire16(e.StuckOffsetY.Raw());
	w.oz = ComputeToWire16((hung ? e.StuckOffsetZ - e.StickHostHeight : e.StuckOffsetZ).Raw());
	w.angle = e.StickAngle;
	w.tics = e.StuckTics;
	return w;
}

void ApplyFromServer(AActor *mo, const WireStick &w)
{
	if (mo == NULL || !ComputeWireValid(w))
		return;
	// [Kaori-Chani] A snapshot mirror (level 3) keeps the stick's fields alone, for its pose and
	// its view alpha, as the snapshot places it and sets its states.
	const bool mirror = (mo->NetworkFlags & NETFL_MIRROR) != 0;
	// [MGOOOOOO] The server's word replaces whatever this client held or foresaw.
	if (Stuck(mo))
		End(mo);
	if (w.anchor == ANCHOR_None)
	{
		FName names[] = { NAME_Stick, NAME_Lost };
		FState *lost = ((w.flags & STICK_Lost) && !mirror) ? mo->FindState(2, names, true) : NULL;
		if (lost != NULL)
			mo->SetState(lost);
		return;
	}
	if (!zx::burrow::EndForStick(mo))
		return;
	ZxActorExt &e = mo->ExtW();
	AActor *host = (w.anchor == ANCHOR_Actor) ? HostFor(w.ref) : NULL;
	e.StickAnchor = w.anchor;
	e.StickRef = w.ref;
	e.StickFlags = w.flags | ((w.anchor == ANCHOR_Actor && host == NULL) ? STICK_HostPending : 0);
	e.StickHost = nullptr;
	e.StickLine = w.line;
	e.StickAngle = w.angle;
	e.StuckTo = w.stuckTo;
	e.StuckTics = w.tics;
	e.StuckOffsetX = fixed_t::FromRaw(w.ox);
	e.StuckOffsetY = fixed_t::FromRaw(w.oy);
	e.StuckOffsetZ = fixed_t::FromRaw(w.oz);
	if (host != NULL)
		TakeHost(e, host);
	if (mirror)
		return;
	Register(mo);
	Place(mo, false);
	if (!(w.flags & STICK_Quiet))
		EnterState(mo, w.stuckTo);
}

bool MirrorPose(AActor *copy, fixed_t pos[3], fixed_t prev[3])
{
	if (copy == NULL || copy->Ext().StickAnchor != ANCHOR_Actor || consoleplayer < 0 || consoleplayer >= MAXPLAYERS)
		return false;
	const AActor *host = HostOf(copy);
	if (host == NULL || host != players[consoleplayer].mo)
		return false;
	const ZxActorExt &e = copy->Ext();
	const Vec hostAt = HostPosOf(e, host);
	const Vec at = ComputeStickPlace(hostAt, Radians(host->angle), KeptOffset(e), (e.StickFlags & STICK_Turns) != 0);
	const Vec before = ComputeStickPrev(at, hostAt, HostPrevOf(e, host));
	pos[0] = Fix(at.x);
	pos[1] = Fix(at.y);
	pos[2] = Fix(at.z);
	prev[0] = Fix(before.x);
	prev[1] = Fix(before.y);
	prev[2] = Fix(before.z);
	// [Doruk-Aksoy] Posed by the fill, once the tic it shows has moved the map's time on.
	copy->FuaCarried = CarriedNote(host, (e.StickFlags & STICK_Turns) != 0, level.maptime - 1);
	return true;
}

// [MGOOOOOO] net-snapshot asks this for a stuck mirror's pose, so it need not know sticky.
static const bool s_posesMirrors = (zx::netsnapshot::SetMirrorPose(&MirrorPose), true);
// [Kaori-Chani] And whether two actors are one body, which a projectile mirror's stop follows.
static const bool s_bodiesMirrors = (zx::netsnapshot::SetOneBody(&OneBody), true);

namespace
{
// [Doruk-Aksoy] Puts mo on its host's pose as this fill draws it, a riding host first; true when placed, so what rides mo follows it too.
bool PlaceOnDrawnHost(AActor *mo)
{
	ZxActorExt &e = mo->ExtW();
	if (e.StickPass == g_pass)
		return true;
	AActor *const host = (e.StickAnchor == ANCHOR_Actor) ? (AActor *)e.StickHost : NULL;
	if (host == NULL)
		return false;
	const bool hostPlaced = Stuck(host) && PlaceOnDrawnHost(host);
	AActor *const mirror = MirrorOf(host);
	const int drawn = ComputeDrawnHost(IsMirror(mo), IsHidden(mo), IsMirror(host), hostPlaced, IsHidden(host), mirror != NULL);
	if (drawn == DRAWN_None)
		return false;
	const AActor *const pose = (drawn == DRAWN_HostMirror) ? mirror : host;
	const bool turns = (e.StickFlags & STICK_Turns) != 0;
	const Vec hostAt = HostPosOf(e, pose);
	const Vec at = ComputeStickPlace(hostAt, Radians(pose->angle), KeptOffset(e), turns);
	const Vec before = ComputeStickPrev(at, hostAt, HostPrevOf(e, pose));
	const fixed_t nx = Fix(at.x), ny = Fix(at.y), nz = Fix(at.z);
	if (nx != mo->x || ny != mo->y || nz != mo->z)
		mo->SetOrigin(nx, ny, nz);
	mo->angle = ComputeStickAngle(mo->angle, pose->angle, e.StickAngle, turns);
	mo->PrevX = Fix(before.x);
	mo->PrevY = Fix(before.y);
	mo->PrevZ = Fix(before.z);
	mo->FuaCarried = CarriedNote(pose, turns, level.maptime - 1);
	e.StickPass = g_pass;
	return true;
}
} // namespace

void FollowDrawnHosts()
{
	if (g_stuck.empty() || !zx::net::InClientMode())
		return;
	++g_pass;
	for (size_t i = 0; i < g_stuck.size(); i++)
		PlaceOnDrawnHost(g_stuck[i]);
}

// [Doruk-Aksoy] net-snapshot calls this once its mirrors are posed, so it need not know sticky.
static const bool s_followsMirrors = (zx::netsnapshot::SetMirrorsPosed(&FollowDrawnHosts), true);

fixed_t ViewerAlpha(const AActor *mo, const AActor *camera)
{
	// [Kaori-Chani] A mirror's stick is read from the hidden legacy copy behind it, which holds it.
	const AActor *behind = zx::netsnapshot::ActorBehindMirror(mo);
	const AActor *stuck = behind != NULL ? behind : mo;
	const ZxActorExt &e = stuck->Ext();
	if (e.StickAnchor != ANCHOR_Actor || camera == NULL)
		return mo->alpha;
	return fixed_t::FromRaw(ComputeViewerAlpha(int(mo->alpha.Raw()), HostOf(stuck) == camera,
		int(e.StickHostAlpha.Raw())));
}

int HostAlpha(const AActor *mo)
{
	return int(mo->Ext().StickHostAlpha.Raw());
}

void SetHostAlpha(AActor *mo, int value)
{
	value = std::max(0, std::min(value, 65536));
	if (HostAlpha(mo) == value)
		return;
	mo->SetExt(&ZxActorExt::StickHostAlpha, fixed_t::FromRaw(value));
	zx::netreplication::SendThingProperty(mo, kAPropStickHostAlpha);
}

void SendToJoiner(int client)
{
	for (AActor *mo : g_stuck)
	{
		if (mo->Ext().StickFlags & STICK_Held)
			continue;
		WireStick w = WireOf(mo);
		w.flags |= STICK_Quiet;
		zx::netreplication::SendThingStick(mo, w, client);
	}
}

}} // namespace zx::sticky
