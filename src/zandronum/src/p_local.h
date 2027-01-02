//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1998-1998 Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2016 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//		Play functions, animation, global header.
//
//-----------------------------------------------------------------------------


#ifndef __P_LOCAL__
#define __P_LOCAL__

#include "doomtype.h"
#include "doomdef.h"
#include "tables.h"
#include "r_state.h"
#include "r_utility.h"
#include "d_player.h"

#include "a_morph.h"

#include <stdlib.h>
#include <vector>
#include <cstdint>
#include "features/blockmap-filter/computation/cellarrays_compute.h" // [Doruk-Aksoy] zx::cells::ThingEntry
#include "features/portals/computation/portaleye_compute.h" // [Doruk-Aksoy] the portal a move crossed
#include "features/portals/portalcross.h" // [Doruk-Aksoy] FPortalPos
#include "features/compat-rules/computation/compatrules_compute.h" // [Doruk-Aksoy] ComputeVanillaPointOnLineSide

#define STEEPSLOPE		46342	// [RH] Minimum floorplane.c value for walking

#define BONUSADD		6

// mapblocks are used to check movement
// against lines and things
#define MAPBLOCKUNITS	128
#define MAPBLOCKSIZE	(MAPBLOCKUNITS*FRACUNIT)
#define MAPBLOCKSHIFT	(FRACBITS+7)
#define MAPBMASK		(MAPBLOCKSIZE-1)
#define MAPBTOFRAC		(MAPBLOCKSHIFT-FRACBITS)

// Inspired by Maes
extern int bmapnegx;
extern int bmapnegy;

inline int GetSafeBlockX(int blockx)
{
	blockx >>= MAPBLOCKSHIFT;
	return (blockx <= bmapnegx) ? blockx & 0x1FF : blockx;
}
inline int GetSafeBlockX(fixed_t blockx)
{
	blockx >>= MAPBLOCKSHIFT;
	return int((blockx <= bmapnegx) ? blockx & 0x1FF : blockx);
}

inline int GetSafeBlockY(int blocky)
{
	blocky >>= MAPBLOCKSHIFT;
	return (blocky <= bmapnegy) ? blocky & 0x1FF: blocky;
}
inline int GetSafeBlockY(fixed_t blocky)
{
	blocky >>= MAPBLOCKSHIFT;
	return int((blocky <= bmapnegy) ? blocky & 0x1FF: blocky);
}

// MAXRADIUS is for precalculated sector block boxes
// the spider demon is larger,
// but we do not have any moving sectors nearby
#define MAXRADIUS		0/*32*FRACUNIT*/

//#define GRAVITY 		FRACUNIT
#define MAXMOVE 		(30*FRACUNIT)

#define TALKRANGE		(128*FRACUNIT)
#define USERANGE		(64*FRACUNIT)
#define MELEERANGE		(64*FRACUNIT)
#define MISSILERANGE	(32*64*FRACUNIT)
#define PLAYERMISSILERANGE	(8192*FRACUNIT)	// [RH] New MISSILERANGE for players

// follow a player exlusively for 3 seconds
#define BASETHRESHOLD	100


//
// P_PSPR
//
void P_SetupPsprites (player_t* curplayer, bool startweaponup);
void P_MovePsprites (player_t* curplayer);
void P_DropWeapon (player_t* player);


//
// P_USER
//
void	P_FallingDamage (AActor *ent);
bool	PLAYER_Responder( event_t *pEvent );
void	P_PlayerThink (player_t *player);
/*
void	P_PredictPlayer (player_t *player);
void	P_UnPredictPlayer ();
*/

// [rc4l] Flush the FindStateByString memo (p_states.cpp) -- entries key on ClassIndex and
// hold FState pointers, both invalidated when a wad_reload rebuilds the actor classes.
void P_ClearStateStringCache ();

//
// P_MOBJ
//

#define ONFLOORZ		FIXED_MIN
#define ONCEILINGZ		FIXED_MAX
#define FLOATRANDZ		(FIXED_MAX-1)

#define SPF_TEMPPLAYER		1	// spawning a short-lived dummy player
#define SPF_WEAPONFULLYUP	2	// spawn with weapon already raised
#define SPF_CLIENTUPDATE	4	// [BB]
// [Kaori-Chani] A voodoo doll, which P_SpawnPlayer would otherwise hand the id reserved for
// the player it cannot tell it from.
#define SPF_VOODOODOLL		8

APlayerPawn *P_SpawnPlayer (struct FPlayerStart *mthing, int playernum, int flags=0);
// [Doruk-Aksoy] On a server, gives a player's new body the id reserved for its player (features/net-snapshot), moving whatever held it to a new id the clients are told of.
void P_TakeReservedNetID (AActor *body, int playernum);

void P_ThrustMobj (AActor *mo, angle_t angle, fixed_t move);
int P_FaceMobj (AActor *source, AActor *target, angle_t *delta);
bool P_SeekerMissile (AActor *actor, angle_t thresh, angle_t turnMax, bool precise = false, bool usecurspeed=false);

enum EPuffFlags
{
	PF_HITTHING = 1,
	PF_MELEERANGE = 2,
	PF_TEMPORARY = 4,
	PF_HITTHINGBLEED = 8,
	PF_NORANDOMZ = 16
};

// [BC] Added bTellClientToSpawn.
// [Doruk-Aksoy] features/portals: `shotfrom` is where the shot came from as the puff sees it, when that is not where its source stands.
AActor *P_SpawnPuff (AActor *source, const PClass *pufftype, fixed_t x, fixed_t y, fixed_t z, angle_t dir, int updown, int flags = 0, AActor *vict = NULL, bool bTellClientToSpawn = true, const fixedvec2 *shotfrom = NULL);
// [Kaori-Chani] features/net-snapshot: these return the actor they spawn, for step 3's cosmetic
// capture; every existing caller ignores it, so behaviour is unchanged.
AActor	*P_SpawnBlood (fixed_t x, fixed_t y, fixed_t z, angle_t dir, int damage, AActor *originator);
AActor	*P_BloodSplatter (fixed_t x, fixed_t y, fixed_t z, AActor *originator);
AActor	*P_BloodSplatter2 (fixed_t x, fixed_t y, fixed_t z, AActor *originator);
void	P_RipperBlood (AActor *mo, AActor *bleeder);
// [MGOOOOOO] The cl_pufftype or cl_bloodtype in force, always the sprite's on a server.
int		P_ShownParticles (int option);
int		P_GetThingFloorType (AActor *thing);
int		P_GetThingPlaneType (AActor *thing, bool ceiling);	// [MGOOOOOO] the floor's terrain, or the ceiling's
void	P_ExplodeMissile (AActor *missile, line_t *explodeline, AActor *target, bool bExplodeOnClient = true, bool damageGeometry = true); // [RK] Added bExplodeOnClient. [Doruk-Aksoy] damageGeometry false where a bounce damaged the line already.

