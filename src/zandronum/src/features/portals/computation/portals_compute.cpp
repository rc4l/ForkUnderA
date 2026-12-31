// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portals_compute.h"

#include <climits>
#include <cstdio>
#include <cstring>

namespace zx { namespace portaltable {

int ComputeLinePortalDefFlags(int type)
{
	if (type == kPorttVisual) return kPortfVisible;
	if (type == kPorttTeleport) return kPortfTypeTeleport;
	return kPortfTypeInteractive;
}

LinePortalSpawn ComputeLinePortalSpawn(int special, const int args[4])
{
	LinePortalSpawn s = { LinePortalSpawnKind::kNone, kPorttVisual, kPorgAbsolute, 0, false, -1, false };
	const bool quick = special == kLineQuickPortal;
	if ((args[2] >= kPorttVisual && args[2] <= kPorttLinked) || quick)
	{
		s.kind = LinePortalSpawnKind::kSingle;
		s.type = !quick ? args[2] : args[0] == 0 ? kPorttLinked : kPorttVisual;
		s.tagFromLineId = quick;
		s.matchSpecial = quick ? kLineQuickPortal : -1;
		if (s.type != kPorttLinked)
		{
			const int align = quick ? kPorgAbsolute : args[3];
			s.align = align >= kPorgAbsolute && align <= kPorgCeiling ? align : kPorgAbsolute;
			// [Doruk-Aksoy] uzdoom SpawnLinePortal: z-offsetting is not allowed for interactive portals, which become teleport ones.
			if (s.type == kPorttInteractive && s.align != kPorgAbsolute)
			{
				s.type = kPorttTeleport;
				s.zDemoted = true;
			}
		}
		s.defFlags = ComputeLinePortalDefFlags(s.type);
	}
	else if (args[2] == kPorttLinkedEE && args[0] == 0)
	{
		s.kind = LinePortalSpawnKind::kEEPair;
		s.type = kPorttLinked;
		s.defFlags = kPortfTypeInteractive;
	}
	return s;
}

LinePortalUpdate ComputeLinePortalUpdate(const LinePortalState &in, bool hasBackSector, bool onPolyobj, bool hasDestination, bool destinationLinksBack, int destinationType)
{
	LinePortalUpdate u = { in, LinePortalWarning::kNone, false };
	LinePortalState &s = u.state;
	if (s.type != kPorttVisual && !hasBackSector && !onPolyobj)
	{
		s.type = kPorttVisual;
		s.defFlags &= ~(kPortfPassable | kPortfSoundTraverse | kPortfInteractive);
		u.warning = LinePortalWarning::kNoBackSector;
	}
	if (!hasDestination) s.flags = 0;
	else if (!destinationLinksBack)
	{
		s.flags = s.defFlags & ~kPortfInteractive;
		if (s.type == kPorttLinked)
		{
			s.type = kPorttTeleport;
			s.defFlags &= ~kPortfInteractive;
			u.warning = LinePortalWarning::kNoReverse;
		}
	}
	else
	{
		s.flags = s.defFlags;
		if (s.type == kPorttLinked)
		{
			if (destinationType != kPorttLinked) s.type = kPorttInteractive;
			else u.linkedDisplacement = true;
		}
	}
	return u;
}

LinePortalState ComputeSupportedLinePortal(const LinePortalState &in, int supportedType)
{
	if (in.type <= supportedType) return in;
	LinePortalState s = in;
	s.type = supportedType;
	s.defFlags = in.defFlags & ComputeLinePortalDefFlags(supportedType);
	s.flags = in.flags & s.defFlags;
	return s;
}

LinePortalRetarget ComputeLinePortalRetarget(int type, int defFlags, bool hasDestination, bool destinationLeadsBackInteractive)
{
	LinePortalRetarget r = { false, 0, false };
	if (type == kPorttLinked) return r;
	r.changed = true;
	if (!hasDestination) return r;
	r.pairInteractive = type == kPorttInteractive && destinationLeadsBackInteractive;
	r.flags = r.pairInteractive ? defFlags | kPortfInteractive : defFlags;
	return r;
}

SectorSetPortalAction ComputeSectorSetPortalAction(int type, int anchorOrReference)
{
	if ((type == 0 || type == 6) && anchorOrReference == 0) return type == 0 ? SectorSetPortalAction::kStack : SectorSetPortalAction::kLinkedStack;
	if (type == 3) return SectorSetPortalAction::kPlane;
	if (type == 4) return SectorSetPortalAction::kHorizon;
	return SectorSetPortalAction::kNone;
}

bool ComputeStackPlaneValid(int plane, bool linked)
{
	return plane >= 0 && plane <= 2 && !(linked && plane == 2);
}

bool ComputeIsStackReference(int special, const int args[4], int sectortag, int type, int plane)
{
	return special == kSectorSetPortal && args[0] == sectortag && args[1] == type && args[2] == plane && args[3] == 1;
}

std::vector<size_t> ComputeLastStackMate(const std::vector<uintptr_t> &viewpoints)
{
	std::vector<size_t> last(viewpoints.size());
	for (size_t i = 0; i < viewpoints.size(); i++)
	{
		last[i] = i;
		for (size_t j = i + 1; j < viewpoints.size(); j++) if (viewpoints[j] == viewpoints[i]) last[i] = j;
	}
	return last;
}

bool ComputeCopiesPortal(int special, const int args[4], int sectortag, int plane)
{
	return special == kSectorSetPortal && args[1] == 1 && (args[2] == plane || args[2] == 3) && args[3] == sectortag;
}

bool ComputeCopiesPortalToLine(int special, const int args[4], int sectortag)
{
	return special == kSectorSetPortal && args[1] == 5 && args[3] == sectortag;
}

bool ComputePortalReplaces(int currentType)
{
	return currentType == kPortsSkyViewpoint;
}

int ComputeSkyboxPortalFlags(bool skyCamCompat)
{
	return skyCamCompat ? 0 : kPortsfSkyFlatOnly;
}

int ComputeSkyboxSlot(const SkyboxEntry *entries, int count)
{
	for (int i = 0; i < count; i++) if (entries[i].isThisSkybox) return i;
	for (int i = (int)kFirstFreeSlot; i < count; i++) if (entries[i].type == kPortsSkyViewpoint && !entries[i].hasSkybox) return i;
	return -1;
}

SkyboxPlaneShown ComputeSkyboxPlaneShown(unsigned slot, int type, bool hasSkybox)
{
	SkyboxPlaneShown s = { false, slot == kPlainSkySlot };
	if (slot >= kFirstFreeSlot && type == kPortsSkyViewpoint)
	{
		s.own = hasSkybox;
		s.plain = !hasSkybox;
	}
	return s;
}

int ComputeLegacySkyboxSlot(LegacySkybox kind, bool noSkyboxBit, unsigned setupSlot)
{
	if (kind == LegacySkybox::kNone) return (int)(noSkyboxBit ? kPlainSkySlot : kDefaultSkyboxSlot);
	if (kind == LegacySkybox::kStackPoint) return (int)setupSlot;
	return -1;
}

static bool SameText(const char *a, const char *b)
{
	for (; *a && *b; a++, b++)
	{
		const char ca = *a >= 'A' && *a <= 'Z' ? (char)(*a - 'A' + 'a') : *a;
		const char cb = *b >= 'A' && *b <= 'Z' ? (char)(*b - 'A' + 'a') : *b;
		if (ca != cb) return false;
	}
	return *a == *b;
}

int ComputeUdmfPortalPlaneFlag(const char *suffix)
{
	if (SameText(suffix, "norender")) return kPlanefNoRender;
	if (SameText(suffix, "nopass")) return kPlanefNoPass;
	if (SameText(suffix, "blocksound")) return kPlanefBlockSound;
	if (SameText(suffix, "disabled")) return kPlanefDisabled;
	return 0;
}

int ComputeUdmfPortalOverlayAdditive(const char *value)
{
	if (SameText(value, "additive")) return 1;
	if (SameText(value, "translucent")) return 0;
	return -1;
}

static std::string Num(double v)
{
	char buf[48];
	snprintf(buf, sizeof(buf), "%.4f", v);
	return buf;
}

static std::string Slot(unsigned v)
{
	return v == UINT_MAX ? "-1" : std::to_string(v);
}

std::string ComputeSectorPortalJson(const SectorPortalRow &r)
{
	return "{\"index\":" + std::to_string(r.index) + ",\"type\":" + std::to_string(r.type) + ",\"flags\":" + std::to_string(r.flags) +
		",\"plane\":" + std::to_string(r.plane) + ",\"origin\":" + std::to_string(r.origin) + ",\"destination\":" + std::to_string(r.destination) +
		",\"dx\":" + Num(r.dx) + ",\"dy\":" + Num(r.dy) + ",\"planez\":" + Num(r.planeZ) + ",\"skybox\":" + r.skybox + "}";
}

std::string ComputeLinePortalJson(const LinePortalRow &r)
{
	return "{\"index\":" + std::to_string(r.index) + ",\"origin\":" + std::to_string(r.origin) + ",\"destination\":" + std::to_string(r.destination) +
		",\"type\":" + std::to_string(r.type) + ",\"flags\":" + std::to_string(r.flags) + ",\"defflags\":" + std::to_string(r.defFlags) +
		",\"align\":" + std::to_string(r.align) + ",\"dx\":" + Num(r.dx) + ",\"dy\":" + Num(r.dy) + ",\"angle\":" + Num(r.angle) + "}";
}

std::string ComputeSectorPlanesJson(int index, const unsigned slots[2], const int planeFlags[2])
{
	return "{\"index\":" + std::to_string(index) + ",\"floor\":" + Slot(slots[0]) + ",\"ceiling\":" + Slot(slots[1]) +
		",\"floorflags\":" + std::to_string(planeFlags[0]) + ",\"ceilingflags\":" + std::to_string(planeFlags[1]) + "}";
}

std::string ComputeLinePortalsJson(int index, unsigned portal, unsigned transferred)
{
	return "{\"index\":" + std::to_string(index) + ",\"portal\":" + Slot(portal) + ",\"transferred\":" + Slot(transferred) + "}";
}

bool ComputeWallShowsPortal(bool oneSided, int special, unsigned transferred)
{
	return oneSided && special != kLineHorizon && transferred != kNoPortalSlot;
}

bool ComputeWallShowsLinePortal(int special, bool frontSide, int portalDestination)
{
	return special != kLineHorizon && frontSide && portalDestination >= 0;
}

bool ComputeWindowTakesFarSector(bool twoSided, bool frontSloped, bool farSloped)
{
	return !twoSided && !frontSloped && !farSloped;
}

int ComputeCopiedWallSkybox(int slotType, int skyboxRecord)
{
	return slotType == kPortsSkyViewpoint && skyboxRecord >= 0 ? skyboxRecord : -1;
}

PortalHorizonKind ComputePortalHorizonKind(int slotType, int origin)
{
	if (origin < 0) return PortalHorizonKind::kNone;
	if (slotType == kPortsHorizon) return PortalHorizonKind::kAtHeight;
	return slotType == kPortsPlane ? PortalHorizonKind::kFromEye : PortalHorizonKind::kNone;
}

} }
