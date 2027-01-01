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
//		Refresh/rendering module, shared data struct definitions.
//
//-----------------------------------------------------------------------------


#ifndef __R_DEFS_H__
#define __R_DEFS_H__

#include "doomdef.h"
#include "templates.h"
#include "memarena.h"

// Some more or less basic data types
// we depend on.
#include "m_fixed.h"

// We rely on the thinker data struct
// to handle sound origins in sectors.
// SECTORS do store MObjs anyway.
#include "actor.h"
struct FLightNode;
struct FGLSection;
struct seg_t;

#include "dthinker.h"

#define MAXWIDTH 5760
#define MAXHEIGHT 3600

const WORD NO_INDEX = 0xffffu;
const DWORD NO_SIDE = 0xffffffffu;

// Silhouette, needed for clipping Segs (mainly)
// and sprites representing things.
enum
{
	SIL_NONE,
	SIL_BOTTOM,
	SIL_TOP,
	SIL_BOTH
};

extern size_t MaxDrawSegs;


//
// INTERNAL MAP TYPES
//	used by play and refresh
//

//
// Your plain vanilla vertex.
// Note: transformed values not buffered locally,
//	like some DOOM-alikes ("wt", "WebView") did.
//
enum
{
	VERTEXFLAG_ZCeilingEnabled = 0x01,
	VERTEXFLAG_ZFloorEnabled   = 0x02
};
struct vertexdata_t
{
	fixed_t zCeiling, zFloor;
	DWORD flags;
};
// [rc4l] features/gamecopy: what the renderer reads of a vertex, which the vertex holds live and its render copy `rc` holds as drawn.
struct VertexState
{
	fixed_t x, y;
};

struct vertex_t
{
	fixed_t x, y;

	float fx, fy;		// Floating point coordinates of this vertex (excluding polyoblect translation!)
	angle_t viewangle;	// precalculated angle for clipping
	int angletime;		// recalculation time for view angle
	bool dirty;			// something has changed and needs to be recalculated
	int numheights;
	int numsectors;
	sector_t ** sectors;
	float * heightlist;
	VertexState rc;   // [rc4l] features/gamecopy: as the renderer draws it
	bool rcDirty;     // [rc4l] features/gamecopy: the heights round it moved in the copy, which the renderer clears once it has recomputed them

	vertex_t()
	{
		x = y = 0;
		fx = fy = 0;
		angletime = 0;
		viewangle = 0;
		dirty = true;
		numheights = numsectors = 0;
		sectors = NULL;
		heightlist = NULL;
		rc.x = rc.y = 0;
		rcDirty = true;
	}

	bool operator== (const vertex_t &other)
	{
		return x == other.x && y == other.y;
	}

	bool operator!= (const vertex_t &other)
	{
		return x != other.x || y != other.y;
	}

	void clear()
	{
		x = y = 0;
	}

	angle_t GetClipAngle();
};

// Forward of LineDefs, for Sectors.
struct line_t;

class player_t;
class FScanner;
class FBitmap;
struct FCopyInfo;
class DInterpolation;
class FArchive;

enum
{
	UDMF_Line,
	UDMF_Side,
	UDMF_Sector,
	UDMF_Thing
};


struct FUDMFKey
{
	enum
	{
		UDMF_Int,
		UDMF_Float,
		UDMF_String
	};

	FName Key;
	int Type;
	int IntVal;
	double FloatVal;
	FString StringVal;

	FUDMFKey()
	{
	}

	FUDMFKey& operator =(int val)
	{
		Type = UDMF_Int;
		IntVal = val;
		FloatVal = val;
		StringVal = "";
		return *this;
	}

	FUDMFKey& operator =(double val)
	{
		Type = UDMF_Float;
		IntVal = int(val);
		FloatVal = val;
		StringVal = "";
		return *this;
	}

	FUDMFKey& operator =(const FString &val)
	{
		Type = UDMF_String;
		IntVal = strtol(val, NULL, 0);
		FloatVal = strtod(val, NULL);
		StringVal = val;
		return *this;
	}

};

class FUDMFKeys : public TArray<FUDMFKey>
{
public:
	void Sort();
	FUDMFKey *Find(FName key);
};

//
// The SECTORS record, at runtime.
// Stores things/mobjs.
//
class DSectorEffect;
struct sector_t;
struct line_t;
struct FRemapTable;

enum
{
	SECSPAC_Enter		= 1,	// Trigger when player enters
	SECSPAC_Exit		= 2,	// Trigger when player exits
	SECSPAC_HitFloor	= 4,	// Trigger when player hits floor
	SECSPAC_HitCeiling	= 8,	// Trigger when player hits ceiling
	SECSPAC_Use			= 16,	// Trigger when player uses
	SECSPAC_UseWall		= 32,	// Trigger when player uses a wall
	SECSPAC_EyesDive	= 64,	// Trigger when player eyes go below fake floor
	SECSPAC_EyesSurface = 128,	// Trigger when player eyes go above fake floor
	SECSPAC_EyesBelowC	= 256,	// Trigger when player eyes go below fake ceiling
	SECSPAC_EyesAboveC	= 512,	// Trigger when player eyes go above fake ceiling
	SECSPAC_HitFakeFloor= 1024,	// Trigger when player hits fake floor
	SECSPAC_DamageFloor = 1<<11,	// [Doruk-Aksoy] features/destructible: the floor is damaged
	SECSPAC_DamageCeiling=1<<12,	// [Doruk-Aksoy] the ceiling is damaged
	SECSPAC_DeathFloor	= 1<<13,	// [Doruk-Aksoy] the floor reaches 0 health
	SECSPAC_DeathCeiling= 1<<14,	// [Doruk-Aksoy] the ceiling reaches 0 health
	SECSPAC_Damage3D	= 1<<15,	// [Doruk-Aksoy] a 3D floor it controls is damaged
	SECSPAC_Death3D		= 1<<16,	// [Doruk-Aksoy] a 3D floor it controls reaches 0 health
};

class ASectorAction : public AActor
{
	DECLARE_CLASS (ASectorAction, AActor)
public:
	void Destroy ();
	void BeginPlay ();
	void Activate (AActor *source);
	void Deactivate (AActor *source);
	// [rc4l] uzdoom@e49e926bd made TriggerAction non-virtual and moved the overridable part to
	// DoTriggerAction, so the base can act once around every subclass (that is what lets a sector
	// action remove itself after triggering). Zandronum's PrepareForHiding and
	// RemoveFromSectorActionsList below are ours and stay put.
	bool TriggerAction (AActor *triggerer, int activationType);
	// [BB] Added PrepareForHiding ();
	virtual void PrepareForHiding ();
protected:
	virtual bool DoTriggerAction (AActor *triggerer, int activationType);
	bool CheckTrigger (AActor *triggerer) const;
	// [BB] Added RemoveFromSectorActionsList ();
	void RemoveFromSectorActionsList ();
};