AActor *P_SpawnMissile (AActor* source, AActor* dest, const PClass *type, AActor* owner = NULL, const bool bSpawnOnClient = false ); // [BB] Added bSpawnOnClient.
AActor *P_SpawnMissileZ (AActor* source, fixed_t z, AActor* dest, const PClass *type, const bool bSpawnOnClient = false); // [BB] Added bSpawnOnClient.
AActor *P_SpawnMissileXYZ (fixed_t x, fixed_t y, fixed_t z, AActor *source, AActor *dest, const PClass *type, bool checkspawn = true, AActor *owner = NULL, const bool bSpawnOnClient = false ); // [BB] Added bSpawnOnClient.
AActor *P_SpawnMissileAngle (AActor *source, const PClass *type, angle_t angle, fixed_t velz, bool bSpawnOnClient = false); // [BB] Added bSpawnOnClient.
AActor *P_SpawnMissileAngleSpeed (AActor *source, const PClass *type, angle_t angle, fixed_t velz, fixed_t speed);
AActor *P_SpawnMissileAngleZ (AActor *source, fixed_t z, const PClass *type, angle_t angle, fixed_t velz, bool bSpawnOnClient = false); // [BB] Added bSpawnOnClient.
AActor *P_SpawnMissileAngleZSpeed (AActor *source, fixed_t z, const PClass *type, angle_t angle, fixed_t velz, fixed_t speed, AActor *owner=NULL, bool checkspawn = true, const bool bSpawnOnClient = false ); // [BB] Added bSpawnOnClient.
// [Doruk-Aksoy] A class's speed for the skill, its FastSpeed under fast monsters, which DECORATE's GetDefaultSpeed and the missile methods read.
fixed_t GetDefaultSpeed(const PClass *type);
AActor *P_SpawnMissileZAimed (AActor *source, fixed_t z, AActor *dest, const PClass *type, bool bSpawnOnClient = false); // [BB] Added bSpawnOnClient.

// [Doruk-Aksoy] features/udmf-keys: sends a map thing placed dead to its DieFromSpawn state, as the map spawn and the map reset do.
void P_DieFromSpawn (AActor *mo);

AActor *P_SpawnPlayerMissile (AActor* source, const PClass *type);
AActor *P_SpawnPlayerMissile (AActor *source, const PClass *type, angle_t angle, bool bSpawnSound = true );
AActor *P_SpawnPlayerMissile (AActor *source, fixed_t x, fixed_t y, fixed_t z, const PClass *type, angle_t angle, 
							  struct FTranslatedLineTarget *pLineTarget = NULL, AActor **MissileActor = NULL, bool nofreeaim = false, bool bSpawnSound = true, bool bSpawnOnClient = true);

// [BB]
inline void P_SpawnPlayerMissileWithPossibleSpread (AActor* source, const PClass *type)
{
	P_SpawnPlayerMissile ( source, type );

	// [BB] Apply spread.
	if ( source && source->player && source->player->cheats2 & CF2_SPREAD )
	{
		P_SpawnPlayerMissile( source, type, source->angle + ( ANGLE_45 / 3 ), false );
		P_SpawnPlayerMissile( source, type, source->angle - ( ANGLE_45 / 3 ), false );
	}
}

// [BB]
inline void P_SpawnPlayerMissileWithPossibleSpread (AActor* source, const PClass *type, angle_t angle)
{
	P_SpawnPlayerMissile ( source, type, angle );

	// [BB] Apply spread.
	if ( source && source->player && source->player->cheats2 & CF2_SPREAD )
	{
		P_SpawnPlayerMissile( source, type, angle + ( ANGLE_45 / 3 ), false );
		P_SpawnPlayerMissile( source, type, angle - ( ANGLE_45 / 3 ), false );
	}
}

void P_CheckFakeFloorTriggers (AActor *mo, fixed_t oldz, bool oldz_has_viewheight=false);

//
// [RH] P_THINGS
//
extern TMap<int, const PClass *> SpawnableThings;

bool	P_Thing_Spawn (int tid, AActor *source, int type, angle_t angle, bool fog, int newtid);
bool	P_Thing_Projectile (int tid, AActor *source, int type, const char * type_name, angle_t angle,
			fixed_t speed, fixed_t vspeed, int dest, AActor *forcedest, int gravity, int newtid,
			bool leadTarget);
bool	P_Thing_LaunchProjectile (AActor *mobj, fixed_t maxdist);	// [Doruk-Aksoy] a spawned projectile's speed, spawn check and server sends; true when it spawned fine
bool	P_MoveThing(AActor *source, fixed_t x, fixed_t y, fixed_t z, bool fog);
bool	P_Thing_Move (int tid, AActor *source, int mapspot, bool fog);
int		P_Thing_Damage (int tid, AActor *whofor0, int amount, FName type);
void	P_Thing_SetVelocity(AActor *actor, fixed_t vx, fixed_t vy, fixed_t vz, bool add, bool setbob);
void P_RemoveThing(AActor * actor);
// [rc4l] uzdoom@94f08aa59 adds `raiser` so a resurrected monster inherits the raiser's
// friendliness. Upstream put it in the second slot; ours is already Zandronum's byClient,
// so it goes third and defaults to NULL (the old behaviour).
bool P_Thing_Raise(AActor *thing, bool byClient = false, AActor *raiser = NULL, int flags = 0); // [BB/EP] Added 'byClient'; [Doruk-Aksoy] uzdoom@a8d4d45e89's RF_ flags.
// [rc4l] uzdoom@30acb7200: per-actor teleport fog; declared here so A_Teleport can reach it.
AActor *P_SpawnTeleportFog(AActor *mobj, fixed_t x, fixed_t y, fixed_t z, bool beforeTele = true, bool setTarget = false);
bool P_Thing_CanRaise(AActor *thing);
const PClass *P_GetSpawnableType(int spawnnum);
void InitSpawnablesFromMapinfo();
extern FClassMap StrifeTypes;

