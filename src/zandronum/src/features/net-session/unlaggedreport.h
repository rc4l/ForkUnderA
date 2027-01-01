// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] fua_unlagged_report: each hitscan a player fires, as the server's unlagged rewound the others for it and as the shooter's own client found them, so a scenario can measure how far apart the two are.

#ifndef ZX_UNLAGGEDREPORT_H
#define ZX_UNLAGGEDREPORT_H

#include "basictypes.h"
#include "tables.h"

class AActor;

namespace zx { namespace netsession {

// [rc4l] A server's hitscan by a player, its trace just run with the others rewound: where it met each, where each really was, and whom it hit.
// [Kaori-Chani] Also the angle and pitch it fired at, and the actors within reach of its line out
// to `range`, as the server traced them.
void NoteServerShot(AActor *shooter, AActor *hit, angle_t angle, int pitch, fixed_t range);

// [rc4l] A client's own hitscan, with where it found the other players.
// [Kaori-Chani] Also the angle and pitch it fired at; `drawn` gives the actor this client draws for
// a player, a mirror from level 2, as net-session holds no mirror itself, and `shown` where the last
// frame before the shot's command showed them.
void NoteClientShot(AActor *shooter, angle_t angle, int pitch, AActor *(*drawn)(int),
	bool (*shown)(int, fixed_t[3], fixed_t &));

// [Kaori-Chani] A server's second move command of one player's in one tic, counted for the report.
void NoteSecondMove();

// [rc4l] A client's own trace of the shot NoteClientShot logged, which it runs only to predict puffs (cl_clientsidepuffs), and the actor it hit.
// [Kaori-Chani] The hit by the id the caller resolved, a mirror's snapshot id, -1 for no actor.
// [Kaori-Chani] And the actors within reach of its line out to `range` where this client drew
// them, each by the id `idOf` gives, as net-session reads no mirror's id itself.
void NoteClientTrace(AActor *shooter, int hitNetId, angle_t angle, fixed_t range,
	unsigned int (*idOf)(const AActor *));

}} // namespace zx::netsession

#endif // ZX_UNLAGGEDREPORT_H
