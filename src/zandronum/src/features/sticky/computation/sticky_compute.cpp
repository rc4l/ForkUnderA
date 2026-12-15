// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/sticky/computation/sticky_compute.h"

#include <cmath>
#include <cstdint>

namespace zx { namespace sticky {

int ComputeSurfaceOf(int stuckTo)
{
	switch (stuckTo)
	{
	case STUCK_Actor: return SURF_Actor;
	case STUCK_Wall: return SURF_Wall;
	case STUCK_Floor: return SURF_Floor;
	case STUCK_Ceiling: return SURF_Ceiling;
	default: return SURF_None;
	}
}

int ComputeImpactStuckTo(const Impact &i)
{
	if (!i.inMover)
		return STUCK_None;
	if (i.hasActor)
		return STUCK_Actor;
	if (i.hasLine)
		return STUCK_Wall;
	if (i.onFloor && i.velz <= 0)
		return STUCK_Floor;
	if (i.onCeiling && i.velz >= 0)
		return STUCK_Ceiling;
	// [MGOOOOOO] Stopped by geometry with no line, as a 3D floor's side or a step, which holds still where it met it.
	return STUCK_Wall;
}

bool ComputeTakesSpawnLine(bool toldOfLine, bool hasSpawnLine, bool pastFloor, bool pastCeiling)
{
	return !toldOfLine && hasSpawnLine && !pastFloor && !pastCeiling;
}

bool ComputeStickAllowed(const StickAsk &a)
{
	if (a.alreadyStuck || a.destroyed || a.diesInside || !(a.surfaces & ComputeSurfaceOf(a.stuckTo)))
		return false;
	if (a.stuckTo != STUCK_Actor)
		return true;
	return !a.hostProof && !(a.enemiesOnly && a.hostIsAlly);
}

bool ComputeIsAlly(const AllyAsk &a)
{
	if (a.same || a.teammates || a.friends)
		return true;
	if (!a.shooterIsPlayer && !a.hostIsPlayer)
		return !a.shooterFriendly && !a.hostFriendly;
	// [MGOOOOOO] A player and a friendly monster: allies in co-op, or in deathmatch when the monster is that player's.
	const bool playerAndFriend = (a.shooterIsPlayer && a.hostFriendly && !a.hostIsPlayer) || (a.hostIsPlayer && a.shooterFriendly && !a.shooterIsPlayer);
	return playerAndFriend && (!a.deathmatch || a.belongs);
}

WallPart ComputeWallPart(bool twoSided, double zMid, double farFloor, double farCeiling, const std::vector<Span> &slabs, int &slab)
{
	slab = -1;
	if (!twoSided)
		return PART_Static;
	if (zMid < farFloor)
		return PART_FarFloor;
	if (zMid > farCeiling)
		return PART_FarCeiling;
	for (size_t i = 0; i < slabs.size(); i++)
	{
		if (zMid >= slabs[i].bottom && zMid <= slabs[i].top)
		{
			slab = (int)i;
			return PART_Slab;
		}
	}
	return PART_Static;
}

Vec ComputeStickOffset(const Vec &self, const Vec &host, double hostAngle, bool turns)
{
	Vec d;
	d.x = self.x - host.x;
	d.y = self.y - host.y;
	d.z = self.z - host.z;
	if (!turns)
		return d;
	const double c = std::cos(hostAngle), s = std::sin(hostAngle);
	Vec o;
	o.x = d.x * c + d.y * s;
	o.y = -d.x * s + d.y * c;
	o.z = d.z;
	return o;
}

Vec ComputeStickPlace(const Vec &host, double hostAngle, const Vec &offset, bool turns)
{
	Vec p;
	p.z = host.z + offset.z;
	if (!turns)
	{
		p.x = host.x + offset.x;
		p.y = host.y + offset.y;
		return p;
	}
	const double c = std::cos(hostAngle), s = std::sin(hostAngle);
	p.x = host.x + offset.x * c - offset.y * s;
	p.y = host.y + offset.x * s + offset.y * c;
	return p;
}

Vec ComputeGivenOffset(double x, double y, double z, bool relative, bool turns, double hostAngle)
{
	Vec o;
	o.x = x;
	o.y = y;
	o.z = z;
	if (relative)
	{
		// [MGOOOOOO] A_Warp's relative y is to the right, the host frame's is to the left.
		o.y = -y;
		if (turns)
			return o;
		Vec origin;
		return ComputeStickPlace(origin, hostAngle, o, true);
	}
	if (!turns)
		return o;
	Vec origin;
	return ComputeStickOffset(o, origin, hostAngle, true);
}

uint32_t ComputeStickAngle(uint32_t own, uint32_t hostAngle, uint32_t kept, bool turns)
{
	return turns ? hostAngle + kept : own;
}

double ComputeFaceAngle(int stuckTo, double own, double lineDx, double lineDy, bool onFrontSide, double fromHostX, double fromHostY)
{
	if (stuckTo == STUCK_Wall && (lineDx != 0 || lineDy != 0))
	{
		// [MGOOOOOO] A line's front faces right of its direction, (dy, -dx).
		const double nx = onFrontSide ? lineDy : -lineDy;
		const double ny = onFrontSide ? -lineDx : lineDx;
		return std::atan2(ny, nx);
	}
	if (stuckTo == STUCK_Actor && (fromHostX != 0 || fromHostY != 0))
		return std::atan2(fromHostY, fromHostX);
	return own;
}

bool ComputeHostLost(bool exists, bool dead, bool spectating, bool pastDeath)
{
	return !exists || spectating || (dead && !pastDeath);
}

Vec ComputeStickPrev(const Vec &place, const Vec &host, const Vec &hostPrev)
{
	Vec p;
	p.x = place.x - (host.x - hostPrev.x);
	p.y = place.y - (host.y - hostPrev.y);
	p.z = place.z - (host.z - hostPrev.z);
	return p;
}

bool ComputeStickLoops(int self, int host, const std::function<int(int)> &hostOf)
{
	int at = host;
	for (int depth = 0; at >= 0; depth++)
	{
		if (at == self || depth >= kMaxChain)
			return true;
		at = hostOf(at);
	}
	return false;
}

int ComputePendingWireFlags(int stickFlags)
{
	return (stickFlags & STICK_WireFlags) | ((stickFlags & STICK_Rehosted) ? STICK_Quiet : 0);
}

int ComputeRehostFlags(int stickFlags)
{
	return stickFlags | STICK_SendPending | ((stickFlags & STICK_SendPending) ? 0 : STICK_Rehosted);
}

bool ComputeStickFollowsSubstitute(bool respawn, bool hasSubstitute)
{
	return !hasSubstitute || !respawn;
}

int ComputeStickRoot(int a, const std::function<int(int)> &hostOf)
{
	for (int depth = 0; depth < kMaxChain; depth++)
	{
		const int up = hostOf(a);
		if (up < 0)
			return a;
		a = up;
	}
	return a;
}

bool ComputeOneBody(int a, int b, const std::function<int(int)> &hostOf)
{
	return a != b && ComputeStickRoot(a, hostOf) == ComputeStickRoot(b, hostOf);
}

int ComputeViewerAlpha(int alpha, bool stuckToViewer, int hostAlpha)
{
	if (!stuckToViewer)
		return alpha;
	const int64_t factor = hostAlpha < 0 ? 0 : (hostAlpha > 65536 ? 65536 : hostAlpha);
	return (int)(((int64_t)alpha * factor) >> 16);
}

int ComputeDrawnHost(bool selfMirror, bool selfHidden, bool hostMirror, bool hostPlaced, bool hostHidden, bool hostHasMirror)
{
	if (selfMirror || selfHidden)
		return DRAWN_None;
	if (hostMirror || hostPlaced)
		return DRAWN_Host;
	return (hostHidden && hostHasMirror) ? DRAWN_HostMirror : DRAWN_None;
}

int ComputeToWire16(int64_t raw)
{
	if (raw > INT32_MAX)
		return INT32_MAX;
	if (raw < INT32_MIN)
		return INT32_MIN;
	return (int)raw;
}

bool ComputeWireValid(const WireStick &w)
{
	if (w.anchor < ANCHOR_None || w.anchor > ANCHOR_Poly || w.stuckTo < STUCK_None || w.stuckTo > STUCK_Ceiling)
		return false;
	if (w.flags & ~STICK_WireFlags)
		return false;
	return (w.anchor == ANCHOR_None) == (w.stuckTo == STUCK_None);
}

}} // namespace zx::sticky