//
// P_MAPUTL
//
struct divline_t
{
	fixed_t 	x;
	fixed_t 	y;
	fixed_t 	dx;
	fixed_t 	dy;
	
};

struct intercept_t
{
	fixed_t 	frac;			// along trace line
	bool	 	isaline;
	bool		done;
	union {
		AActor *thing;
		line_t *line;
	} d;
};

typedef bool (*traverser_t) (intercept_t *in);

fixed_t P_AproxDistance (fixed_t dx, fixed_t dy);

//==========================================================================
//
// P_PointOnLineSide
//
// Returns 0 (front/on) or 1 (back)
// [RH] inlined, stripped down, and made more precise
//
//==========================================================================

inline int P_PointOnLineSidePrecise (fixed_t x, fixed_t y, const line_t *line)
{
	return DMulScale32 (y-line->v1->y, line->dx, line->v1->x-x, line->dy) > 0;
}

// [Doruk-Aksoy] Vanilla's imprecise side under compat_pointonline, which COMPLVL vanilla, boom, mbf and mbf21 set, as UZDoom's ML_COMPATSIDE lines take it; slopes, sight, traces and the like ask P_PointOnLineSidePrecise, as UZDoom's do.
inline int P_PointOnLineSide (fixed_t x, fixed_t y, const line_t *line)
{
	if (i_compatflags2 & COMPATF2_POINTONLINE)
		return zx::compatrules::ComputeVanillaPointOnLineSide(x.Raw(), y.Raw(), line->v1->x.Raw(), line->v1->y.Raw(), line->dx.Raw(), line->dy.Raw());
	return P_PointOnLineSidePrecise (x, y, line);
}

//==========================================================================
//
// P_PointOnDivlineSide
//
// Same as P_PointOnLineSide except it uses divlines
// [RH] inlined, stripped down, and made more precise
//
//==========================================================================

inline int P_PointOnDivlineSide (fixed_t x, fixed_t y, const divline_t *line)
{
	return DMulScale32 (y-line->y, line->dx, line->x-x, line->dy) > 0;
}

//==========================================================================
//
// P_MakeDivline
//
//==========================================================================

inline void P_MakeDivline (const line_t *li, divline_t *dl)
{
	dl->x = li->v1->x;
	dl->y = li->v1->y;
	dl->dx = li->dx;
	dl->dy = li->dy;
}

fixed_t P_InterceptVector (const divline_t *v2, const divline_t *v1);

// [Doruk-Aksoy] uzdoom: an opening's top or bottom where a linked plane leaves none, half the range so one less the other fits.
constexpr int64_t kLineOpenRaw = INT64_MAX / 2;
#define LINEOPEN_MAX	(fixed_t::FromRaw(kLineOpenRaw))
#define LINEOPEN_MIN	(fixed_t::FromRaw(-kLineOpenRaw))

struct FLineOpening
{
	fixed_t			top;
	fixed_t			bottom;
	fixed_t			range;
	fixed_t			lowfloor;
	sector_t		*bottomsec;
	sector_t		*topsec;
	FTextureID		ceilingpic;
	FTextureID		floorpic;
	bool			touchmidtex;
	bool			abovemidtex;
	struct F3DFloor	*topffloor;		// [Doruk-Aksoy] features/destructible: the 3D floor bounding the opening, as UZDoom's
	struct F3DFloor	*bottomffloor;
	// [Doruk-Aksoy] features/portals: each side's floor through its linked ones, set for a line beside a linked plane; no array, for which MSVC would check every user's stack.
	fixed_t			frontlow, backlow;
	fixed_t			&SideFloor(int back) { return back ? backlow : frontlow; }
	bool			lowfloorthroughportal;	// [Doruk-Aksoy] uzdoom's: the lower floor lies past a linked one
};

void	P_LineOpening (FLineOpening &open, AActor *thing, const line_t *linedef, fixed_t x, fixed_t y, fixed_t refx=FIXED_MIN, fixed_t refy=0, int flags=0);

class FBoundingBox;
struct polyblock_t;

class FBlockLinesIterator
{
	int minx, maxx;
	int miny, maxy;

	int curx, cury;
	polyblock_t *polyLink;
	int polyIndex;
	int *list;

	void StartBlock(int x, int y);

public:
	FBlockLinesIterator(int minx, int miny, int maxx, int maxy, bool keepvalidcount = false);
	FBlockLinesIterator(const FBoundingBox &box);
	line_t *Next();
	void Reset() { StartBlock(minx, miny); }
};

class FBlockThingsIterator
{
	int minx, maxx;
	int miny, maxy;

	int curx, cury;

	FBlockNode *block;

	// [Doruk-Aksoy] features/blockmap-filter: walking the cells' arrays instead of their lists, for this mover at this spot, while no link or unlink has happened since the walk began.
	int64_t FuaMoverRadius = 0;
	bool FuaMoverMissile = false;
	fixed_t FuaMoverX, FuaMoverY;
	bool FuaCompact = false;
	unsigned int FuaEpoch = 0;
	const std::vector<zx::cells::ThingEntry> *FuaCell = NULL;
	int FuaPos = -1;
	AActor *FuaNextCompact();
	bool FuaHashAdd(AActor *me);

	int Buckets[32];

	struct HashEntry
	{
		AActor *Actor;
		int Next;
	};
	HashEntry FixedHash[10];
	int NumFixedHash;
	// [rc4l] Leased from a shared pool on first dense-block overflow and returned by
	// the destructor (see p_maputl.cpp). Iterators are constructed for every collision
	// check, and per-iterator allocation churn was measurable in mass-actor storms;
	// pooled blocks keep their grown capacity across leases. NULL until needed.
	TArray<HashEntry> *DynHash;
	static TArray<TArray<HashEntry> *> DynHashPool;

	HashEntry *GetHashEntry(int i) { return i < (int)countof(FixedHash) ? &FixedHash[i] : &(*DynHash)[i - countof(FixedHash)]; }

	void StartBlock(int x, int y);
	void SwitchBlock(int x, int y);
	void ClearHash();

