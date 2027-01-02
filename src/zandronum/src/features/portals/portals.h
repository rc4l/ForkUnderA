// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The level's portal tables, as uzdoom@082042818b keeps them: what each sector plane and portal line shows or leads to, held as data rather than in spawned actors.

#ifndef ZX_PORTALS_H
#define ZX_PORTALS_H

#include "doomtype.h"
#include "dobject.h"
#include "tables.h"
#include "tarray.h"
#include "features/portals/computation/portals_compute.h"
#include "features/portals/computation/portaleye_compute.h"

// [Doruk-Aksoy] The first SAVEVER with the tables in place of skybox pointers.
constexpr int kPortalTableSaveVersion = 4583;

struct sector_t;
struct line_t;
class ASkyViewpoint;
class AStackPoint;
class FArchive;

// [Doruk-Aksoy] One sector portal: a skybox, a stack or an EE plane or horizon, which any number of sector planes name by index.
struct FSectorPortal
{
	int mType;					// a zx::portaltable::SectorPortalType
	int mFlags;					// zx::portaltable::SectorPortalFlag bits
	int mPlane;					// the plane it was set on, 0 floor, 1 ceiling, 2 both
	sector_t *mOrigin;			// the sector it was set from, a stack's anchor
	sector_t *mDestination;		// the sector it shows
	fixed_t mXDisplacement, mYDisplacement;	// a stack's offset from what shows it to what it shows
	fixed_t mPlaneZ;			// a linked stack's plane height
	TObjPtr<ASkyViewpoint> mSkybox;	// a skybox's viewpoint, NULL for every other type

	void Clear();
};

// [Kaori-Chani] Counts each change to which slot a plane or a wall shows, for whoever keeps a list
// of them (features/net-snapshot's view points).
extern unsigned portalPlanesStamp;
inline unsigned P_PortalPlanesStamp() { return portalPlanesStamp; }

// [Doruk-Aksoy] One line portal: the line it is on and the line it leads to.
struct FLinePortal
{
	line_t *mOrigin;
	line_t *mDestination;
	fixed_t mXDisplacement, mYDisplacement;	// a linked pair's offset
	int mType;					// a zx::portaltable::LinePortalType
	int mFlags;					// zx::portaltable::LinePortalFlag bits now
	int mDefFlags;				// what the type allows
	int mAlign;					// a zx::portaltable::PortalAlign
	angle_t mAngleDiff;			// the turn a crossing takes

	void Clear();
};

extern TArray<FSectorPortal> sectorPortals;
extern TArray<FLinePortal> linePortals;

// [Doruk-Aksoy] Empties both tables and puts back the default skybox and plain sky slots, before a level's things spawn.
void P_ClearPortals();

// [Doruk-Aksoy] Every line's portal fields emptied once its lines load, before the things whose SkyCamCompats copy to walls spawn.
void P_ClearLinePortals();

// [Doruk-Aksoy] The slot for a skybox, NULL the plain sky's, made if it has none.
unsigned P_GetSkyboxPortal(ASkyViewpoint *box);

// [Doruk-Aksoy] A new slot for a line-made stack, linked one, EE plane or horizon.
unsigned P_GetPortal(int type, int plane, sector_t *from, sector_t *to, fixed_t dx, fixed_t dy);

// [Doruk-Aksoy] A new slot for a stack made of two *StackLookOnly things: `point` in the sector that shows it, `skyv` where it looks.
unsigned P_GetStackPortal(AStackPoint *point, ASkyViewpoint *skyv, int plane);

// [Doruk-Aksoy] A plane as the skybox wire and world.skybox name it: the sector's own viewpoint, NULL for the default's or a stack, and whether it shows the plain sky.
struct SkyboxPlane
{
	ASkyViewpoint *own;
	bool plain;
};
SkyboxPlane P_SkyboxPlaneOf(const sector_t *sec, int plane);

// [Doruk-Aksoy] The level's default skybox, slot 0's viewpoint, which every sector without its own shows.
ASkyViewpoint *P_GetDefaultSkybox();
void P_SetDefaultSkybox(ASkyViewpoint *box);

// [Doruk-Aksoy] A skybox going away: the sectors showing it go back to the default and its slots are emptied.
void P_ForgetSkybox(ASkyViewpoint *box);

// [Doruk-Aksoy] Every slot showing `from` shows `to` instead, its sectors noted, as a map reset or a pointer substitution moves it; the count moved.
int P_MoveSkybox(ASkyViewpoint *from, ASkyViewpoint *to);

// [Doruk-Aksoy] The skybox viewpoints the tables hold, for the collector.
void P_MarkPortals();