class ASkyViewpoint;

// [rc4l] A plane's equation and what it answers, apart from Zandronum's unlagged history, so a sector's render copy holds the plane without it.
struct secplane_core_t
{
	// the plane is defined as a*x + b*y + c*z + d = 0
	// ic is 1/c, for faster Z calculations

	fixed_t a, b, c, d, ic;

	// Returns < 0 : behind; == 0 : on; > 0 : in front
	int PointOnSide (fixed_t x, fixed_t y, fixed_t z) const
	{
		return (int)(TMulScale16(a,x, b,y, c,z) + d);
	}

	// Returns the value of z at (0,0) This is used by the 3D floor code which does not handle slopes
	fixed_t Zat0 () const
	{
		return ic < 0 ? d : -d;
	}

	// Returns the value of z at (x,y)
	fixed_t ZatPoint (fixed_t x, fixed_t y) const
	{
		return FixedMul (ic, -d - DMulScale16 (a, x, b, y));
	}

	// Returns the value of z at (x,y) as a double
	double ZatPoint (double x, double y) const
	{
		return (double(d) + double(a)*x + double(b)*y) * double(ic) / (-65536.0 * 65536.0);
	}

	// [rc4l] 32-bit ints (FLOAT2FIXED's result) would silently take the double overload and come back in map units, not fixed.
	double ZatPoint (SDWORD x, SDWORD y) const = delete;

	// Returns the value of z at vertex v
	fixed_t ZatPoint (const vertex_t *v) const
	{
		return FixedMul (ic, -d - DMulScale16 (a, v->x, b, v->y));
	}

	// Returns the value of z at (x,y) if d is equal to dist
	fixed_t ZatPointDist (fixed_t x, fixed_t y, fixed_t dist) const
	{
		return FixedMul (ic, -dist - DMulScale16 (a, x, b, y));
	}

	// Returns the value of z at vertex v if d is equal to dist
	fixed_t ZatPointDist (const vertex_t *v, fixed_t dist)
	{
		return FixedMul (ic, -dist - DMulScale16 (a, v->x, b, v->y));
	}

	// Flips the plane's vertical orientiation, so that if it pointed up,
	// it will point down, and vice versa.
	void FlipVert ()
	{
		a = -a;
		b = -b;
		c = -c;
		d = -d;
		ic = -ic;
	}

	// Returns true if 2 planes are the same
	bool operator== (const secplane_core_t &other) const
	{
		return a == other.a && b == other.b && c == other.c && d == other.d;
	}

	// Returns true if 2 planes are different
	// [rc4l] On the core so a sector's render copy clips its planes the same way; only the equation is copied.
	bool CopyPlaneIfValid (secplane_core_t *dest, const secplane_core_t *opp) const;

	bool operator!= (const secplane_core_t &other) const
	{
		return a != other.a || b != other.b || c != other.c || d != other.d;
	}

	// Moves a plane up/down by hdiff units
	void ChangeHeight (fixed_t hdiff)
	{
		d = d - FixedMul (hdiff, c);
	}

	// Moves a plane up/down by hdiff units
	fixed_t GetChangedHeight (fixed_t hdiff)
	{
		return d - FixedMul (hdiff, c);
	}

	// Returns how much this plane's height would change if d were set to oldd
	fixed_t HeightDiff (fixed_t oldd) const
	{
		return FixedMul (oldd - d, ic);
	}

	// Returns how much this plane's height would change if d were set to oldd
	fixed_t HeightDiff (fixed_t oldd, fixed_t newd) const
	{
		return FixedMul (oldd - newd, ic);
	}

	fixed_t PointToDist (fixed_t x, fixed_t y, fixed_t z) const
	{
		return -TMulScale16 (a, x, y, b, z, c);
	}

	fixed_t PointToDist (const vertex_t *v, fixed_t z) const
	{
		return -TMulScale16 (a, v->x, b, v->y, z, c);
	}

};

struct secplane_t : secplane_core_t
{
	// [Spleen] Store the old D's of the plane for unlagged support
	fixed_t		unlaggedD[UNLAGGEDTICS];
	fixed_t		restoreD;
};

FArchive &operator<< (FArchive &arc, secplane_t &plane);


#include "p_3dfloors.h"
#include "features/portals/computation/portals_compute.h"
struct subsector_t;
struct sector_t;
struct side_t;
extern bool gl_plane_reflection_i;
struct FPortal;

// Ceiling/floor flags
enum
{
	PLANEF_ABSLIGHTING	= 1,	// floor/ceiling light is absolute, not relative
	PLANEF_BLOCKED		= 2,	// can not be moved anymore.
	PLANEF_ADDITIVE		= 4,	// rendered additive
	PLANEF_SPRINGPAD		= 8,	// [BC] Floor bounces actors up at the same velocity they landed on it with.	
	// [Doruk-Aksoy] features/portals: UZDoom's portal plane flags past our own four, kept from UDMF and read by nothing yet.
	PLANEF_NORENDER		= zx::portaltable::kPlanefNoRender,
	PLANEF_NOPASS		= zx::portaltable::kPlanefNoPass,
	PLANEF_BLOCKSOUND	= zx::portaltable::kPlanefBlockSound,
	PLANEF_DISABLED		= zx::portaltable::kPlanefDisabled,
	PLANEF_OBSTRUCTED	= zx::portaltable::kPlanefObstructed,
	PLANEF_LINKED		= zx::portaltable::kPlanefLinked,
};

// Internal sector flags
enum
{
	SECF_FAKEFLOORONLY	= 2,	// when used as heightsec in R_FakeFlat, only copies floor
	SECF_CLIPFAKEPLANES = 4,	// as a heightsec, clip planes to target sector's planes
	SECF_NOFAKELIGHT	= 8,	// heightsec does not change lighting
	SECF_IGNOREHEIGHTSEC= 16,	// heightsec is only for triggering sector actions
	SECF_UNDERWATER		= 32,	// sector is underwater
	SECF_FORCEDUNDERWATER= 64,	// sector is forced to be underwater
	SECF_UNDERWATERMASK	= 32+64,
	SECF_DRAWN			= 128,	// sector has been drawn at least once
	SECF_HIDDEN			= 256,	// Do not draw on textured automap
	SECF_NOFLOORSKYBOX	= 512,	// [Doruk-Aksoy] a save before features/portals' table: the floor ignored the default skybox
	SECF_NOCEILINGSKYBOX	= 1024,	// [Doruk-Aksoy] the same for the ceiling
	SECF_RETURNZONE		= 2048,	// [BC] Flags should be immediately returned if they're dropped within this sector (lava sectors, unreachable sectors, etc.).
	SECF_LIFT			= 4096,	// [Doruk-Aksoy] uzdoom@196a4c0b3: a repeatable lift line tags this sector, for MBF monster AI
	SECF_NOSKYWALLS		= 8192,	// [Doruk-Aksoy] features/udmf-keys: UDMF noskywalls, no sky walls on lines into this sector (UZDoom's SECMF_NOSKYWALLS)
	SECF_TRANSFERCOLORS	= 16384,	// [Doruk-Aksoy] features/udmf-keys: a FakeFlat copy whose material colours are its heightsec's (CopyColors), never on a level sector
};