	// The following is only for use in the path traverser
	// and therefore declared private.
	FBlockThingsIterator();

	FBlockThingsIterator(const FBlockThingsIterator &); // [rc4l] not implemented: copying would double-return the leased hash block

	friend class FPathTraverse;

public:
	FBlockThingsIterator(int minx, int miny, int maxx, int maxy);
	FBlockThingsIterator(const FBoundingBox &box);
	~FBlockThingsIterator(); // [rc4l] returns the leased DynHash block to the pool
	AActor *Next(bool centeronly = false);
	void Reset() { StartBlock(minx, miny); }
	// [Doruk-Aksoy] features/blockmap-filter: P_CheckPosition's walk over the cells' arrays, returning what the lists would less the candidates PIT_CheckThing passes by on distance.
	void FuaCompactFor(const AActor *mover, fixed_t x, fixed_t y);
	// [Doruk-Aksoy] features/portals: goes on over another box, still passing by what the walk has returned.
	void Restart(const FBoundingBox &box);
};

class FPathTraverse
{
	static TArray<intercept_t> intercepts;

	divline_t trace;
	unsigned int intercept_index;
	unsigned int intercept_count;
	fixed_t maxfrac;
	unsigned int count;
	fixed_t startfrac;	// [Doruk-Aksoy] features/portals: where on the trace it starts, past what a portal's near side covered
	const line_t *skipline;	// [Doruk-Aksoy] the line such a trace comes out of, NULL none
	// [MGOOOOOO] When true, thing intercepts are generated against each actor's attack radius
	// (ProjectilePassRadius) instead of its movement radius. Only attack traces set this.
	bool usePassWidth;
	// [Doruk-Aksoy] features/acs-traces: how far beside the line a thick trace meets things, 0 for a line.
	fixed_t padRadius;

	void AddLineIntercepts(int bx, int by);
	void AddThingIntercepts(int bx, int by, FBlockThingsIterator &it, bool compatible);
	void AddPaddedThingIntercepts(FBlockThingsIterator &it);
	void Walk(int flags);	// [Doruk-Aksoy] collects the trace's intercepts from startfrac on
	void WalkOn(int flags, fixed_t frac, const line_t *line);	// [Doruk-Aksoy] again from a portal, `line` the one it comes out of
public:

	intercept_t *Next();

	FPathTraverse(fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2, int flags, bool usePassWidth = false, fixed_t padRadius = 0, fixed_t startfrac = 0);
	~FPathTraverse();
	const divline_t &Trace() const { return trace; }
	// [Doruk-Aksoy] features/portals: goes on past a passable portal line met from its front, `pos` carried along; false for any other intercept.
	bool PortalRelocate(const intercept_t *in, int flags, FPortalPos &pos);
	// [Doruk-Aksoy] And past a linked plane met `frac` along, everything moved by its displacement.
	void PortalRelocate(const fixedvec2 &displacement, int flags, fixed_t frac);
};


#define PT_ADDLINES 	1
#define PT_ADDTHINGS	2
#define PT_COMPATIBLE	4
#define PT_DELTA		8		// x2,y2 is passed as a delta, not as an endpoint

AActor *P_BlockmapSearch (AActor *mo, int distance, AActor *(*check)(AActor*, int, void *), void *params = NULL);
AActor *P_RoughMonsterSearch (AActor *mo, int distance, bool onlyseekable=false, bool frontonly=false, double fov=0);

//
// P_MAP
//

struct FCheckPosition
{
	// in
	AActor			*thing;
	fixed_t			x;
	fixed_t			y;
	fixed_t			z;

	// out
	sector_t		*sector;
	fixed_t			floorz;
	fixed_t			ceilingz;
	fixed_t			dropoffz;
	// [Doruk-Aksoy] The largest floor drop across any one line the box crosses, which tells a staircase from a cliff (features/monster-stairs).
	fixed_t			maxlinedrop;
	fixed_t			middlefloorz;	// [Doruk-Aksoy] features/monster-stairs: the floor under the box's middle alone, before its lines raise floorz
	FTextureID		floorpic;
	sector_t		*floorsector;
	FTextureID		ceilingpic;
	sector_t		*ceilingsector;
	bool			touchmidtex;
	bool			abovemidtex;
	bool			floatok;
	bool			FromPMove;
	line_t			*ceilingline;
	// [rc4l] ...and the line that raised the FLOOR, which had no counterpart.
	//
	// A missile that will not climb a step is stopped by whichever line raised tm.floorz, and the
	// only record of a constraining line was the ceiling one. So the missile was reported as having
	// hit whatever line happened to be visited LAST -- BlockingLine is assigned by every clause that
	// narrows the box, and iteration continues past a block, so the last writer won. A mark was then
	// offered to a line the missile never touched.
	line_t			*floorline;
	// [Doruk-Aksoy] features/bounce: the refusing line the move ran into most directly, which a later line narrowing the box overwrote in BlockingLine.
	line_t			*refusedline;
	double			refusedheadon;
	AActor			*stepthing;
	AActor			*hardblocker;	// [Doruk-Aksoy] features/chase-trim: the thing that alone refused the last P_CheckPosition, else NULL
	// [RH] These are used by PIT_CheckThing and P_XYMovement to apply
	// ripping damage once per tic instead of once per move.
	bool			DoRipping;
	AActor			*LastRipped;
	int				PushTime;
	// [MGOOOOOO] Set by PIT_CheckThing when a +USERIPSTATE projectile lands a rip. The state
	// change is deliberately NOT applied there: SetState can run an action or end the state
	// chain, and AActor::Destroy unlinks from the blockmap -- doing that from inside the
	// blockmap iterator that is currently walking it is exactly the hazard the RIP_EXPLODE
	// path avoids. The mover applies it once, after the move (features/ripper).
	bool			RipStatePending;
	// [Doruk-Aksoy] features/portals: the last P_TryMove went through a line portal, and what it did to the move.
	bool			portalcrossed;
	zx::portaltable::PortalMove	portalmove;
	// [Doruk-Aksoy] uzdoom's: whether dropoffz was found past a linked floor, and a step up through a linked ceiling with the group it ends in.
	bool			dropoffisportal;
	bool			portalstep;
	int				portalgroup;

