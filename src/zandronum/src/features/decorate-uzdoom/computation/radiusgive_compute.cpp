#include "radiusgive_compute.h"

#include <cmath>

bool ComputeRadiusGiveArgsValid(bool hasInventoryItem, int flags, double distance, double mindist)
{
	return hasInventoryItem && (flags & kRgfMask) != 0 && distance > 0 && mindist < distance;
}

static bool ComputeRadiusGiveKindPasses(int flags, const RadiusGiveCandidate &c)
{
	if (c.isSelf)
		return (flags & kRgfGiveSelf) != 0;
	if (c.isMissile)
		return (flags & kRgfMissiles) != 0;
	if (((flags & kRgfItems) && c.isInventory) || ((flags & kRgfCorpses) && c.isCorpse) || ((flags & kRgfKilled) && c.isKilled))
		return true;
	if (!c.isAlive)
		return false;
	if (c.isPlayer)
		return c.isPlayerPawn ? (flags & kRgfPlayers) != 0 : (flags & kRgfVoodoo) != 0;
	if (c.isMonster)
		return (flags & kRgfMonsters) != 0;
	return (flags & kRgfObjects) && c.isShootable;
}

bool ComputeRadiusGiveCandidate(int flags, const RadiusGiveCandidate &c)
{
	// [Doruk-Aksoy] Zandronum never gives to spectators, whatever the flags.
	if (c.isSpectator || !ComputeRadiusGiveKindPasses(flags, c))
		return false;
	if (c.isSelf)
		return true;
	bool classPass = (flags & kRgfEither) ? (c.filterPass || c.speciesPass) : (c.filterPass && c.speciesPass);
	if (!classPass)
		return false;
	bool targetPass = !(c.isTarget && (flags & kRgfNoTarget));
	bool masterPass = !(c.isMaster && (flags & kRgfNoMaster));
	bool tracerPass = !(c.isTracer && (flags & kRgfNoTracer));
	return (flags & kRgfInclusive) ? (targetPass || masterPass || tracerPass) : (targetPass && masterPass && tracerPass);
}

bool ComputeRadiusGiveInRange(int flags, double dx, double dy, double dz, double distance, double mindist)
{
	if (flags & kRgfCube)
	{
		double ax = std::fabs(dx), ay = std::fabs(dy), az = std::fabs(dz);
		if (ax > distance || ay > distance || az > distance)
			return false;
		return !(mindist != 0 && ax < mindist && ay < mindist && az < mindist);
	}
	double lengthSquared = dx * dx + dy * dy + dz * dz;
	if (lengthSquared > distance * distance)
		return false;
	return !(mindist != 0 && lengthSquared < mindist * mindist);
}

bool ComputeRadiusGiveMore(int given, int limit)
{
	return limit <= 0 || given < limit;
}
