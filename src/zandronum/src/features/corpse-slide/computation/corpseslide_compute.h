// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] MBF's pseudotorque (MBF 2.03 p_map.c P_ApplyTorque, killough 9/12/98) for corpses: one hanging over a ledge is pushed away from each line it straddles whose far side is lower, so it slides off rather than resting across the steps.

#ifndef ZX_CORPSESLIDE_COMPUTE_H
#define ZX_CORPSESLIDE_COMPUTE_H

namespace zx { namespace corpseslide {

// [Doruk-Aksoy] MBF's OVERDRIVE, the gear a push is neither halved nor doubled at, and MAXGEAR, the highest a corpse climbs to.
const int kOverdrive = 6;
const int kMaxGear = kOverdrive + 16;

// [Doruk-Aksoy] Whether a thing is tipped this tic: the setting on, decided by the server or a game of one, never a client's guess, and a corpse that falls, at rest on its floor (MBF's P_MobjThinker), and hangs above the lowest floor under it.
bool ComputeTorqueApplies(bool enabled, bool clientMode, bool corpse, bool noGravity, bool atRest, double z, double dropoffz);

// [Doruk-Aksoy] PIT_ApplyTorque's lever: the line's (dx, dy) crossed with the thing's centre from the line's first vertex, each coordinate in whole map units as MBF takes them, negative on the line's front side.
double ComputeTorqueLever(double lineX, double lineY, double dx, double dy, double x, double y);

// [Doruk-Aksoy] Whether the thing's centre hangs over the lower side of a line it straddles at height `z`: the front when the lever is negative, the back otherwise, the other side holding it up.
bool ComputeTorqueFalls(double lever, double frontFloor, double backFloor, double z);

// [Doruk-Aksoy] One line's push in map units a tic, added to the velocity, and the gear it leaves.
struct Push
{
	double vx, vy;
	int gear;
};

// [Doruk-Aksoy] PIT_ApplyTorque's push away from a line of (dx, dy) for `lever`, its distance from the line scaled by 2 to the power of kOverdrive less `gear`, the gear raised and the push halved while its squared length is over 4 (MBF halves the square too).
Push ComputeTorquePush(double lever, double dx, double dy, int gear);

// [Doruk-Aksoy] P_ApplyTorque's gear after a tic: back to full strength once neither this tic nor the last pushed, else one up to kMaxGear, so a corpse settles rather than rocking.
int ComputeTorqueGear(bool wasFalling, bool falling, int gear);

}} // namespace zx::corpseslide

#endif // ZX_CORPSESLIDE_COMPUTE_H
