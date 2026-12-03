// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/mugshot.h"
#include "features/decorate-uzdoom/computation/actionparams_compute.h"
#include "features/net-replication/effects.h"
#include "features/net-session/netrole.h"

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_shared/sbar.h"

namespace zx { namespace decorateuzdoom {

namespace {

FString g_lastState;

} // namespace

void SetLocalMugShotState(const char *name)
{
	g_lastState = name;
	if (StatusBar != NULL)
		StatusBar->SetMugShotState(name);
}

const char *LastLocalMugShotState()
{
	return g_lastState.GetChars();
}

void SetMugShotState(AActor *viewer, const char *name, bool needsLocalView)
{
	// [Doruk-Aksoy] A server has no status bar; it sends each client the change its own would make.
	if (zx::net::IsServer())
	{
		zx::netreplication::SendMugShotState(viewer, name, needsLocalView);
		return;
	}
	if (ComputeSetsMugShot(needsLocalView, viewer != NULL && viewer->CheckLocalView(consoleplayer)))
		SetLocalMugShotState(name);
}

}} // namespace zx::decorateuzdoom
