// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The portal table's rules as engine-free numbers: the specials that make portals, line portal demotions and the sector portal slots, after uzdoom@082042818b and UZDoom's maploader/specials.cpp and playsim/portal.cpp.

#ifndef ZX_PORTALS_COMPUTE_H
#define ZX_PORTALS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace portaltable {

// [Doruk-Aksoy] UZDoom's special numbers, from actionspecials.h.
constexpr int kSectorSetPortal = 57;
constexpr int kLineSetPortalTarget = 107;
constexpr int kLineSetPortal = 156;
constexpr int kLineQuickPortal = 301;

// [Doruk-Aksoy] Sector portal types, UZDoom's PORTS_ numbers.
enum SectorPortalType
{
	kPortsSkyViewpoint = 0,
	kPortsStackedSectorThing = 1,
	kPortsPortal = 2,
	kPortsLinkedPortal = 3,
	kPortsPlane = 4,
	kPortsHorizon = 5,
};

// [Doruk-Aksoy] Sector portal flags, UZDoom's PORTSF_ bits.
enum SectorPortalFlag
{
	kPortsfSkyFlatOnly = 1,
	kPortsfInSkybox = 2,
};

// [Doruk-Aksoy] The two slots every level's table starts with: the default skybox, which every sector shows until told otherwise, and the plain sky a SkyPicker without a viewpoint picks.
constexpr unsigned kDefaultSkyboxSlot = 0;
constexpr unsigned kPlainSkySlot = 1;
constexpr unsigned kFirstFreeSlot = 2;

// [Doruk-Aksoy] Line portal types, UZDoom's PORTT_ numbers.
enum LinePortalType
{
	kPorttVisual = 0,
	kPorttTeleport = 1,
	kPorttInteractive = 2,
	kPorttLinked = 3,
	kPorttLinkedEE = 4,
};

// [Doruk-Aksoy] Line portal flags, UZDoom's PORTF_ bits.
enum LinePortalFlag
{
	kPortfVisible = 1,
	kPortfPassable = 2,
	kPortfSoundTraverse = 4,
	kPortfInteractive = 8,
	kPortfPolyobj = 16,
	kPortfTypeTeleport = kPortfVisible | kPortfPassable | kPortfSoundTraverse,
	kPortfTypeInteractive = kPortfVisible | kPortfPassable | kPortfSoundTraverse | kPortfInteractive,
};

// [Doruk-Aksoy] How a line portal's far side lines up in z, UZDoom's PORG_ numbers.
enum PortalAlign
{
	kPorgAbsolute = 0,
	kPorgFloor = 1,
	kPorgCeiling = 2,
};

// [Doruk-Aksoy] The strongest line portal type the engine can play, every stronger one demoted to it: nothing draws or crosses one yet, so a portal is only data.

// [Doruk-Aksoy] What a Line_SetPortal or Line_QuickPortal line makes.
enum class LinePortalSpawnKind
{
	kNone,		// an undefined type, so no portal
	kSingle,	// one portal, to the line its tag names
	kEEPair,	// an Eternity-style linked pair: this line (arg 0 = 0) and the line sharing its first ID with arg 0 = 1
};

struct LinePortalSpawn
{
	LinePortalSpawnKind kind;
	int type;			// a LinePortalType
	int align;			// a PortalAlign
	int defFlags;		// LinePortalFlag bits for the type
	bool tagFromLineId;	// the destination is found by the line's own first ID (Line_QuickPortal), not arg 0
	int matchSpecial;	// the special the destination must have, or -1 for any
	bool zDemoted;		// an interactive portal with a z alignment, made a teleport one (UZDoom warns)
};

// [Doruk-Aksoy] Spawning a line portal, as UZDoom's MapLoader::SpawnLinePortal, from the line's special and its first four args.
LinePortalSpawn ComputeLinePortalSpawn(int special, const int args[4]);

// [Doruk-Aksoy] A type's default flags (PORTF_TYPE*), visual ones only visible.
int ComputeLinePortalDefFlags(int type);

// [Doruk-Aksoy] One line portal after every portal is spawned, as UZDoom's UpdatePortal, the facts about its lines given.
struct LinePortalState
{
	int type;
	int flags;
	int defFlags;
};
enum class LinePortalWarning
{
	kNone,
	kNoBackSector,		// a traversable portal on a one-sided line not on a polyobject, made visual
	kNoReverse,			// a linked portal whose destination does not lead back, made a teleport one
};
struct LinePortalUpdate
{
	LinePortalState state;
	LinePortalWarning warning;
	bool linkedDisplacement;	// a linked pair: the displacement is the destination's v2 less the origin's v1
};
LinePortalUpdate ComputeLinePortalUpdate(const LinePortalState &in, bool hasBackSector, bool onPolyobj, bool hasDestination, bool destinationLinksBack, int destinationType);