enum
{
	SECF_SILENT			= 1,	// actors in sector make no noise
	SECF_NOFALLINGDAMAGE= 2,	// No falling damage in this sector
	SECF_FLOORDROP		= 4,	// all actors standing on this floor will remain on it when it lowers very fast.
	SECF_NORESPAWN		= 8,	// players can not respawn in this sector
	SECF_NOATTACK		= 2048,	// [Doruk-Aksoy] uzdoom@8cac2d8c84: monsters cannot start attacks in this sector, UZDoom's bit so Sector_ChangeFlags sets it too
};

enum
{
	PL_SKYFLAT = 0x40000000
};

struct FDynamicColormap;


struct FLinkedSector
{
	sector_t *Sector;
	int Type;
};


// this substructure contains a few sector properties that are stored in dynamic arrays
// These must not be copied by R_FakeFlat etc. or bad things will happen.
struct extsector_t
{
	// Boom sector transfer information
	struct fakefloor
	{
		TArray<sector_t *> Sectors;
	} FakeFloor;

	// 3DMIDTEX information
	struct midtex
	{
		struct plane
		{
			TArray<sector_t *> AttachedSectors;		// all sectors containing 3dMidtex lines attached to this sector
			TArray<line_t *> AttachedLines;			// all 3dMidtex lines attached to this sector
			fixed_t MoveDistance;					// [Dusk] how far from the inital position is the plane at?
		} Floor, Ceiling;
	} Midtex;

	// Linked sector information
	struct linked
	{
		struct plane
		{
			TArray<FLinkedSector> Sectors;
		} Floor, Ceiling;
	} Linked;

	// 3D floors
	struct xfloor
	{
		TDeletingArray<F3DFloor *>		ffloors;		// 3D floors in this sector
		TArray<lightlist_t>				lightlist;		// 3D light list
		TArray<sector_t*>				attached;		// 3D floors attached to this sector
	} XFloor;

	// [rc4l] features/gamecopy: the 3D floors and light list as the renderer reads them, copies whose planes and light levels are the render copy's.
	struct xfloorcopy
	{
		TArray<F3DFloor *>				ffloors;
		TArray<lightlist_t>				lightlist;
	} rcXFloor;

	TArray<vertex_t *> vertices;
	
	void Serialize(FArchive &arc);
};

struct FTransform
{
	// killough 3/7/98: floor and ceiling texture offsets
	fixed_t xoffs, yoffs;

	// [RH] floor and ceiling texture scales
	fixed_t xscale, yscale;

	// [RH] floor and ceiling texture rotation
	angle_t angle;

	// base values
	fixed_t base_angle, base_yoffs;
};

// [rc4l] A sector plane's texture, light and placement, at namespace scope so a sector's render copy holds the same type.
struct sector_splane_t
{
	FTransform xform;
	int Flags;
	int Light;
	fixed_t alpha;
	FTextureID Texture;
	fixed_t TexZ;
	DWORD GlowColor;	// [Doruk-Aksoy] features/sector-glow: UZDoom's, 0 the flat's GLDEFS glow, 0xffffffff none, else its rgb
	float GlowHeight;
};

// [rc4l] features/gamecopy: a sector's reads, written once for the live sector and its render copy alike.
template <class S> struct SectorReads
{
	fixed_t GetXOffset(int pos) const
	{
		return self().planes[pos].xform.xoffs;
	}

	fixed_t GetYOffset(int pos, bool addbase = true) const
	{
		if (!addbase)
		{
			return self().planes[pos].xform.yoffs;
		}
		else
		{
			return self().planes[pos].xform.yoffs + self().planes[pos].xform.base_yoffs;
		}
	}

	fixed_t GetXScale(int pos) const
	{
		return self().planes[pos].xform.xscale;
	}

	fixed_t GetYScale(int pos) const
	{
		return self().planes[pos].xform.yscale;
	}

	angle_t GetAngle(int pos, bool addbase = true) const
	{
		if (!addbase)
		{
			return self().planes[pos].xform.angle;
		}
		else
		{
			return self().planes[pos].xform.angle + (angle_t)zx::raw(self().planes[pos].xform.base_angle);
		}
	}

	fixed_t GetAlpha(int pos) const
	{
		return self().planes[pos].alpha;
	}

	int GetFlags(int pos) const
	{
		return self().planes[pos].Flags;
	}

	int GetPlaneLight(int pos) const
	{
		return self().planes[pos].Light;
	}

	FTextureID GetTexture(int pos) const
	{
		return self().planes[pos].Texture;
	}

	fixed_t GetPlaneTexZ(int pos) const
	{
		return self().planes[pos].TexZ;
	}

	static short ClampLight(int level)
	{
		return (short)clamp(level, SHRT_MIN, SHRT_MAX);
	}

	int GetLightLevel() const
	{
		return self().lightlevel;
	}

	// [rc4l] Moved from p_sectors.cpp so the render copy answers the same way.
	int GetFloorLight () const
	{
		if (GetFlags(0) & PLANEF_ABSLIGHTING)
		{
			return GetPlaneLight(0);
		}
		else
		{
			return ClampLight(self().lightlevel + GetPlaneLight(0));
		}
	}

	int GetCeilingLight () const
	{
		if (GetFlags(1) & PLANEF_ABSLIGHTING)
		{
			return GetPlaneLight(1);
		}
		else
		{
			return ClampLight(self().lightlevel + GetPlaneLight(1));
		}
	}

	// [rc4l] The live sector's plane, or its copy's, which is a plane without the unlagged history.
	auto &GetSecPlane(int pos)
	{
		return pos == 0 ? self().floorplane : self().ceilingplane;
	}

	const auto &GetSecPlane(int pos) const
	{
		return pos == 0 ? self().floorplane : self().ceilingplane;
	}

	float GetReflect(int pos) const { return gl_plane_reflection_i ? self().reflect[pos] : 0; }

private:
	const S &self() const { return *static_cast<const S *>(this); }
	S &self() { return *static_cast<S *>(this); }
};