// [Doruk-Aksoy] A save from before the tables: a sector's two skybox pointers and no-skybox bits made into slots, the bits cleared.
void P_TakeLegacySkyboxes(sector_t *sec, ASkyViewpoint *floorBox, ASkyViewpoint *ceilingBox);

// [Doruk-Aksoy] The tables in a savegame, from SAVEVER 4583.
void P_SerializePortals(FArchive &arc);

// [Doruk-Aksoy] Sets portal pnum on every sector tagged sectortag and on the sectors and lines Sector_SetPortal copies name it on, as upstream's MapLoader::CopyPortal; a skybox turns each plane to the sky flat.
void P_CopyPortal(int sectortag, int plane, unsigned pnum, fixed_t alpha, bool tolines);

// [Doruk-Aksoy] The *StackLookOnly things' stacks, first thing in P_SpawnSpecials.
void P_SetupPortals();

// [Doruk-Aksoy] One Sector_SetPortal line's portal at P_SpawnSpecials: an anchor's stack, or an EE plane or horizon.
void P_SpawnSectorSetPortal(line_t *line);

// [Doruk-Aksoy] One Line_SetPortal or Line_QuickPortal line's portal, at P_SpawnSpecials.
void P_SpawnLinePortal(line_t *line);

// [Doruk-Aksoy] Every line portal checked against its destination and capped at what the engine plays, once polyobjects are in place.
void P_FinalizePortals();

// [Doruk-Aksoy] A line's portal, NULL for none.
FLinePortal *P_GetLinePortal(const line_t *line);

// [Doruk-Aksoy] Line_SetPortalTarget on one line, as upstream's ChangePortalLine: its portal now leads to the first other line with id destid (none for 0); false for no portal or a linked one.
bool P_ChangePortalLine(line_t *line, int destid);

// [Doruk-Aksoy] A line's portal now leads to dst (NULL for nowhere), as P_ChangePortalLine sets it and a client takes it from its server; false for no portal or a linked one.
bool P_SetLinePortalDestination(line_t *line, line_t *dst);

// [Doruk-Aksoy] The line a line's portal leads to now, -1 for none or no portal, which a server sends its clients (features/net-replication).
int P_LinePortalDestination(const line_t *line);

// [Doruk-Aksoy] Told of each line whose portal a retarget or a reset changed, so a server can send it.
typedef void (*LinePortalRetargeted)(line_t *line);

// [Doruk-Aksoy] Every line portal back to the destination and flags map setup gave it, at a map reset.
void P_ResetLinePortals(LinePortalRetargeted retargeted);

// [Doruk-Aksoy] Line_SetPortalTarget as upstream's ChangePortal: every line with id thisid, or `line` itself for 0; whether any changed.
bool P_ChangePortal(line_t *line, int thisid, int destid, LinePortalRetargeted retargeted);

// [Doruk-Aksoy] Whether a line portal shows its far side now: a destination and the visible flag.
bool P_LinePortalShows(const FLinePortal &p);

// [Doruk-Aksoy] Whether things cross a line: it holds a portal with a destination and the passable flag.
bool portals_Passable(const line_t *line);
extern bool portalGroupsActive;	// [Doruk-Aksoy] actor.h's, for a file that has only this
// [Doruk-Aksoy] Whether this level has any portal a thing, a shot or a look could go through, asked once where a check is built both ways.
inline bool P_LevelHasPortals() { return portalGroupsActive || linePortals.Size() != 0; }

// [Doruk-Aksoy] A level without line portals answers from the table's size alone, so a walk of its lines reads nothing more.
inline bool P_LinePortalPassable(const line_t *line) { return linePortals.Size() != 0 && portals_Passable(line); }

// [Doruk-Aksoy] The sector a noise reaching a line goes on in through its portal, NULL for none.
sector_t *portals_SoundSector(const line_t *line);
inline sector_t *P_PortalSoundSector(const line_t *line) { return linePortals.Size() != 0 ? portals_SoundSector(line) : NULL; }

// [Doruk-Aksoy] The slots in linePortals of the interactive portals that lead somewhere now, empty on most levels.
extern TArray<unsigned> interactivePortals;

// [Doruk-Aksoy] A line's ends as the portal math takes them.
zx::portaltable::PortalLineEnds P_LineEnds(const line_t *line);

// [Doruk-Aksoy] What a line portal does to an eye or point now (ComputePortalEye applies it), its rise read from both lines' planes as they stand, as P_TranslatePortalZ reads them each time.
zx::portaltable::PortalMove P_LinePortalMove(const FLinePortal &p);

#endif
