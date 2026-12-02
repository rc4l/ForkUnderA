// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/autocompat/autocompat.h"

#include "c_cvars.h"
#include "doomstat.h"
#include "g_level.h"
#include "gi.h"
#include "p_lnspec.h"
#include "features/autocompat/computation/autocompat_compute.h"
#include "features/net-session/syncedcvars.h"

// [rc4l] uzdoom@83789d1cf: the behaviours Doom maps expect, off by default here (UZDoom's is on) so default gameplay stays; clients predict missiles and movement, so they are sent it.
CUSTOM_CVAR(Bool, sv_autocompat, false, CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING)
{
	zx::net::SendSyncedCVar(self);
}

static zx::net::SyncedCVar SyncAutocompat(sv_autocompat);

namespace zx { namespace autocompat {

bool MissileShouldClip()
{
	return ComputeMissileShouldClip((i_compatflags & COMPATF_MISSILECLIP) != 0, sv_autocompat,
		(gameinfo.gametype & GAME_DoomChex) != 0, level.maptype == MAPTYPE_DOOM);
}

int TransferredSpecial(int target, int model)
{
	return ComputeTransferredSpecial(target, model, SECRET_MASK,
		ComputeTransfersSecret((i_compatflags2 & COMPATF2_TRANSFERSECRET) != 0, sv_autocompat, gameinfo.gametype == GAME_Doom));
}

bool MikoportalWraps(fixed_t z)
{
	return ComputeMikoportalWraps(z.Raw(), (i_compatflags2 & COMPATF2_EMULATEMIKOPORTALS) != 0);
}

}} // namespace zx::autocompat