// [rc4l] features/gamecopy: what the renderer reads of a sector, which the sector holds live and its render copy `rc` holds as of the last tic (features/gamecopy/fields.h lists it).
struct SectorState : SectorReads<SectorState>
{
	sector_splane_t planes[2];
	secplane_core_t floorplane, ceilingplane;
	FDynamicColormap *ColorMap;
	int FogDensity;	// [Doruk-Aksoy] features/fog-density: UZDoom's sector fog density, 0 for the level's rules
	int special;	// [Doruk-Aksoy] uzdoom@057cc0678: an int, for MBF21's kill-monsters bit at 0x10000
	short lightlevel;
	WORD MoreFlags;
	DWORD Flags;
	float reflect[2];
};

// [Doruk-Aksoy] features/sector-damage: UZDoom's damage fields, the sector's own beside what its special does; a negative amount heals.
struct sectordamage_t
{
	int			amount;
	FNameNoInit	type;
	short		interval;	// tics between hurts, 0 or less read as 32
	short		leak;		// out of 256, the chance a hurt leaks through a normal radiation suit
	unsigned	flags;		// zx::sectordamage::Flag
};

// [Doruk-Aksoy] features/gamecopy: a sector or line whose copied fields changed, so a tic's end compares those noted instead of every one.
namespace zx { namespace gamecopy { void NoteSectorChanged(const sector_t *sector); void NoteLineChanged(const line_t *line); } }

struct sector_t : SectorReads<sector_t>
{
	// [Doruk-Aksoy] Tells features/gamecopy this sector's planes, light, colours, special or flags changed; code writing those fields directly calls it too.
	void NoteChanged() const { zx::gamecopy::NoteSectorChanged(this); }

	// Member functions
	bool IsLinked(sector_t *other, bool ceiling) const;
	fixed_t FindLowestFloorSurrounding (vertex_t **v) const;
	fixed_t FindHighestFloorSurrounding (vertex_t **v) const;
	fixed_t FindNextHighestFloor (vertex_t **v) const;
	fixed_t FindNextLowestFloor (vertex_t **v) const;
	fixed_t FindLowestCeilingSurrounding (vertex_t **v) const;			// jff 2/04/98
	fixed_t FindHighestCeilingSurrounding (vertex_t **v) const;			// jff 2/04/98
	fixed_t FindNextLowestCeiling (vertex_t **v) const;					// jff 2/04/98
	fixed_t FindNextHighestCeiling (vertex_t **v) const;				// jff 2/04/98
	fixed_t FindShortestTextureAround () const;							// jff 2/04/98
	fixed_t FindShortestUpperAround () const;							// jff 2/04/98
	sector_t *FindModelFloorSector (fixed_t floordestheight) const;		// jff 2/04/98
	sector_t *FindModelCeilingSector (fixed_t floordestheight) const;	// jff 2/04/98
	int FindMinSurroundingLight (int max) const;
	sector_t *NextSpecialSector (int type, sector_t *prev, bool skipVisited = false) const;		// [RH] [Doruk-Aksoy] skipVisited passes sectors marked with this validcount, as UZDoom's P_NextSpecialSectorVC
	fixed_t FindLowestCeilingPoint (vertex_t **v) const;
	fixed_t FindHighestFloorPoint (vertex_t **v) const;
	void AdjustFloorClip () const;
	// [BB] Added bInformClients and bExecuteOnClient.
	void SetColor(int r, int g, int b, int desat, bool bInformClients = true, bool bExecuteOnClient = false);
	// [BB] Added bInformClients and bExecuteOnClient.
	void SetFade(int r, int g, int b, bool bInformClients = true, bool bExecuteOnClient = false);
	void ClosestPoint(fixed_t x, fixed_t y, fixed_t &ox, fixed_t &oy) const;
	sector_t *GetHeightSec() const;
	// [Doruk-Aksoy] The terrain a plane walks, splashes and clips feet by: its own if a script or the map gave one, else its flat's.
	int GetTerrain(int pos) const;

	DInterpolation *SetInterpolation(int position, bool attach);
	void StopInterpolation(int position);

	// [Doruk-Aksoy] features/portals: the skybox a plane shows, its slot's viewpoint, NULL for the plain sky or a slot of another type.
	ASkyViewpoint *GetSkyBox(int which);
	// [Doruk-Aksoy] Shows box (NULL the plain sky) on a plane that shows a skybox now, leaving a stack or other portal there.
	void SetSkyBox(int which, ASkyViewpoint *box);
	// [Doruk-Aksoy] The plane's portal slot's type (features/portals' SectorPortalType).
	int GetPortalType(int which) const;
	// [Doruk-Aksoy] Every write of a plane's portal slot goes through this, which notes it for features/gamecopy.
	void SetPortal(int which, unsigned index);
	// [Doruk-Aksoy] SetPortal only over a skybox, as upstream's SetPortal and SkyPicker leave a stack in place; whether it was set.
	bool SetSkyPortal(int which, unsigned index);
	// [Doruk-Aksoy] uzdoom's tests of a linked portal plane: closed unless features/portals linked it and nothing shuts that use of it.
	bool PortalBlocksMovement(int plane) const { return (planes[plane].Flags & zx::portaltable::kPlaneMoveMask) != PLANEF_LINKED; }
	bool PortalBlocksSight(int plane) const { return (planes[plane].Flags & zx::portaltable::kPlaneSightMask) != PLANEF_LINKED; }
	bool PortalBlocksSound(int plane) const { return (planes[plane].Flags & zx::portaltable::kPlaneSoundMask) != PLANEF_LINKED; }

	enum
	{
		floor,
		ceiling
	};

	typedef sector_splane_t splane;


	splane planes[2];

