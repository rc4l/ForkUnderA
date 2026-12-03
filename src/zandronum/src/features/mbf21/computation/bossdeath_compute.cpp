// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/bossdeath_compute.h"

namespace zx { namespace mbf21 {

bool ComputeLevelHasBossSpecial(const BossDeathInput &in)
{
	return in.map07 || in.bruiser || in.cyborg || in.spider || in.head || in.minotaur || in.sorcerer2
		|| in.e1m8 || in.e2m8 || in.e3m8 || in.e4m8 || in.e4m6;
}

bool ComputeBossDeathQualifies(const BossDeathInput &in)
{
	return in.anyBossDeath
		|| (in.map07 && (in.map07Boss1 || in.map07Boss2))
		|| (in.bruiser && in.isBaron)
		|| (in.cyborg && in.isCyberdemon)
		|| (in.spider && in.isSpiderMastermind)
		|| (in.head && in.isIronlich)
		|| (in.minotaur && in.isMinotaur)
		|| (in.sorcerer2 && in.isSorcerer2)
		|| (in.e1m8 && in.e1m8Boss)
		|| (in.e2m8 && in.e2m8Boss)
		|| (in.e3m8 && in.e3m8Boss)
		|| (in.e4m8 && in.e4m8Boss)
		|| (in.e4m6 && in.e4m6Boss);
}

Map07Actions ComputeMap07Actions(bool map07Boss1, bool map07Boss2, bool sameReplacement)
{
	Map07Actions out;
	out.lower666 = map07Boss1 || sameReplacement;
	out.raise667 = map07Boss2 || sameReplacement;
	return out;
}

}} // namespace zx::mbf21
