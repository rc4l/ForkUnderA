// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] net-replication: what an actor's own state prints for everybody, told by the server where snapshots have no client run that state.

#ifndef ZX_STATEPRINTS_H
#define ZX_STATEPRINTS_H

class AActor;
class FName;

namespace zx { namespace netreplication {

// [MGOOOOOO] A quest item's (A_GiveQuestItem), in the middle of the screen as each client prints one.
void TellStatePrint(const AActor *actor, const char *text);

// [MGOOOOOO] A_PrintBold's, in the middle of the screen, by its own seconds and font or each client's settings for 0 and NAME_None.
void TellStateBold(const AActor *actor, const char *text, float seconds, FName font);

}} // namespace zx::netreplication

#endif // ZX_STATEPRINTS_H