// [Doruk-Aksoy] A type demoted to the strongest the engine supports, linked to interactive to teleport to visual, as UZDoom demotes a broken portal; its default flags follow.
LinePortalState ComputeSupportedLinePortal(const LinePortalState &in, int supportedType);

// [Doruk-Aksoy] What Line_SetPortalTarget makes of a line portal, as UZDoom's ChangePortalLine: a linked one is refused, one without a destination shows nothing, and an interactive one whose destination leads back interactively makes both ends interactive.
struct LinePortalRetarget
{
	bool changed;
	int flags;
	bool pairInteractive;	// the destination's portal takes its default flags and kPortfInteractive too
};
LinePortalRetarget ComputeLinePortalRetarget(int type, int defFlags, bool hasDestination, bool destinationLeadsBackInteractive);

// [Doruk-Aksoy] What a Sector_SetPortal line does at map setup, from args 1 (type) and 3 (anchor or reference), as UZDoom's SpawnSpecials.
enum class SectorSetPortalAction
{
	kNone,			// a copy, a reference line, an EE skybox (the SkyCamCompat does it) or an unknown type
	kStack,			// an anchor of a stacked-sector portal (type 0)
	kLinkedStack,	// an anchor of a linked one (type 6)
	kPlane,			// an EE plane portal on the line's front sector (type 3)
	kHorizon,		// an EE horizon portal on it (type 4)
};
SectorSetPortalAction ComputeSectorSetPortalAction(int type, int anchorOrReference);

// [Doruk-Aksoy] Whether a stack anchor is on a plane its type allows: 0 floor, 1 ceiling, 2 both, and a linked one never both.
bool ComputeStackPlaneValid(int plane, bool linked);

// [Doruk-Aksoy] Whether a line is the reference of a stack anchor: Sector_SetPortal, the same tag, type and plane, and arg 3 = 1.
bool ComputeIsStackReference(int special, const int args[4], int sectortag, int type, int plane);

// [Doruk-Aksoy] For each stack pairing in setup order, the last pairing naming the same viewpoint, whose point UZDoom's shared target ends on and so every such slot looks through.
std::vector<size_t> ComputeLastStackMate(const std::vector<uintptr_t> &viewpoints);

// [Doruk-Aksoy] Whether a line copies a portal set on sectortag to a plane: Sector_SetPortal type 1 naming the plane or 3, and the tag in arg 3.
bool ComputeCopiesPortal(int special, const int args[4], int sectortag, int plane);

// [Doruk-Aksoy] Whether a line copies a portal to a wall (Sector_SetPortal type 5 with the tag in arg 3).
bool ComputeCopiesPortalToLine(int special, const int args[4], int sectortag);

// [Doruk-Aksoy] Whether a portal is set on a sector's plane over what it shows: only a skybox gives way, so a stack set first stays.
bool ComputePortalReplaces(int currentType);

// [Doruk-Aksoy] A skybox entry's flags: a SkyCamCompat's (EE) shows on any flat, the rest only on the sky flat.
int ComputeSkyboxPortalFlags(bool skyCamCompat);

// [Doruk-Aksoy] One table entry as the skybox search sees it.
struct SkyboxEntry
{
	int type;
	bool hasSkybox;
	bool isThisSkybox;
};

// [Doruk-Aksoy] The slot a skybox's portal is in (the default's is 0), else an emptied skybox slot past 1 to reuse, or -1 to add one.
int ComputeSkyboxSlot(const SkyboxEntry *entries, int count);

// [Doruk-Aksoy] A plane's slot as the skybox wire and world.skybox name it, as the sector's own skybox pointer and no-skybox bit did: its own viewpoint only past the default's slot, the plain sky for slot 1 or an emptied skybox.
struct SkyboxPlaneShown
{
	bool own;
	bool plain;
};
SkyboxPlaneShown ComputeSkyboxPlaneShown(unsigned slot, int type, bool hasSkybox);

// [Doruk-Aksoy] The slot an old save's skybox pointer means: none is the default (or the plain sky if the sector's no-skybox bit was set), a stack point keeps the slot map setup gave, else the skybox's own (-1, find or add it).
enum class LegacySkybox
{
	kNone,
	kStackPoint,
	kSkybox,
};
int ComputeLegacySkyboxSlot(LegacySkybox kind, bool noSkyboxBit, unsigned setupSlot);

// [Doruk-Aksoy] The portal plane flags (PLANEF_), after the engine's own four bits: UZDoom numbers them from 8, where our SPRINGPAD sits, and nothing writes these to a file or the wire.
constexpr int kPlanefNoRender = 16;
constexpr int kPlanefNoPass = 32;
constexpr int kPlanefBlockSound = 64;
constexpr int kPlanefDisabled = 128;
constexpr int kPlanefObstructed = 256;
constexpr int kPlanefLinked = 512;

