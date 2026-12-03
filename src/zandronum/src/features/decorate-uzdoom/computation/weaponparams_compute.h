#pragma once

#include <cstdint>

// [Doruk-Aksoy] The choices UZDoom's newer weapon and missile parameters make, apart from the engine.
enum BfgSprayFlagBits
{
	kBfgfHurtSource = 1,
	kBfgfMissileOrigin = 2,
};

enum SelectWeaponFlagBits
{
	kSwfSelectPriority = 1,
};

enum SelectWeaponOutcome
{
	kSelectNothing,
	kSelectNamed,
	kSelectBest,
};

enum PunchSound
{
	kPunchSoundNone,
	kPunchSoundMelee,
	kPunchSoundAttack,
	kPunchSoundMiss,
};

uint32_t ComputeTracerTurn(uint32_t angle, uint32_t exact, uint32_t step);
bool ComputeBfgSpraySkips(int flags, bool sprayThruSpecies, bool sameSpeciesAsShooter, bool isShooter);
SelectWeaponOutcome ComputeSelectWeapon(int flags, bool hasPlayer, bool hasClass, bool owned);
PunchSound ComputePunchSound(bool hit, bool hasWeapon, bool hasMeleeSound, bool hasMissSound);

// [Doruk-Aksoy] The spiral angle a rail trail starts at unless a railgun names its own (uzdoom@6a6836b1e7).
enum { kRailDefaultSpiralOffset = 270 };

// [Doruk-Aksoy] Whether a rail stops at the actor it just hit, its hits counted with that one (uzdoom@2d4eb8dde4).
bool ComputeRailHitStops(bool noPierce, bool stopRails, int limit, unsigned hits);
// [Doruk-Aksoy] Whether a rail trail's command carries the parameters a plain railgun leaves at their defaults.
bool ComputeRailgunExtended(uint32_t angleOffset, bool hasSpawnClass, int duration, float sparsity, float drift, int spiralOffset);

// [Doruk-Aksoy] The pointers a bullet's missile takes its puff as (uzdoom@4750dfd8b6).
enum BulletMissilePointerBits
{
	kBulletMissileTarget = 1,
	kBulletMissileMaster = 2,
	kBulletMissileTracer = 4,
};

// [Doruk-Aksoy] Which of a bullet missile's pointers become its puff, by A_FireBullets' FBF_ or A_CustomBulletAttack's CBAF_ flags, none for a stand-in puff.
int ComputeBulletMissilePointers(int flags, bool customBulletAttack, bool standInPuff);

// [Doruk-Aksoy] Where a no-interact shot's stand-in puff goes along its trace, and how it spawns (uzdoom@10fabc3ab7).
struct NoInteractPuff
{
	int64_t distance;
	bool facesShooterSide;
	int updown;
	bool hitThing;
};

NoInteractPuff ComputeNoInteractPuff(bool hitSomething, bool hitActor, int64_t traceDistance, bool compatHitscan);
