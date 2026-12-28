#ifndef __SECTORE_H
#define __SECTORE_H


#define CenterSpot(sec) (vertex_t*)&(sec)->soundorg[0]

#define _3DFLOORS

#include "p_3dfloorflags.h"	// [Doruk-Aksoy] ffloortype_e, apart so features/level-edit/computation can name them

// This is for the purpose of Sector_SetContents:
#ifdef _MSC_VER
enum : unsigned int // MSVC is apparently the only compiler that supports this syntax
#else
enum
#endif
{
	VC_EMPTY = 0, // Here's the original values of the color shifts in Vavoom, and in ARGB:
	VC_WATER	 = 0x80825032,	// 130, 80, 50, 128		-> 80.82.50.32 (was 0x101080)
	VC_LAVA		 = 0x96FF5000,	// 255, 80, 0, 150		-> 96.FF.50.00 (was 0xf0f010)
	VC_NUKAGE	 = 0x9632FF32,	// 50, 255, 50, 150		-> 96.32.FF.32 (was 0x108010)
	VC_SLIME	 = 0x96001905,	// 0, 25, 5, 150		-> 96.00.19.05 (was 0x287020)
	VC_HELLSLIME = 0x96FF5000,	// 255, 80, 0, 150		-> 96.FF.50.00 (wasn't covered)
	VC_BLOOD	 = 0x96A00A0A,	// 160, 16, 16, 150		-> 96.A0.0A.0A (was 0x801010)
	VC_SLUDGE	 = 0x9680A080,	// 128, 160, 128, 150	-> 96.80.A0.80 (wasn't covered)
	VC_HAZARD	 = 0x8080A080,	// 128, 160, 128, 128	-> 80.80.A0.80 (wasn't covered)
	VC_BOOMWATER = 0x80004FA5,	// Boom WATERMAP:		-> 80.00.4F.A5 (wasn't covered)
	VC_ALPHAMASK = 0xFF000000,
	VC_COLORMASK = 0x00FFFFFF,
};

#ifdef _3DFLOORS


struct secplane_t;
struct FDynamicColormap;


struct F3DFloor
{
	struct planeref
	{
		secplane_t *	plane;
		const FTextureID *	texture;
		const fixed_t *		texheight;
		sector_t *		model;
		int				isceiling;
		int				vindex;
		int				iindex;
		bool			copied;

		void copyPlane(planeref * other)
		{
			*this = *other;
			copied = true;
		}
	};

	planeref			bottom;
	planeref			top;

	short				*toplightlevel;
	
	fixed_t				delta;
	
	int					flags;
	line_t*				master;
	
	sector_t *			model;
	sector_t *			target;
	
	int					lastlight;
	int					alpha;

	// [Doruk-Aksoy] features/level-edit: how far its sector has carried it and turned it round the map's origin, in map units and radians, while its control sector stayed.
	double				carriedX = 0, carriedY = 0, carriedAngle = 0;

	// kg3D - for software
	short	*floorclip;
	short	*ceilingclip;
	int	validcount;

	FDynamicColormap *GetColormap();
	void UpdateColormap(FDynamicColormap *&map);
	PalEntry GetBlend();
};



struct lightlist_t
{
	secplane_t				plane;
	short *					p_lightlevel;
	FDynamicColormap *		extra_colormap;
	PalEntry				blend;
	int						flags;
	F3DFloor*				lightsource;
	F3DFloor*				caster;
	bool					fromsector;
};



class player_s;
void P_PlayerOnSpecial3DFloor(player_t* player);
void P_ActorOnSpecial3DFloor(AActor* victim);	// [Doruk-Aksoy] uzdoom@34dc20451

void P_Get3DFloorAndCeiling(AActor * thing, sector_t * sector, fixed_t * floorz, fixed_t * ceilingz, int * floorpic);
bool P_CheckFor3DFloorHit(AActor * mo);
bool P_CheckFor3DCeilingHit(AActor * mo);
// [Doruk-Aksoy] uzdoom@a8e7a7c9c9: the hit at height z, the sector's actions run only when trigger says.
bool P_CheckFor3DFloorHit(AActor * mo, fixed_t z, bool trigger);
bool P_CheckFor3DCeilingHit(AActor * mo, fixed_t z, bool trigger);
void P_Recalculate3DFloors(sector_t *);
void P_RecalculateAttached3DFloors(sector_t * sec);
void P_RecalculateLights(sector_t *sector);
void P_RecalculateAttachedLights(sector_t *sector);

lightlist_t * P_GetPlaneLight(sector_t * , secplane_t * plane, bool underside);
void P_Spawn3DFloors( void );
// [Doruk-Aksoy] features/level-edit: a 3D floor made or taken away in play; the sector's list is settled by the next P_Recalculate3DFloors.
void P_Attach3DFloor(sector_t *sector, sector_t *control, line_t *master, int flags, int alpha);
void P_Detach3DFloor(sector_t *sector, sector_t *control);

struct FLineOpening;

void P_LineOpening_XFloors (FLineOpening &open, AActor * thing, const line_t *linedef, 
							fixed_t x, fixed_t y, fixed_t refx, fixed_t refy, bool restrict);

secplane_t P_FindFloorPlane(sector_t * sector, fixed_t x, fixed_t y, fixed_t z);
int	P_Find3DFloor(sector_t * sec, fixed_t x, fixed_t y, fixed_t z, bool above, bool floor, fixed_t &cmpz);
							
#else

// Dummy definitions for disabled 3D floor code

struct F3DFloor
{
	int dummy;
};

struct lightlist_t
{
	int dummy;
};

class player_s;
inline void P_PlayerOnSpecial3DFloor(player_t* player) {}
inline void P_ActorOnSpecial3DFloor(AActor* victim) {}

inline void P_Get3DFloorAndCeiling(AActor * thing, sector_t * sector, fixed_t * floorz, fixed_t * ceilingz, int * floorpic) {}
inline bool P_CheckFor3DFloorHit(AActor * mo) { return false; }
inline bool P_CheckFor3DCeilingHit(AActor * mo) { return false; }
inline bool P_CheckFor3DFloorHit(AActor * mo, fixed_t z, bool trigger) { return false; }
inline bool P_CheckFor3DCeilingHit(AActor * mo, fixed_t z, bool trigger) { return false; }
inline void P_Recalculate3DFloors(sector_t *) {}
inline void P_RecalculateAttached3DFloors(sector_t * sec) {}
inline lightlist_t * P_GetPlaneLight(sector_t * , secplane_t * plane, bool underside) { return NULL; }
inline void P_Spawn3DFloors( void ) {}

struct FLineOpening;

inline void P_LineOpening_XFloors (FLineOpening &open, AActor * thing, const line_t *linedef, 
							fixed_t x, fixed_t y, fixed_t refx, fixed_t refy, bool restrict) {}

//secplane_t P_FindFloorPlane(sector_t * sector, fixed_t x, fixed_t y, fixed_t z){return sector->floorplane;}

#endif


#endif
