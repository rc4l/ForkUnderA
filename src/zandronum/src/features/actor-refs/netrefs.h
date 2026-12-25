// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_NETREFS_H
#define ZX_NETREFS_H

#include <cstdint>

#include "actor.h"
#include "sv_commands.h"

struct line_t;

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] fua_NamedExecuteRefs: a CLIENTSIDE script on a server goes to the clients with each `mask` argument a net ref, any other starts here with them unchanged.
int NamedExecuteRefs(AActor *activator, line_t *line, bool backSide, int scriptnum, int mask, const int *args);

// [Doruk-Aksoy] fua_RefNetID: the net ref of the actor `ref` names, 0 for none or one without a net id.
int32_t RefNetID(int32_t ref);

// [Doruk-Aksoy] fua_NetIDRef: this machine's ref for a net ref or a bare net id, 0 when it does not hold the actor; it never waits.
int32_t NetIDRef(int32_t value);

// [Doruk-Aksoy] A client's FuaACSScriptExecuteRefs: whether no `mask` argument still waits for its mirror.
bool NetRefsReady(const int *args, int mask);

// [Doruk-Aksoy] The script arguments a client starts with, each `mask` argument its own ref or 0.
void TakeNetRefs(const int *args, int mask, int *out);

// [Doruk-Aksoy] From P_TakeReservedNetID: the server's count of a player's bodies moves on.
void NoteNewBody(int playernum);

// [Doruk-Aksoy] From SERVERCOMMANDS_SpawnPlayer: the count goes to the same clients.
void SendPlayerBody(int playernum, ULONG playerExtra, ServerCommandFlags flags);

// [Doruk-Aksoy] A client's FuaPlayerBody.
void TakePlayerBody(int playernum, int generation);

}} // namespace zx::actorrefs

#endif
