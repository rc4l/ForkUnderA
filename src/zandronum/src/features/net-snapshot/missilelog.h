// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilelog.h
//
// Description: fua_missile_report: a server's missiles fired by players and its players'
// places tic by tic, a client's mirrors of missiles and what each command's last
// frame showed, for a lane to set side by side. Nothing is kept until a reset.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MISSILELOG_H__
#define __SNAP_MISSILELOG_H__

class AActor;

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a reset has started the log, asked before its costlier hooks.
bool MissileLogOn();

// [Kaori-Chani] A server's missile fired by a player, set at its muzzle with its velocity, before
// it is tried there.
void NoteMissileFired(AActor* pMissile);

// [Kaori-Chani] A command that told a tic further back than its ping, held to that.
void NoteMissileCut();

// [Kaori-Chani] A missile exploding where it stands, at `pHit` or at nothing.
void NoteMissileEnded(AActor* pMissile, const AActor* pHit);

// [Kaori-Chani] A server's tic beginning, before its commands: where each player and flying missile
// stands.
void NoteMissileTic();

// [Kaori-Chani] A client's command as it is made, once DrawnTics has taken its last frame.
void NoteMissileCommand();

// [Kaori-Chani] A client's frame begins, before any NoteMissileDrawn of it.
void NoteMissileFrame();

// [Kaori-Chani] A client's mirror of a missile as a frame draws it, `frac` of the way through its
// tic, on `tic` of the server's game.
void NoteMissileDrawn(unsigned int id, const AActor* pMirror, double tic, double frac);

}} // namespace zx::netsnapshot

#endif // __SNAP_MISSILELOG_H__