	FCheckPosition(bool rip=false)
	{
		DoRipping = rip;
		LastRipped = NULL;
		PushTime = 0;
		FromPMove = false;
		RipStatePending = false;
		portalcrossed = false;
		dropoffisportal = portalstep = false;
		portalgroup = 0;
		hardblocker = NULL;
		ceilingline = floorline = refusedline = NULL;
		refusedheadon = 0;
	}
};



// If "floatok" true, move would be ok
// if within "tmfloorz - tmceilingz".
extern msecnode_t		*sector_list;		// phares 3/16/98

extern TArray<line_t *> spechit;


bool	P_TestMobjLocation (AActor *mobj);
bool	P_IsBlockedByLine (AActor *actor, line_t *line);	// [Doruk-Aksoy] uzdoom@c4ed0cefd, for moving, sliding and polyobject pushes
bool	P_TestMobjZ (AActor *mobj, bool quick=true, AActor **pOnmobj = NULL);
bool	P_CheckPosition (AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm, bool actorsonly=false);
bool	P_CheckPosition (AActor *thing, fixed_t x, fixed_t y, bool actorsonly=false);
AActor	*P_CheckOnmobj (AActor *thing);
void	P_FakeZMovement (AActor *mo);
bool	P_TryMove (AActor* thing, fixed_t x, fixed_t y, int dropoff, const secplane_t * onfloor, FCheckPosition &tm, bool missileCheck = false);
bool	P_TryMove (AActor* thing, fixed_t x, fixed_t y, int dropoff, const secplane_t * onfloor = NULL);
bool	P_OldTryMove (AActor* thing, fixed_t x, fixed_t y, bool dropoff, bool onfloor = false);
bool	P_CheckMove(AActor *thing, fixed_t x, fixed_t y);
void	P_ApplyTorque(AActor *mo);
bool	P_TeleportMove (AActor* thing, fixed_t x, fixed_t y, fixed_t z, bool telefrag);	// [RH] Added z and telefrag parameters
void	P_PlayerStartStomp (AActor *actor);		// [RH] Stomp on things for a newly spawned player
void	P_SlideMove (AActor* mo, fixed_t tryx, fixed_t tryy, int numsteps);
void	P_OldSlideMove (AActor* mo);
bool	P_BounceWall (AActor *mo);
bool	P_BounceActor (AActor *mo, AActor *BlockingMobj, bool ontop);
bool	P_RipsThrough (const AActor *missile, const AActor *victim);	// [MGOOOOOO] features/ripper
bool	P_EnterRipState (AActor *mo, const FCheckPosition &tm);	// [MGOOOOOO] features/ripper: the deferred Rip state, true when it destroyed mo
bool	P_CheckSight (const AActor *t1, const AActor *t2, int flags=0);

enum ESightFlags
{
	SF_IGNOREVISIBILITY=1,
	SF_SEEPASTSHOOTABLELINES=2,
	SF_SEEPASTBLOCKEVERYTHING=4,
	SF_IGNOREWATERBOUNDARY=8
};

void	P_ResetSightCounters (bool full);
void	P_ResetSpawnCounters( void ); // [BC]
bool	P_TalkFacing (AActor *player);
void	P_UseLines (player_t* player);
bool	P_UsePuzzleItem (AActor *actor, int itemType);

enum
{
	FFCF_ONLYSPAWNPOS = 1,
	FFCF_SAMESECTOR = 2,
	FFCF_ONLY3DFLOORS = 4,	// includes 3D midtexes
	FFCF_3DRESTRICT = 8,	// ignore 3D midtexes and floors whose floorz are above thing's z
	FFCF_INCLUDE3DFLOORS = 16,	// [BB] Includes 3D floors even if FFCF_3DRESTRICT is set. Workaround for client side spawning.
	// [Doruk-Aksoy] features/portals, UZDoom's: linked planes are planes, and a line seen from past one leaves the floor or ceiling between alone.
	FFCF_NOPORTALS = 32,
	FFCF_NOFLOOR = 64,
	FFCF_NOCEILING = 128,
	FFCF_NODROPOFF = 256,	// the caller reads no lowfloor, so none is looked for past a linked floor
};
void	P_FindFloorCeiling (AActor *actor, int flags=0);

bool	P_ChangeSector (sector_t* sector, int crunch, int amt, int floorOrCeil, bool isreset);

// [Doruk-Aksoy] uzdoom FTranslatedLineTarget: what an aim or attack found, with where it was fired from and how it was turned as the target sees it past a line portal.
struct FTranslatedLineTarget
{
	AActor *linetarget;
	fixed_t x, y;	// the attack's start on the target's side, set when unlinked
	angle_t turn;	// how far the portals turned the attack
	bool unlinked;	// it went through a portal

	FTranslatedLineTarget(AActor *target = NULL) : linetarget(target), x(0), y(0), turn(0), unlinked(false) {}
	operator AActor *() const { return linetarget; }
	AActor *operator->() const { return linetarget; }
	AActor *Seekable() const { return unlinked ? NULL : linetarget; }	// what a seeker may home in on, no target in another place
	angle_t Turned(angle_t angle) const { return angle + turn; }	// an angle of the attacker's on the target's side
	angle_t AttackAngle(const AActor *source) const;	// from the attacker to the target, on the target's side
	angle_t AngleFrom(const AActor *source) const { return AttackAngle(source) - turn; }	// where the attacker turns to face it
};
fixed_t P_AimLineAttack (AActor *t1, angle_t angle, fixed_t distance, FTranslatedLineTarget *pLineTarget = NULL, fixed_t vrange=0, int flags = 0, AActor *target=NULL, AActor *friender=NULL);

enum	// P_AimLineAttack flags
{
	ALF_FORCENOSMART = 1,
	ALF_CHECK3D = 2,
	ALF_CHECKNONSHOOTABLE = 4,
	ALF_CHECKCONVERSATION = 8,
	ALF_NOFRIENDS = 16,

	// [Proteh] Don't use backwards reconciliation
	ALF_NOUNLAGGED = 32,
	// [AK] Forces allies to be checked, even when sv_shootthroughallies is enabled.
	ALF_FORCEALLYCHECK = 64,
	// [Kaori-Chani] The aim of a missile, which leaves from the shooter's body, not where their
	// screen showed them (UNLAGGED_Reconcile).
	ALF_MISSILEAIM = 128,
	// [Doruk-Aksoy] features/portals: aims through no line portal, for a caller that keeps only the target and would take it for near.
	ALF_PORTALRESTRICT = 256,
};

