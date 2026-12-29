// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: Which legacy commands still go for an actor below level 3: its animation, until a
// snapshot has carried it, since a client holds the copy its legacy spawn made and no mirror yet.
// Pure: capture.cpp asks it for the commands sv_commands.cpp gates by animation.
//

#ifndef __SNAP_LEGACY_COMPUTE_H__
#define __SNAP_LEGACY_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a suppressed animation command goes anyway: its spawn went legacy and no capture has carried it yet, as ZDoom Wars' drops that jump to Stop in their first tic.
bool ComputeAnimGoesBeforeCarry(bool spawnWentLegacy, bool carried);

// [Doruk-Aksoy] Whether the server sends an actor's sounds as events: on, with a net id, and its animation commands suppressed, since a client told its animation plays its sounds itself.
bool ComputeSoundsGoAsEvents(bool soundEvents, bool hasNetID, bool animSuppressed);

// [rc4l] What a client told of a missile's spawn does with its launch sound: leaves it to the server, or plays it on the shooter, on the missile, or at the launch point until the missile's mirror takes it.
enum class LaunchSound { Leave, OnShooter, OnMissile, AtLaunchPoint };

// [rc4l] atShooter is MF_SPAWNSOUNDSOURCE's, serverPlays whether the server sends this sound, and serverPlaysLater whether it sends the missile's next ones, which play on its mirror and so must find this one there to cut it.
LaunchSound ComputeLaunchSound(bool hasSound, bool atShooter, bool serverPlays, bool serverPlaysLater);

}} // namespace zx::netsnapshot

#endif // __SNAP_LEGACY_COMPUTE_H__