// [Doruk-Aksoy] The plane flags that leave a linked plane open to a use of it, UZDoom's sector_t::PortalBlocks* turned round: open when of these only kPlanefLinked is set.
constexpr int kPlaneMoveMask = kPlanefNoPass | kPlanefDisabled | kPlanefObstructed | kPlanefLinked;
constexpr int kPlaneSightMask = kPlaneMoveMask | kPlanefNoRender;
constexpr int kPlaneSoundMask = kPlanefBlockSound | kPlanefDisabled | kPlanefObstructed | kPlanefLinked;
// [Doruk-Aksoy] UZDoom g_levellocals.h PortalBlocksView: whether a linked plane shows its own flat instead of its far side.
constexpr bool ComputePlaneHidesPortal(int flags)
{
	return (flags & kPlanefLinked) != 0 && (flags & (kPlanefNoRender | kPlanefDisabled | kPlanefObstructed)) != 0;
}

// [Doruk-Aksoy] A UDMF portal_ceil_/portal_floor_ key's plane flag, from the text after the prefix, or 0 for one that is not a flag.
int ComputeUdmfPortalPlaneFlag(const char *suffix);

// [Doruk-Aksoy] A UDMF portal_*_overlaytype value's additive bit: "additive" sets it, "translucent" clears it, anything else leaves the plane as it was (-1).
int ComputeUdmfPortalOverlayAdditive(const char *value);

// [Doruk-Aksoy] One sector portal slot as world.portals lists it: sector indexes -1 for none, the displacement and plane height in map units, the skybox as world.skybox writes one.
struct SectorPortalRow
{
	int index = 0, type = 0, flags = 0, plane = 0, origin = -1, destination = -1;
	double dx = 0, dy = 0, planeZ = 0;
	std::string skybox = "null";
};
std::string ComputeSectorPortalJson(const SectorPortalRow &row);

// [Doruk-Aksoy] One line portal as world.portals lists it: line indexes -1 for none, the angle in degrees.
struct LinePortalRow
{
	int index = 0, origin = -1, destination = -1, type = 0, flags = 0, defFlags = 0, align = 0;
	double dx = 0, dy = 0, angle = 0;
};
std::string ComputeLinePortalJson(const LinePortalRow &row);

// [Doruk-Aksoy] A sector's planes as world.portals {sector} gives them: each one's slot and plane flags.
std::string ComputeSectorPlanesJson(int index, const unsigned slots[2], const int planeFlags[2]);

// [Doruk-Aksoy] A line's portal and the sector portal copied to it, -1 for none, as world.portals {line} gives them.
std::string ComputeLinePortalsJson(int index, unsigned portal, unsigned transferred);

// [Doruk-Aksoy] A line naming no sector portal, UZDoom's portaltransferred default.
constexpr unsigned kNoPortalSlot = 0xffffffffu;

// [Doruk-Aksoy] Line_Horizon's number, which UZDoom's HWWall::Process takes before any portal copy.
constexpr int kLineHorizon = 9;

// [Doruk-Aksoy] Whether a wall shows the sector portal copied to its line instead of its texture: one-sided walls only, as HWWall::Process calls SkyLine.
bool ComputeWallShowsPortal(bool oneSided, int special, unsigned transferred);

// [Doruk-Aksoy] Whether a wall is a line portal's window: the front side of a line whose portal shows (portalDestination >= 0), one-sided or two, as HWWall::Process puts a line-to-line portal before any copy and after a horizon.
bool ComputeWallShowsLinePortal(int special, bool frontSide, int portalDestination);

// [Doruk-Aksoy] Whether a line portal's window stands between its wall and the destination's front sector, which HWDrawInfo::WorkerThread takes as the back of a one-sided line when neither is sloped.
bool ComputeWindowTakesFarSector(bool twoSided, bool frontSloped, bool farSloped);

// [Doruk-Aksoy] The skybox a copied wall shows: a viewpoint slot's own record, else -1, the plain sky.
int ComputeCopiedWallSkybox(int slotType, int skyboxRecord);

// [Doruk-Aksoy] How a slot is drawn as HWEEHorizonPortal draws an EE plane or horizon portal: not so, its origin's planes where they stand, or each its height's distance from the eye.
enum class PortalHorizonKind
{
	kNone,
	kAtHeight,	// a horizon portal (PORTS_HORIZON)
	kFromEye,	// a plane portal (PORTS_PLANE)
};

// [Doruk-Aksoy] A slot of type slotType with origin sector origin (-1 for none) as an EE horizon, none without an origin to draw.
PortalHorizonKind ComputePortalHorizonKind(int slotType, int origin);

} }

#endif