enum	// P_LineAttack flags
{
	LAF_ISMELEEATTACK = 1,
	LAF_NORANDOMPUFFZ = 2,
	LAF_NOIMPACTDECAL = 4,
	// [Doruk-Aksoy] uzdoom@10fabc3ab7: only a stand-in puff where the shot lands, returned unsent, with no damage, sound or mark.
	LAF_NOINTERACT = 8,
};

AActor *P_LineAttack (AActor *t1, angle_t angle, fixed_t distance, int pitch, int damage, FName damageType, const PClass *pufftype, int flags = 0, FTranslatedLineTarget *victim = NULL, int *actualdamage = NULL);
AActor *P_LineAttack (AActor *t1, angle_t angle, fixed_t distance, int pitch, int damage, FName damageType, FName pufftype, int flags = 0, FTranslatedLineTarget *victim = NULL, int *actualdamage = NULL);
AActor *P_LinePickActor (AActor *t1, angle_t angle, fixed_t distance, int pitch, DWORD actorMask, DWORD wallMask);
void	P_TraceBleed (int damage, fixed_t x, fixed_t y, fixed_t z, AActor *target, angle_t angle, int pitch);
void	P_TraceBleed (int damage, AActor *target, angle_t angle, int pitch);
void	P_TraceBleed (int damage, AActor *target, AActor *missile);		// missile version
void	P_TraceBleed (int damage, const FTranslatedLineTarget &target, AActor *source);	// [Doruk-Aksoy] of an attack through a portal as well
void	P_TraceBleed (int damage, AActor *target);		// random direction version
bool	P_HitFloor (AActor *thing);
// [Doruk-Aksoy] uzdoom@12d1afcc4e: P_HitWater's flags, and ours for a splash a client makes for itself and nobody is sent.
enum EHitWaterFlags
{
	THW_SMALL		= 1 << 0,
	THW_NOVEL		= 1 << 1,
	THW_FUA_LOCAL	= 1 << 2,
};
bool	P_HitWater (AActor *thing, sector_t *sec, fixed_t splashx = FIXED_MIN, fixed_t splashy = FIXED_MIN, fixed_t splashz=FIXED_MIN, bool checkabove = false, bool alert = true, int flags = 0);
void	P_CheckSplash(AActor *self, fixed_t distance);
// [Doruk-Aksoy] uzdoom@f76524f459: a railgun's parameters as one struct, fixed-point here.
struct FRailParams
{
	AActor *source = NULL;
	int damage = 0;
	int offset_xy = 0;
	fixed_t offset_z = 0;
	int color1 = 0, color2 = 0;
	float maxdiff = 0;
	int flags = 0;
	const PClass *puff = NULL;
	angle_t angleoffset = 0;
	angle_t pitchoffset = 0;
	fixed_t distance = 8192*FRACUNIT;
	int duration = 0;
	float sparsity = 1.0;
	float drift = 1.0;
	const PClass *spawnclass = NULL;
	// [Doruk-Aksoy] uzdoom@6a6836b1e7: the angle the trail's spiral starts at.
	int SpiralOffset = 270;
	// [Doruk-Aksoy] uzdoom@2d4eb8dde4: how many actors the rail hits before it stops, 0 for all.
	int limit = 0;
};

void	P_RailAttack (const FRailParams &p);	// [RH] Shoot a railgun
fixed_t	P_RailShootZ (const AActor *source, fixed_t offset_z, int flags);	// [Doruk-Aksoy] the height a rail fires from, shared with the shadow check
void	P_RailAttackWithPossibleSpread (FRailParams p);	// [BB] Shoot a railgun with spread applied if necessary

enum	// P_RailAttack / A_RailAttack / A_CustomRailgun / P_DrawRailTrail flags
{	
	RAF_SILENT = 1,
	RAF_NOPIERCE = 2,
	RAF_EXPLICITANGLE = 4,
	RAF_FULLBRIGHT = 8,
	RAF_CENTERZ = 16,
	// [Doruk-Aksoy] uzdoom@4d6532d303: the rail's puffs spawn at the hit's own height.
	RAF_NORANDOMPUFFZ = 32,
};


bool	P_CheckMissileSpawn (AActor *missile, fixed_t maxdist, bool bExplode = true, bool bClientHasMissile = true); // [RK] Added bClientHasMissile
void	P_PlaySpawnSound(AActor *missile, AActor *spawner);

// [RH] Position the chasecam
void	P_AimCamera (AActor *t1, fixed_t &x, fixed_t &y, fixed_t &z, sector_t *&sec, struct FTraceResults &trace);	// [Doruk-Aksoy] trace: how its way from the actor went, through portals too

// [RH] Means of death
enum
{
	RADF_HURTSOURCE = 1,
	RADF_NOIMPACTDAMAGE = 2,
	RADF_SOURCEISSPOT = 4,
	RADF_NODAMAGE = 8,
	RADF_THRUSTZ = 16,	// [Doruk-Aksoy] uzdoom: these five as features/decorate-uzdoom's radiusattack_compute reads them
	RADF_THRUSTLESS = 64,
	RADF_NOALLIES = 128,
	RADF_CIRCULAR = 256,
	RADF_CIRCULARTHRUST = 512,
};
void	P_RadiusAttack (AActor *spot, AActor *source, int damage, double distance,
						FName damageType, int flags, double fulldamagedistance=0, FName species=NAME_None);

void	P_DelSector_List();
void	P_DelSeclist(msecnode_t *);							// phares 3/16/98
void	P_CreateSecNodeList(AActor*,fixed_t,fixed_t);		// phares 3/14/98
void	P_DiscardSecnodeReplay();		// [Doruk-Aksoy] features/relink-in-place: a link that builds no list still uses up the recording
bool	P_MoverChecksThings(const AActor *mover);	// [Doruk-Aksoy] features/swept-missiles: whether P_CheckPosition walks the things near the mover
int		P_GetMoveFactor(const AActor *mo, int *frictionp);	// phares  3/6/98
int		P_GetFriction(const AActor *mo, int *frictionfactor);
bool	Check_Sides(AActor *, int, int);					// phares

// [RH] 
const secplane_t * P_CheckSlopeWalk (AActor *actor, fixed_t &xmove, fixed_t &ymove);

