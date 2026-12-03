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
