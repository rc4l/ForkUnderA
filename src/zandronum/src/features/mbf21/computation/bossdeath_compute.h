// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which boss deaths run a level's special action, as UZDoom's A_BossDeath decides since its MBF21 boss flags (uzdoom@e2e8ec8b3).

#ifndef ZX_BOSSDEATH_COMPUTE_H
#define ZX_BOSSDEATH_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] A dying actor's level, its class (the replacee's for the vanilla types) and its MBF21 boss flags, its replacee's included.
struct BossDeathInput
{
	bool anyBossDeath;	// COMPATF_ANYBOSSDEATH
	bool map07, bruiser, cyborg, spider, head, minotaur, sorcerer2;	// LEVEL_*SPECIAL
	bool e1m8, e2m8, e3m8, e4m8, e4m6;	// LEVEL3_E*SPECIAL, the MAPINFO keys the MBF21 flags answer
	bool isBaron, isCyberdemon, isSpiderMastermind, isIronlich, isMinotaur, isSorcerer2;
	bool map07Boss1, map07Boss2, e1m8Boss, e2m8Boss, e3m8Boss, e4m8Boss, e4m6Boss;	// MF8_*BOSS*
};

// [Doruk-Aksoy] Whether the level has any boss special at all, the e#m8 keys included (before, a map with only those never got past the check).
bool ComputeLevelHasBossSpecial(const BossDeathInput &in);

// [Doruk-Aksoy] Whether this death qualifies: MAP07 and the e#m8 keys by the MBF21 flags alone, the older specials by the vanilla type.
bool ComputeBossDeathQualifies(const BossDeathInput &in);

// [Doruk-Aksoy] MAP07's two floors: tag 666 lowers for a MAP07BOSS1, tag 667 rises for a MAP07BOSS2, and both when one class replaces both flagged bosses.
struct Map07Actions { bool lower666, raise667; };
Map07Actions ComputeMap07Actions(bool map07Boss1, bool map07Boss2, bool sameReplacement);

}} // namespace zx::mbf21

#endif