// [TP]
bool P_CheckUnblock ( AActor *pActor1, AActor *pActor2 );

//----------------------------------------------------------------------------------
//
// Added so that in the source there's a clear distinction between
// game engine and renderer specific calls.
// (For ZDoom itself this doesn't make any difference here but for GZDoom it does.)
//
//----------------------------------------------------------------------------------
subsector_t *P_PointInSubsector (fixed_t x, fixed_t y);
inline sector_t *P_PointInSector(fixed_t x, fixed_t y)
{
	return P_PointInSubsector(x,y)->sector;
}

//
// P_SETUP
//
extern BYTE*			rejectmatrix;	// for fast sight rejection
extern int*				blockmaplump;	// offsets in blockmap are from here

extern int*				blockmap;
extern int				bmapwidth;
extern int				bmapheight; 	// in mapblocks
extern fixed_t			bmaporgx;
extern fixed_t			bmaporgy;		// origin of block map
extern FBlockNode**		blocklinks; 	// for thing chains



//
// P_INTER
//
void P_TouchSpecialThing (AActor *special, AActor *toucher);
int  P_DamageMobj (AActor *target, AActor *inflictor, AActor *source, int damage, FName mod, int flags=0, angle_t angle=0);	// [Doruk-Aksoy] angle: DMG_USEANGLE's
int  P_DamageLineTarget (const FTranslatedLineTarget &target, AActor *inflictor, AActor *source, int damage, FName mod, int flags=0);	// [Doruk-Aksoy] thrust along the attack
bool P_TriggerPainChance (AActor *target, FName mod, bool forcedPain, bool sends, FName stateType = NAME_None, bool *felt = NULL);	// [Doruk-Aksoy] features/decorate-methods and features/tic-pain
void P_PoisonMobj (AActor *target, AActor *inflictor, AActor *source, int damage, int duration, int period, FName type);
bool P_GiveBody (AActor *actor, int num, int max=0);
void P_StealLife (AActor *self, int amount, int max, bool stealArmor, const PClass *armorbonustype);	// [Doruk-Aksoy] A_Saw and A_CustomPunch
bool P_TakeItemBy (AActor *owner, class AInventory *item, int amount, bool tellClients = true);	// [Doruk-Aksoy] ACS TakeInventory and A_SetInventory
bool P_SetInventory (AActor *owner, const PClass *itemtype, int amount, bool beyondMax, bool tellClients);	// [Doruk-Aksoy] A_SetInventory and DECORATE's SetInventory
bool P_PoisonPlayer (player_t *player, AActor *poisoner, AActor *source, int poison);
void P_PoisonDamage (player_t *player, AActor *source, int damage, bool playPainSound);

enum EDmgFlags
{
	DMG_NO_ARMOR = 1,
	DMG_INFLICTOR_IS_PUFF = 2,
	DMG_THRUSTLESS = 4,
	DMG_FORCED = 8,
	DMG_NO_FACTOR = 16,
	DMG_PLAYERATTACK = 32,
	DMG_FOILINVUL = 64,
	// [rc4l] uzdoom@d1dc6fd59 and c01d1a800: two of the three reserved values are now used, at the
	// numbers they were reserved for.
	DMG_FOILBUDDHA = 128,
	DMG_NO_PROTECT = 256,
	DMG_USEANGLE = 512,		// [Doruk-Aksoy] the thrust takes P_DamageMobj's angle, not the way from the attacker
	DMG_NO_PAIN = 1024,		// skip the victim's pain state entirely (uzdoom p_local.h)
};


// ===== PO_MAN =====

typedef enum
{
	PODOOR_NONE,
	PODOOR_SLIDE,
	PODOOR_SWING,
} podoortype_t;

bool EV_RotatePoly (line_t *line, int polyNum, int speed, int byteAngle, int direction, bool overRide);
bool EV_MovePoly (line_t *line, int polyNum, int speed, angle_t angle, fixed_t dist, bool overRide);
bool EV_MovePolyTo (line_t *line, int polyNum, int speed, fixed_t x, fixed_t y, bool overRide);
bool EV_OpenPolyDoor (line_t *line, int polyNum, int speed, angle_t angle, int delay, int distance, podoortype_t type);
bool EV_StopPoly (int polyNum);


// [RH] Data structure for P_SpawnMapThing() to keep track
//		of polyobject-related things.
struct polyspawns_t
{
	polyspawns_t *next;
	fixed_t x;
	fixed_t y;
	short angle;
	short type;
};

extern int po_NumPolyobjs;
extern polyspawns_t *polyspawns;	// [RH] list of polyobject things to spawn


void PO_Init ();
bool PO_Busy (int polyobj);
FPolyObj *PO_GetPolyobj(int polyNum);

//
// P_SPEC
//
#include "p_spec.h"

bool P_AlignFlat (int linenum, int side, int fc);

struct SnapPolyEntry;	// [Kaori-Chani] features/net-snapshot/format.h

// [BB] Moved here from po_man.cpp
class DPolyAction : public DThinker
{
	DECLARE_CLASS (DPolyAction, DThinker)
	HAS_OBJECT_POINTERS
public:
	DPolyAction (int polyNum);
	void Serialize (FArchive &arc);
	void Destroy();
	void Stop();
	int GetSpeed() const { return m_Speed; }

	// [Kaori-Chani] features/net-snapshot: the next action on the same polyobject
	// (FPolyObj::snapActions), in creation order. Defaulted, as the list head is.
	DPolyAction *	m_SnapNext = NULL;
	BYTE	m_SnapGen = 0;			// [Kaori-Chani] the record entry this follows; 0 = none
	bool	m_SnapSeen = false;		// [Kaori-Chani] made by a record, on a client
	bool	m_SnapBlocked = false;	// [Kaori-Chani] server: the last move failed; client: as told
	bool	m_SnapLegacy = false;	// [Kaori-Chani] made by a legacy handler, dropped at gate-on