	void SetXOffset(int pos, fixed_t o)
	{
		planes[pos].xform.xoffs = o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void AddXOffset(int pos, fixed_t o)
	{
		planes[pos].xform.xoffs += o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetYOffset(int pos, fixed_t o)
	{
		planes[pos].xform.yoffs = o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void AddYOffset(int pos, fixed_t o)
	{
		planes[pos].xform.yoffs += o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetXScale(int pos, fixed_t o)
	{
		planes[pos].xform.xscale = o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetYScale(int pos, fixed_t o)
	{
		planes[pos].xform.yscale = o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetAngle(int pos, angle_t o)
	{
		planes[pos].xform.angle = o;
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetBase(int pos, fixed_t y, angle_t o)
	{
		planes[pos].xform.base_yoffs = y;
		planes[pos].xform.base_angle = fixed_t::FromUnsignedBits(o);
		fua_placement++;	// [rc4l] features/levelmesh flat bake
		NoteChanged();
	}

	void SetAlpha(int pos, fixed_t o)
	{
		planes[pos].alpha = o;
		NoteChanged();
	}

	void ChangeFlags(int pos, int And, int Or)
	{
		planes[pos].Flags &= ~And;
		planes[pos].Flags |= Or;
		NoteChanged();
	}

	void SetPlaneLight(int pos, int level)
	{
		planes[pos].Light = level;
		NoteChanged();
	}

	void SetTexture(int pos, FTextureID tex, bool floorclip = true)
	{
		FTextureID old = planes[pos].Texture;
		planes[pos].Texture = tex;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		if (floorclip && pos == floor && tex != old) AdjustFloorClip();
		NoteChanged();
	}

	void SetVerticesDirty()
	{
		for (unsigned i = 0; i < e->vertices.Size(); i++) e->vertices[i]->dirty = true;
	}

	void SetAllVerticesDirty()
	{
		SetVerticesDirty();
		for (unsigned i = 0; i < e->FakeFloor.Sectors.Size(); i++) e->FakeFloor.Sectors[i]->SetVerticesDirty();
		for (unsigned i = 0; i < e->XFloor.attached.Size(); i++) e->XFloor.attached[i]->SetVerticesDirty();
	}

	// [rc4l] dirtify defaults to false. This is called by init code (P_LoadSectors, UDMF
	// ParseSector via memset'd temp sectors, P_BuildMap) *before* sec->e is allocated, so
	// unconditionally calling SetAllVerticesDirty() here dereferenced a NULL extsector_t and
	// crashed on map load. Faithful to upstream r_defs.h (GZDoom, the vertex-dirty commit):
	// "This mainly gets used by init code. The only place where it must set the vertex to dirty
	// is the interpolation code." Runtime moving floors dirty via ChangePlaneTexZ instead.
	void SetPlaneTexZ(int pos, fixed_t val, bool dirtify = false)
	{
		planes[pos].TexZ = val;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		if (dirtify) SetAllVerticesDirty();
		NoteChanged();
	}

	void ChangePlaneTexZ(int pos, fixed_t val)
	{
		planes[pos].TexZ += val;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		SetAllVerticesDirty();
		NoteChanged();
	}

	void ChangeLightLevel(int newval)
	{
		lightlevel = ClampLight(lightlevel + newval);
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}

	void SetLightLevel(int newval)
	{
		lightlevel = ClampLight(newval);
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}


	bool PlaneMoving(int pos);


	// Member variables
	fixed_t		CenterFloor () const { return floorplane.ZatPoint (soundorg[0], soundorg[1]); }
	fixed_t		CenterCeiling () const { return ceilingplane.ZatPoint (soundorg[0], soundorg[1]); }

	// [RH] store floor and ceiling planes instead of heights
	secplane_t	floorplane, ceilingplane;

	// [rc4l] features/levelmesh: bumped whenever anything a cached wall was generated from changes
	// on this sector. Comparing two ints replaces hashing ~18 fields per seg per frame, which cost
	// as much as the GLWall::Process it was meant to avoid. Plane equations are written raw in
	// dsectoreffect.cpp, but always followed by ChangePlaneTexZ on a committed move, so this
	// catches them; a rolled-back crush never reaches it.
	int			fua_dirty;
	// [rc4l] features/levelmesh: bumped by the plane texture placement setters (a scroller, its interpolation, a script), which re-bake this sector's flats and none of its walls.
	int			fua_placement;

	// [RH] give floor and ceiling even more properties
	FDynamicColormap *ColorMap;	// [RH] Per-sector colormap
	int FogDensity;	// [Doruk-Aksoy] features/fog-density: UZDoom's sector fog density, halved, 0 for the level's rules


	TObjPtr<AActor> SoundTarget;

	int			special;	// [Doruk-Aksoy] uzdoom@057cc0678: an int, for MBF21's kill-monsters bit at 0x10000
	short		lightlevel;
	short		seqType;		// this sector's sound sequence

	int			sky;
	FNameNoInit	SeqName;		// Sound sequence name. Setting seqType non-negative will override this.

	fixed_t		soundorg[2];	// origin for any sounds played by the sector
	int 		validcount;		// if == validcount, already checked
	AActor* 	thinglist;		// list of mobjs in sector

	// killough 8/28/98: friction is a sector property, not an mobj property.
	// these fields used to be in AActor, but presented performance problems
	// when processed as mobj properties. Fix is to make them sector properties.
	fixed_t		friction, movefactor;

	// thinker_t for reversable actions
	TObjPtr<DSectorEffect> floordata;			// jff 2/22/98 make thinkers on
	TObjPtr<DSectorEffect> ceilingdata;			// floors, ceilings, lighting,
	TObjPtr<DSectorEffect> lightingdata;		// independent of one another

	enum
	{
		CeilingMove,
		FloorMove,
		CeilingScroll,
		FloorScroll
	};
	TObjPtr<DInterpolation> interpolations[4];

	BYTE 		soundtraversed;	// 0 = untraversed, 1,2 = sndlines -1
	// jff 2/26/98 lockout machinery for stairbuilding
	SBYTE stairlock;	// -2 on first locked -1 after thinker done 0 normally
	SWORD prevsec;		// -1 or number of sector for previous step
	SWORD nextsec;		// -1 or number of next step sector

	short linecount;
	struct line_t **lines;		// [linecount] size

	// killough 3/7/98: support flat heights drawn at another sector's heights
	sector_t *heightsec;		// other sector, or NULL if no other sector

	DWORD bottommap, midmap, topmap;	// killough 4/4/98: dynamic colormaps
										// [RH] these can also be blend values if
										//		the alpha mask is non-zero

	// list of mobjs that are at least partially in the sector
	// thinglist is a subset of touching_thinglist
	struct msecnode_t *touching_thinglist;				// phares 3/14/98

	float gravity;		// [RH] Sector gravity (1.0 is normal)
	// [Doruk-Aksoy] A script's terrain for the floor and ceiling (ACS SetSectorTerrain, UDMF floorterrain/ceilingterrain), -1 for the flat's own.
	int terrainnum[2];
	sectordamage_t damage;	// [Doruk-Aksoy] features/sector-damage: what was [RH]'s damage and means-of-death
	// [Doruk-Aksoy] features/destructible: UZDoom's health of each part (0 not destructible) and the group each shares (0 none).
	int healthfloor, healthceiling, health3d;
	int healthfloorgroup, healthceilinggroup, health3dgroup;

	WORD ZoneNumber;	// [RH] Zone this sector belongs to
	WORD MoreFlags;		// [RH] Internal sector flags
	DWORD Flags;		// Sector flags

	// [RH] Action specials for sectors. Like Skull Tag, but more
	// flexible in a Bloody way. SecActTarget forms a list of actors
	// joined by their tracer fields. When a potential sector action
	// occurs, SecActTarget's TriggerAction method is called.
	TObjPtr<ASectorAction> SecActTarget;

	// [Doruk-Aksoy] features/portals: each plane's slot in sectorPortals, 0 the default skybox, 1 the plain sky; the renderer's stack views are `portals` below.
	unsigned Portals[2];
	// [Doruk-Aksoy] features/portals: the group of sectors linked portals join this one to, 0 none.
	int PortalGroup;

	short						secretsector;		//jff 2/16/98 remembers if sector WAS secret (automap)
	int							sectornum;			// for comparing sector copies

	extsector_t	*				e;		// This stores data that requires construction/destruction. Such data must not be copied by R_FakeFlat.

	// GL only stuff starts here
	float						reflect[2];

	bool						transdoor;			// For transparent door hacks
	fixed_t						transdoorheight;	// for transparent door hacks
	int							subsectorcount;		// list of subsectors
	subsector_t **				subsectors;
	FPortal *					portals[2];			// floor and ceiling stack views the renderer builds from `Portals` (gl_InitPortals)
	FLightNode *			lighthead;

	// [Doruk-Aksoy] The stack view a plane shows as the render copy has it, NULL for none or a linked one shut off (features/portals).
	FPortal *StackOf(int plane) const { return zx::portaltable::ComputePlaneHidesPortal(rc.GetFlags(plane)) ? NULL : portals[plane]; }
	// [Doruk-Aksoy] PortalBlocksMovement as the render copy has it, for the eye.
	bool EyeGoesThrough(int plane) const { return (rc.GetFlags(plane) & zx::portaltable::kPlaneMoveMask) == PLANEF_LINKED; }

	enum
	{
		vbo_fakefloor = floor+2,
		vbo_fakeceiling = ceiling+2,
	};

	int				vboindex[4];	// VBO indices of the 4 planes this sector uses during rendering
	fixed_t			vboheight[2];	// Last calculated height for the 2 planes of this actual sector
	int				vbocount[2];	// Total count of vertices belonging to this sector's planes

	bool VBOHeightcheck(int pos) const { return vboheight[pos] == GetPlaneTexZ(pos); }

	enum
	{
		INVALIDATE_PLANES = 1,
		INVALIDATE_OTHER = 2
	};

	// [BC] Is this sector a floor or ceiling?
	int		floorOrCeiling;

	// [BC] Has the height changed during the course of the level?
	bool		bCeilingHeightChange;
	bool		bFloorHeightChange;
	secplane_t	SavedCeilingPlane;
	secplane_t	SavedFloorPlane;
	fixed_t		SavedCeilingTexZ;
	fixed_t		SavedFloorTexZ;

	// [BC] Has the flat changed?
	bool		bFlatChange;
	FTextureID	SavedFloorPic;
	FTextureID	SavedCeilingPic;

	// [BC] Has the light level changed?
	bool	bLightChange;
	short	SavedLightLevel;

	// [BC] Backup other numberous elements for resetting the map.
	FDynamicColormap	*SavedColorMap;
	float				SavedGravity;
	int				SavedTerrainnum[2];
	fixed_t				SavedFloorXOffset;
	fixed_t				SavedFloorYOffset;
	fixed_t				SavedCeilingXOffset;
	fixed_t				SavedCeilingYOffset;
	fixed_t				SavedFloorXScale;
	fixed_t				SavedFloorYScale;
	fixed_t				SavedCeilingXScale;
	fixed_t				SavedCeilingYScale;
	angle_t				SavedFloorAngle;
	angle_t				SavedCeilingAngle;
	fixed_t				SavedBaseFloorAngle;
	fixed_t				SavedBaseFloorYOffset;
	fixed_t				SavedBaseCeilingAngle;
	fixed_t				SavedBaseCeilingYOffset;
	fixed_t				SavedFriction;
	fixed_t				SavedMoveFactor;
	int					SavedSpecial;	// [MGOOOOOO] An int, as special is, so MBF21's kill-monsters bit (0x10000) comes back.
	// [Kaori-Chani] features/net-snapshot: the timed door P_SpawnSpecials cleared, which
	// SavedSpecial cannot hold because the spawner zeroes special as it builds the door.
	short				SavedTimedDoor;
	sectordamage_t		SavedDamage;	// [Doruk-Aksoy] features/sector-damage: the map reset's
	float				SavedCeilingReflect;
	float				SavedFloorReflect;
	// [MGOOOOOO] The map reset's fog density (features/fog-density) and each plane's glow (features/sector-glow).
	int					SavedFogDensity;
	DWORD				SavedGlowColor[2];
	float				SavedGlowHeight[2];

	// [rc4l] features/gamecopy: as the renderer draws it, filled between tics and blended between them each frame.
	SectorState			rc;
	// [rc4l] features/gamecopy: bumped when the copy's walls (rcShape), plane placement (rcPlacement) or look (rcLook) changed, which the renderer's caches key on.
	int					rcShape, rcPlacement, rcLook;
};

FArchive &operator<< (FArchive &arc, sector_t::splane &p);


struct ReverbContainer;
struct zone_t
{
	ReverbContainer *Environment;
};


//
// The SideDef.
//

class DBaseDecal;

enum
{
	WALLF_ABSLIGHTING	 = 1,	// Light is absolute instead of relative
	WALLF_NOAUTODECALS	 = 2,	// Do not attach impact decals to this wall
	WALLF_NOFAKECONTRAST = 4,	// Don't do fake contrast for this wall in side_t::GetLightLevel
	WALLF_SMOOTHLIGHTING = 8,   // Similar to autocontrast but applies to all angles.
	WALLF_CLIP_MIDTEX	 = 16,	// Like the line counterpart, but only for this side.
	WALLF_WRAP_MIDTEX	 = 32,	// Like the line counterpart, but only for this side.
	WALLF_POLYOBJ		 = 64,	// This wall belongs to a polyobject.
	WALLF_LIGHT_FOG      = 128,	// This wall's Light is used even in fog.
};

// [rc4l] One part of a sidedef's texture (top, middle or bottom), at namespace scope so a side's render copy holds the same type.
struct side_part_t
{
	fixed_t xoffset;
	fixed_t yoffset;
	fixed_t xscale;
	fixed_t yscale;
	FTextureID texture;
	TObjPtr<DInterpolation> interpolation;
	//int Light;
	// [AK] Saved properties for when a map resets, or when we need to give updates
	// to new clients connecting.
	fixed_t SavedXOffset;
	fixed_t SavedYOffset;
	fixed_t SavedXScale;
	fixed_t SavedYScale;
	FTextureID SavedTexture;
};

// [rc4l] features/gamecopy: a sidedef's reads, written once for the live side and its render copy alike.
template <class S> struct SideReads
{
	FTextureID GetTexture(int which) const
	{
		return self().textures[which].texture;
	}
	fixed_t GetTextureXOffset(int which) const
	{
		return self().textures[which].xoffset;
	}
	fixed_t GetTextureYOffset(int which) const
	{
		return self().textures[which].yoffset;
	}
	fixed_t GetTextureXScale(int which) const
	{
		return self().textures[which].xscale;
	}
	fixed_t GetTextureYScale(int which) const
	{
		return self().textures[which].yscale;
	}

private:
	const S &self() const { return *static_cast<const S *>(this); }
};

// [rc4l] features/gamecopy: what the renderer reads of a sidedef, which the side holds live and its render copy `rc` holds as of the last tic.
struct SideState : SideReads<SideState>
{
	side_part_t textures[3];
	SWORD Light;
	BYTE Flags;
};

// [Doruk-Aksoy] features/gamecopy: a side whose copied fields changed, so a tic's end compares the sides noted instead of every side.
struct side_t;
namespace zx { namespace gamecopy { void NoteSideChanged(const side_t *side); } }

struct side_t : SideReads<side_t>
{
	enum ETexpart
	{
		top=0,
		mid=1,
		bottom=2
	};
	typedef side_part_t part;

	sector_t*	sector;			// Sector the SideDef is facing.
	DBaseDecal*	AttachedDecals;	// [RH] Decals bound to the wall
	part		textures[3];
	line_t		*linedef;
	//DWORD		linenum;
	DWORD		LeftSide, RightSide;	// [RH] Group walls into loops
	WORD		TexelLength;
	SWORD		Light;
	BYTE		Flags;
	// [Doruk-Aksoy] features/udmf-keys: UDMF light_top, light_mid and light_bottom by part, set only when the map loads.
	SWORD		TierLights[3];
	// [Doruk-Aksoy] features/udmf-keys: a bit per part (1 << top, mid or bottom) for UDMF lightabsolute_top, _mid and _bottom.
	BYTE		TierAbsolute;
	int			Index;		// needed to access custom UDMF fields which are stored in loading order.
	int			fua_dirty;	// [rc4l] features/levelmesh: bumped by any texture/offset/scale change

	// [BC] Saved flags for when a map resets, or when we need to give updates
	// to new clients connecting.
	BYTE		SavedFlags;

	// [Doruk-Aksoy] `which` is the part drawn (top, mid or bottom), whose own UDMF light applies as UZDoom applies it.
	int GetLightLevel (bool foggy, int baselight, int which, bool noabsolute=false, int *pfakecontrast_usedbygzdoom=NULL) const;
	// [rc4l] features/gamecopy: GetLightLevel from the render copy.
	int GetRcLightLevel (bool foggy, int baselight, int which, bool noabsolute=false, int *pfakecontrast_usedbygzdoom=NULL) const;
	// [Doruk-Aksoy] features/udmf-keys: the render copy's light for one part with its UDMF light_<part> applied, and whether it is absolute.
	void GetRcPartLight (int which, int &light, bool &absolute) const;
	// [Doruk-Aksoy] features/udmf-keys: whether any part has a UDMF light of its own, so a side without one lights all three parts alike.
	bool HasPartLight () const { return (TierAbsolute | TierLights[0] | TierLights[1] | TierLights[2]) != 0; }

	// [Doruk-Aksoy] Tells features/gamecopy this side's textures, offsets, scales, light or flags changed; code writing those fields directly calls it too.
	void NoteChanged() { zx::gamecopy::NoteSideChanged(this); }

	void SetLight(SWORD l)
	{
		Light = l;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache: Transfer_WallLight re-lights a side every time its source sector's light changes
		NoteChanged();
	}

	void SetTexture(int which, FTextureID tex)
	{
		textures[which].texture = tex;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}

	void SetTextureXOffset(int which, fixed_t offset)
	{
		textures[which].xoffset = offset;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}
	void SetTextureXOffset(fixed_t offset)
	{
		textures[top].xoffset =
		textures[mid].xoffset =
		textures[bottom].xoffset = offset;
		NoteChanged();
	}
	void AddTextureXOffset(int which, fixed_t delta)
	{
		textures[which].xoffset += delta;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}

	void SetTextureYOffset(int which, fixed_t offset)
	{
		textures[which].yoffset = offset;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}
	void SetTextureYOffset(fixed_t offset)
	{
		textures[top].yoffset =
		textures[mid].yoffset =
		textures[bottom].yoffset = offset;
		NoteChanged();
	}
	void AddTextureYOffset(int which, fixed_t delta)
	{
		textures[which].yoffset += delta;
		fua_dirty++;	// [rc4l] features/levelmesh wall cache
		NoteChanged();
	}

	void SetTextureXScale(int which, fixed_t scale)
	{
		textures[which].xscale = scale == 0 ? FRACUNIT : scale;
		NoteChanged();
	}
	void SetTextureXScale(fixed_t scale)
	{
		textures[top].xscale = textures[mid].xscale = textures[bottom].xscale = scale == 0 ? FRACUNIT : scale;
		NoteChanged();
	}
	void MultiplyTextureXScale(int which, fixed_t delta)
	{
		textures[which].xscale = FixedMul(textures[which].xscale, delta);
		NoteChanged();
	}


	void SetTextureYScale(int which, fixed_t scale)
	{
		textures[which].yscale = scale == 0 ? FRACUNIT : scale;
		NoteChanged();
	}
	void SetTextureYScale(fixed_t scale)
	{
		textures[top].yscale = textures[mid].yscale = textures[bottom].yscale = scale == 0 ? FRACUNIT : scale;
		NoteChanged();
	}
	void MultiplyTextureYScale(int which, fixed_t delta)
	{
		textures[which].yscale = FixedMul(textures[which].yscale, delta);
		NoteChanged();
	}

	DInterpolation *SetInterpolation(int position);
	void StopInterpolation(int position);

	vertex_t *V1() const;
	vertex_t *V2() const;

	//For GL
	FLightNode * lighthead;				// all blended lights that may affect this wall

	seg_t **segs;	// all segs belonging to this sidedef in ascending order. Used for precise rendering
	int numsegs;

	// [rc4l] features/gamecopy: as the renderer draws it, and bumped when it changed, which the renderer's caches key on.
	SideState rc;
	int rcShape;

};

FArchive &operator<< (FArchive &arc, side_t::part &p);

//
// Move clipping aid for LineDefs.
//

#define	TEXCHANGE_FRONTTOP		1
#define	TEXCHANGE_FRONTMEDIUM	2
#define	TEXCHANGE_FRONTBOTTOM	4
#define	TEXCHANGE_BACKTOP		8
#define	TEXCHANGE_BACKMEDIUM	16
#define	TEXCHANGE_BACKBOTTOM	32
// [rc4l] features/gamecopy: what the renderer reads of a linedef, which the line holds live and its render copy `rc` holds as of the last tic.
struct LineState
{
	DWORD		flags;
	int			special;
	fixed_t		Alpha;
	int			args[5];
	unsigned	portaltransferred;	// [Doruk-Aksoy] features/portals: the sector portal its wall shows
	int			portaldest;		// [Doruk-Aksoy] the line its portal shows, -1 none
	int			portalalign;	// [Doruk-Aksoy] how that portal lines its far side up in z
};

struct line_t
{
	// [Doruk-Aksoy] Tells features/gamecopy this line's flags, special, arguments or alpha changed; every code writing them calls it.
	void NoteChanged() const { zx::gamecopy::NoteLineChanged(this); }

	vertex_t	*v1, *v2;	// vertices, from v1 to v2
	fixed_t 	dx, dy;		// precalculated v2 - v1 for side checking
	DWORD		flags;
	DWORD		flags2;		// [Doruk-Aksoy] ML2_ bits the map load derives (doomdata.h)
	DWORD		activation;	// activation type
	int			special;
	fixed_t		Alpha;		// <--- translucency (0=invisibile, FRACUNIT=opaque)
	int			args[5];	// <--- hexen-style arguments (expanded to ZDoom's full width)
	side_t		*sidedef[2];
	fixed_t		bbox[4];	// bounding box, for the extent of the LineDef.
	sector_t	*frontsector, *backsector;
	int 		validcount;	// if == validcount, already checked
	int			locknumber;	// [Dusk] lock number for special
	BYTE		automapstyle;	// [Doruk-Aksoy] features/line-specials: UZDoom's AutomapLineStyle, 0 its kind's colour
	unsigned	portalindex;		// [Doruk-Aksoy] features/portals: its slot in linePortals, UINT_MAX none
	unsigned	portaltransferred;	// [Doruk-Aksoy] the sector portal Sector_SetPortal type 5 copied to it, UINT_MAX none
	int			portaldest;		// [Doruk-Aksoy] the line its portal shows now, -1 none, which features/portals keeps for the render copy
	int			portalalign;	// [Doruk-Aksoy] its portal's PortalAlign, for the render copy
	int			health;		// [Doruk-Aksoy] features/destructible: UZDoom's, 0 not destructible
	int			healthgroup;	// [Doruk-Aksoy] the health group it shares, 0 none
	// [BC] Have any of this line's textures been changed during the course of the level?
	unsigned int TexChangeFlags;

	// [BC] Saved properties for when a map resets, or when we need to give updates
	// to new clients connecting.
	int			SavedSpecial;
	int			SavedArgs[5];
	DWORD		SavedFlags;
	fixed_t		SavedAlpha;

	LineState	rc;	// [rc4l] features/gamecopy: as the renderer draws it
};

// phares 3/14/98
//
// Sector list node showing all sectors an object appears in.
//
// There are two threads that flow through these nodes. The first thread
// starts at touching_thinglist in a sector_t and flows through the m_snext
// links to find all mobjs that are entirely or partially in the sector.
// The second thread starts at touching_sectorlist in a AActor and flows
// through the m_tnext links to find all sectors a thing touches. This is
// useful when applying friction or push effects to sectors. These effects
// can be done as thinkers that act upon all objects touching their sectors.
// As an mobj moves through the world, these nodes are created and
// destroyed, with the links changed appropriately.
//
// For the links, NULL means top or end of list.

struct msecnode_t
{
	sector_t			*m_sector;	// a sector containing this object
	AActor				*m_thing;	// this object
	struct msecnode_t	*m_tprev;	// prev msecnode_t for this thing
	struct msecnode_t	*m_tnext;	// next msecnode_t for this thing
	struct msecnode_t	*m_sprev;	// prev msecnode_t for this sector
	struct msecnode_t	*m_snext;	// next msecnode_t for this sector
	bool visited;	// killough 4/4/98, 4/7/98: used in search algorithms
};

struct FPolyNode;
struct FMiniBSP;

//
// The LineSeg.
//
struct seg_t
{
	vertex_t*	v1;
	vertex_t*	v2;
	
	side_t* 	sidedef;
	line_t* 	linedef;

	// Sector references. Could be retrieved from linedef, too.
	sector_t*		frontsector;
	sector_t*		backsector;		// NULL for one-sided lines

	seg_t*			PartnerSeg;
	subsector_t*	Subsector;

	float			sidefrac;		// relative position of seg's ending vertex on owning sidedef
};

struct glsegextra_t
{
	DWORD		 PartnerSeg;
	subsector_t *Subsector;
};

extern seg_t *segs;


//
// A SubSector.
// References a Sector.
// Basically, this is a list of LineSegs indicating the visible walls that
// define (all or some) sides of a convex BSP leaf.
//

enum
{
	SSECF_DEGENERATE = 1,
	SSECF_DRAWN = 2,
	SSECF_POLYORG = 4,
};

struct FPortalCoverage
{
	DWORD *		subsectors;
	int			sscount;
};

struct subsector_t
{
	sector_t	*sector;
	FPolyNode	*polys;
	FMiniBSP	*BSP;
	seg_t		*firstline;
	sector_t	*render_sector;
	DWORD		numlines;
	int			flags;

	void BuildPolyBSP();
	// subsector related GL data
	FLightNode *			lighthead;	// Light nodes (blended and additive)
	int				validcount;
	short			mapsection;
	char			hacked;			// 1: is part of a render hack
									// 2: has one-sided walls
	FPortalCoverage	portalcoverage[2];

	// [BL] Constructor to init GZDoom data
	subsector_t() : render_sector(NULL), hacked(0)
	{
		lighthead = NULL;
	}
};


	

//
// BSP node.
//
struct node_t
{
	// Partition line.
	fixed_t		x;
	fixed_t		y;
	fixed_t		dx;
	fixed_t		dy;
	fixed_t		bbox[2][4];		// Bounding box for each child.
	float		len;
	union
	{
		void	*children[2];	// If bit 0 is set, it's a subsector.
		int		intchildren[2];	// Used by nodebuilder.
	};
};


// An entire BSP tree.

struct FMiniBSP
{
	bool bDirty;

	TArray<node_t> Nodes;
	TArray<seg_t> Segs;
	TArray<subsector_t> Subsectors;
	TArray<vertex_t> Verts;
};



//
// OTHER TYPES
//

typedef BYTE lighttable_t;	// This could be wider for >8 bit display.

// This encapsulates the fields of vissprite_t that can be altered by AlterWeaponSprite
struct visstyle_t
{
	// [BB] Dummy variable to stop wallhacks.
	BYTE			dummy;
	lighttable_t	*colormap;
	fixed_t			alpha;
	FRenderStyle	RenderStyle;
	// [BB]
	bool bFixedColormap;
};


#endif
