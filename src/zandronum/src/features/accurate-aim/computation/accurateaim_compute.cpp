// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

// [Doruk-Aksoy] See accurateaim_compute.h.
#include "features/accurate-aim/computation/accurateaim_compute.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace zx { namespace accurateaim {

namespace
{
	const double kPi = 3.14159265358979323846;

	// [Doruk-Aksoy] Less ground than this between the muzzle and the point gives no angle to trust.
	const double kNoGround = 1.0 / 1024.0;

	int64_t Bam(double radians)
	{
		return std::llround(radians * (2147483648.0 / kPi));
	}
}

AimTurn ComputeMuzzleAim(const AimVec &eye, const AimVec &dir, double distance, const AimVec &muzzle, uint32_t angle)
{
	const double reach = std::max(distance, kNearestAim);
	const double x = eye.x + dir.x * reach - muzzle.x;
	const double y = eye.y + dir.y * reach - muzzle.y;
	const double z = eye.z + dir.z * reach - muzzle.z;
	const double ground = std::hypot(x, y);
	return AimTurn{
		ground < kNoGround ? angle : static_cast<uint32_t>(Bam(std::atan2(y, x))),
		static_cast<int32_t>(Bam(std::atan2(-z, ground))),
	};
}

uint32_t ComputeNearestFineTurn(uint32_t turn)
{
	const uint32_t step = 1u << 19;
	return (turn + step / 2) & ~(step - 1);
}

bool ComputeAimPasses(const AimPassFacts &facts)
{
	return facts.shotPassesActors
		|| (facts.actorIsGhost && facts.shotPassesGhosts)
		|| (facts.actorIsSpectral && !facts.shotIsSpectral)
		|| facts.sharedThruBits
		|| facts.shooterSpecies
		|| facts.untouchableAlly;
}

}} // namespace zx::accurateaim
