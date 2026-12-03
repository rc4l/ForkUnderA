#include "weaponparams_compute.h"

#include <cmath>

uint32_t ComputeTracerTurn(uint32_t angle, uint32_t exact, uint32_t step)
{
	if (exact == angle)
		return angle;
	if (exact - angle > 0x80000000u)
	{
		angle -= step;
		return (exact - angle < 0x80000000u) ? exact : angle;
	}
	angle += step;
	return (exact - angle > 0x80000000u) ? exact : angle;
}

bool ComputeBfgSpraySkips(int flags, bool sprayThruSpecies, bool sameSpeciesAsShooter, bool isShooter)
{
	return (sprayThruSpecies && sameSpeciesAsShooter) || (!(flags & kBfgfHurtSource) && isShooter);
}

SelectWeaponOutcome ComputeSelectWeapon(int flags, bool hasPlayer, bool hasClass, bool owned)
{
	bool priority = (flags & kSwfSelectPriority) != 0;
	if (!hasPlayer || (!priority && !hasClass))
		return kSelectNothing;
	if (owned)
		return kSelectNamed;
	return priority ? kSelectBest : kSelectNothing;
}

PunchSound ComputePunchSound(bool hit, bool hasWeapon, bool hasMeleeSound, bool hasMissSound)
{
	if (!hit)
		return hasMissSound ? kPunchSoundMiss : kPunchSoundNone;
	if (!hasWeapon)
		return kPunchSoundNone;
	return hasMeleeSound ? kPunchSoundMelee : kPunchSoundAttack;
}

bool ComputeRailHitStops(bool noPierce, bool stopRails, int limit, unsigned hits)
{
	return noPierce || stopRails || (limit != 0 && int(hits) >= limit);
}

bool ComputeRailgunExtended(uint32_t angleOffset, bool hasSpawnClass, int duration, float sparsity, float drift, int spiralOffset)
{
	return angleOffset != 0 || hasSpawnClass || duration != 0 || std::fabs(sparsity - 1.0f) > 1e-8 || std::fabs(drift - 1.0f) > 1e-8
		|| spiralOffset != kRailDefaultSpiralOffset;
}

int ComputeBulletMissilePointers(int flags, bool customBulletAttack, bool standInPuff)
{
	if (standInPuff)
		return 0;
	// [Doruk-Aksoy] CBAF_PUFFTARGET is 32 and FBF_PUFFTARGET 64, each followed by MASTER and TRACER.
	const int first = customBulletAttack ? 32 : 64;
	return ((flags & first) ? kBulletMissileTarget : 0) | ((flags & (first << 1)) ? kBulletMissileMaster : 0)
		| ((flags & (first << 2)) ? kBulletMissileTracer : 0);
}

NoInteractPuff ComputeNoInteractPuff(bool hitSomething, bool hitActor, int64_t traceDistance, bool compatHitscan)
{
	const int64_t unit = 65536;
	if (!hitSomething)
		return { traceDistance, false, 2, false };
	if (!hitActor)
		return { traceDistance - 4 * unit, true, 0, false };
	return { compatHitscan ? traceDistance - 10 * unit : traceDistance, false, 2, true };
}
