// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A fast projectile's trail, which each client makes itself: whether a server's spawn
// inside the projectile's Effect is left to clients, and where along a level-3 mirror's drawn
// advance its own Effect runs. Pure: capture.cpp asks the first and ghostactor.cpp the rest.
//

#ifndef __SNAP_TRAIL_COMPUTE_H__
#define __SNAP_TRAIL_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a server's spawn takes neither a net id nor an event: with the snapshot on,
// one made in a networked fast projectile's Effect, which its client copy or mirror makes too.
bool ComputeTrailLeftToClients(bool gateOn, bool inEffect, bool projectileHasNetID);

// [Kaori-Chani] Stock's spacing between trail spawns, eight a tic along the xy velocity, or along
// the class's speed where a mirror holds no velocity.
double ComputeTrailStep(double velX, double velY, double speed);

// [Kaori-Chani] A drawn advance's trail spawns: how many, the first's distance along it, and the
// distance past the last, carried to the next advance.
struct SnapTrailPoints
{
	unsigned int count;
	double first;
	double carry;
};

// [Kaori-Chani] The spawns step apart along an advance, carry past the last one, where an advance
// longer than one tic more than the elapsed tics' travel is a correction and spawns none.
SnapTrailPoints ComputeTrailPoints(bool flying, double length, double step, double carry,
	int elapsedTics);

}} // namespace zx::netsnapshot

#endif // __SNAP_TRAIL_COMPUTE_H__