	// [Kaori-Chani] The whole polyobject, from any of its actions; server only.
	// [Kaori-Chani] features/net-snapshot: wraps each class's TickPoly in the captures.
	void	Tick ();
	virtual void	TickPoly () { }
	void	SnapCapture ();
	// [Kaori-Chani] This action as a record entry and back; SnapType 0xFF for none.
	virtual BYTE	SnapType () const;
	virtual void	SnapFill ( SnapPolyEntry & e ) const;
	virtual void	SnapLoad ( const SnapPolyEntry & e );
	// [Kaori-Chani] Client: the countdown ran out and the GONE has not come.
	virtual bool	SnapDone () const;
	// [Kaori-Chani] Client: a door's wait.
	virtual bool	SnapWaiting () const { return false; }
	bool	SnapMoving () const { return !m_SnapBlocked && !SnapDone( ) && !SnapWaiting( ); }

	void StopInterpolation ();

	void	SetSpeed( LONG lSpeed );

	LONG	GetDist( void );
	void	SetDist( LONG lDist );

	LONG	GetPolyObj( void );

	virtual void UpdateToClient( ULONG ulClient ); // [WS] We need this here.
protected:
	DPolyAction ();
	int m_PolyObj;
	int m_Speed;
	int m_Dist;
	TObjPtr<DInterpolation> m_Interpolation;

	void SetInterpolation ();
	bool	SnapHolds ();	// [Kaori-Chani] client: held or done, counted

	friend void ThrustMobj (AActor *actor, seg_t *seg, FPolyObj *po);
};

class DRotatePoly : public DPolyAction
{
	DECLARE_CLASS (DRotatePoly, DPolyAction)
public:
	DRotatePoly (int polyNum);
	// [Kaori-Chani] features/net-snapshot: was Tick, which the base now wraps.
	void TickPoly ();
	void UpdateToClient( ULONG ulClient );
	BYTE SnapType () const;		// [Kaori-Chani]
	bool SnapDone () const;		// [Kaori-Chani]

private:
	DRotatePoly ();

	friend bool EV_RotatePoly (line_t *line, int polyNum, int speed, int byteAngle, int direction, bool overRide);
};


class DMovePoly : public DPolyAction
{
	DECLARE_CLASS (DMovePoly, DPolyAction)
public:
	DMovePoly (int polyNum);
	void Serialize (FArchive &arc);
	// [Kaori-Chani] features/net-snapshot: was Tick, which the base now wraps.
	void TickPoly ();
	virtual void UpdateToClient( ULONG ulClient ); // [WS] This needs to be virtual.
	BYTE SnapType () const;							// [Kaori-Chani]
	void SnapFill ( SnapPolyEntry & e ) const;		// [Kaori-Chani]
	void SnapLoad ( const SnapPolyEntry & e );		// [Kaori-Chani]
	bool SnapDone () const;							// [Kaori-Chani]

	LONG	GetAngle( void );
	void	SetAngle( LONG lAngle );

	LONG	GetXSpeed( void );
	void	SetXSpeed( LONG lSpeed );

	LONG	GetYSpeed( void );
	void	SetYSpeed( LONG lSpeed );
protected:
	DMovePoly ();
	int m_Angle;
	fixed_t m_xSpeed; // for sliding walls
	fixed_t m_ySpeed;

	friend bool EV_MovePoly (line_t *line, int polyNum, int speed, angle_t angle, fixed_t dist, bool overRide);
};

class DMovePolyTo : public DPolyAction
{
	DECLARE_CLASS(DMovePolyTo, DPolyAction)
public:
	DMovePolyTo(int polyNum);
	void Serialize(FArchive &arc);
	// [Kaori-Chani] features/net-snapshot: was Tick, which the base now wraps.
	void TickPoly ();
	void UpdateToClient( ULONG ulClient );	// [MGOOOOOO]
	BYTE SnapType () const;							// [Kaori-Chani]
	void SnapFill ( SnapPolyEntry & e ) const;		// [Kaori-Chani]
	void SnapLoad ( const SnapPolyEntry & e );		// [Kaori-Chani]
	bool SnapDone () const;							// [Kaori-Chani]
protected:
	DMovePolyTo();
	fixed_t m_xSpeed;
	fixed_t m_ySpeed;
	fixed_t m_xTarget;
	fixed_t m_yTarget;

	// [rc4l] x/y are fixed_t (they were int only because fixed_t used to be int); this friend
	// must match the real EV_MovePolyTo signature or it stops being a friend once fixed_t is
	// wider than int.
	friend bool EV_MovePolyTo(line_t *line, int polyNum, int speed, fixed_t x, fixed_t y, bool overRide);
};


class DPolyDoor : public DMovePoly
{
	DECLARE_CLASS (DPolyDoor, DMovePoly)
public:
	DPolyDoor (int polyNum, podoortype_t type);
	void Serialize (FArchive &arc);
	// [Kaori-Chani] features/net-snapshot: was Tick, which the base now wraps.
	void TickPoly ();
	void UpdateToClient( ULONG ulClient );
	BYTE SnapType () const;							// [Kaori-Chani]
	void SnapFill ( SnapPolyEntry & e ) const;		// [Kaori-Chani]
	void SnapLoad ( const SnapPolyEntry & e );		// [Kaori-Chani]
	bool SnapDone () const;							// [Kaori-Chani]
	bool SnapWaiting () const { return m_Tics != 0; }	// [Kaori-Chani]

	LONG	GetDirection( void );
	void	SetDirection( LONG lDirection );

	LONG	GetTotalDist( void );
	void	SetTotalDist( LONG lDist );

	bool	GetClose( void );
	void	SetClose( bool bClose );

protected:
	int m_Direction;
	int m_TotalDist;
	int m_Tics;
	int m_WaitTics;
	podoortype_t m_Type;
	bool m_Close;

	friend bool EV_OpenPolyDoor (line_t *line, int polyNum, int speed, angle_t angle, int delay, int distance, podoortype_t type);
private:
	DPolyDoor ();
};

// [AK] A namespace containing everything used to control the free chasecam.
namespace FreeChasecam
{
	bool IsBeingUsed( void );
	bool IsBeingUsed( player_t *player );
	void Reset( void );

	// The current angle of the free chasecam.
	extern angle_t cameraAngle;

	// The current pitch of the free chasecam.
	extern fixed_t cameraPitch;

	// Checks if the local player is (or was) using the free chasecam.
	// This offers a means of checking when the local player's using it
	// during demo playback, so their angle and pitch don't update in
	// P_PlayerThink (i.e. the player isn't supposed to look around).
	extern bool enabled;
};

#endif	// __P_LOCAL__
