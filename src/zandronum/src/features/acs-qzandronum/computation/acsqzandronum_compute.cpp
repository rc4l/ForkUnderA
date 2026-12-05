// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "acsqzandronum_compute.h"

#include <algorithm>
#include <cmath>

namespace zx { namespace acsqz {

int ComputeSolidFooting(int64_t z, int64_t floorz, int64_t threshold, bool onActor)
{
	if (z <= floorz + threshold) return kFootingSolidGround;
	return onActor ? kFootingSolidActors : kFootingInAir;
}

int ComputeUnlaggedRewind(bool rewound, int gametic, int unlaggedGametic)
{
	return rewound ? gametic - unlaggedGametic : 0;
}

int ComputeNetworkState(bool server, bool client, bool localMultiplayer)
{
	if (server) return kNetStateServer;
	if (client) return kNetStateClient;
	return localMultiplayer ? kNetStateLocalMultiplayer : kNetStateSingle;
}

bool ComputeMayReconcile(bool server, bool held, bool reconciled)
{
	return server && !held && !reconciled;
}

bool ComputeReleaseOnRunEnd(bool held, int heldDepth, int runDepth)
{
	return held && heldDepth >= runDepth;
}

// [Doruk-Aksoy] q-zandronum@master p_acs.cpp VelIntercept, by the law of sines, with a target moving along the line of fire aimed at directly rather than at NaN.
InterceptOut ComputeVelIntercept(const InterceptIn &in)
{
	const InterceptOut direct = { in.ax, in.ay, false };
	double vz = in.vz;
	if (in.speed <= 0 || (in.vx == 0 && in.vy == 0 && vz == 0)) return direct;
	if (in.gravity)
	{
		vz = 0;
		if (in.vx == 0 && in.vy == 0) return direct;
	}
	const double dist = std::sqrt(in.ax * in.ax + in.ay * in.ay + in.az * in.az);
	const double targspeed = std::sqrt(in.vx * in.vx + in.vy * in.vy + vz * vz);
	if (dist == 0) return direct;
	const double ydotx = -(in.ax * in.vx + in.ay * in.vy + in.az * vz);
	const double a = std::acos(std::max(-1.0, std::min(1.0, ydotx / targspeed / dist)));
	const double sinb = -std::max(-1.0, std::min(1.0, targspeed * in.multiplier * std::sin(a) / in.speed));
	// [Doruk-Aksoy] The axis to turn the aim about: the target's velocity crossed with the aim.
	double kx = in.vy * in.az - vz * in.ay, ky = vz * in.ax - in.vx * in.az, kz = in.vx * in.ay - in.vy * in.ax;
	const double klen = std::sqrt(kx * kx + ky * ky + kz * kz);
	if (klen == 0) return direct;
	kx /= klen; ky /= klen; kz /= klen;
	const double c = std::cos(std::asin(sinb)), s = sinb, t = 1 - c;
	const double dx = (t * kx * kx + c) * in.ax + (t * kx * ky - s * kz) * in.ay + (t * kx * kz + s * ky) * in.az;
	const double dy = (t * ky * kx + s * kz) * in.ax + (t * ky * ky + c) * in.ay + (t * ky * kz - s * kx) * in.az;
	const InterceptOut out = { dx, dy, true };
	return out;
}

double ComputeInterceptMultiplier(int random2)
{
	return double(random2) * 0.1 / 255 + 1.1;
}

uint32_t ComputeDirectionAngle(double dx, double dy)
{
	const double turns = std::atan2(dy, dx) / (2 * 3.14159265358979323846);
	return static_cast<uint32_t>(static_cast<int64_t>(std::floor(turns * 4294967296.0 + 0.5)));
}

}} // namespace zx::acsqz
