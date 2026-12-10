// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The game's globals as script reads them: players and their PlayerInfo fields, playeringame, the level and its fields, consoleplayer, and the inventory natives handlers give and count with.

#include "a_pickups.h"
#include "actor.h"
#include "actorptrselect.h"
#include "d_player.h"
#include "doomstat.h"
#include "dthinker.h"
#include "g_level.h"
#include "p_acs.h"
#include "features/net-session/netrole.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/zscript.h"
#include "features/zscript/engine/netevents.h"
#include "features/zscript/computation/events_compute.h"
#include "features/zscript/vm/vm.h"

namespace zs {

// [rc4l] The level as a pointer, which is how script holds it.
static FLevelLocals *LevelPointer = &level;

// [rc4l] The player script reads as consoleplayer, which TicStarting keeps.
static int ScriptConsolePlayer = 0;

DEFINE_NATIVE_STRUCT(PlayerInfo, player_t)
DEFINE_NATIVE_STRUCT(UserCmd, usercmd_t)
DEFINE_NATIVE_STRUCT(LevelLocals, FLevelLocals)

// [rc4l] players has one slot past MAXPLAYERS in FUA, which script never sees, and playeringame is declared without its size.
DEFINE_GLOBAL_UNSIZED(players)
DEFINE_GLOBAL_UNSIZED(playeringame)
DEFINE_GLOBAL_NAMED(LevelPointer, level)
DEFINE_GLOBAL_NAMED(ScriptConsolePlayer, consoleplayer)
// [rc4l] The game's state, numbered as UZDoom numbers it.
DEFINE_GLOBAL(gamestate)

DEFINE_FIELD_NAMED(DThinker, Level, Level)

DEFINE_FIELD_X(PlayerInfo, player_t, mo)
// [rc4l] FUA keeps the move UZDoom's cmd is inside its ticcmd_t.
DEFINE_FIELD_NAMED_X(PlayerInfo, player_t, cmd.ucmd, cmd)
DEFINE_FIELD_X(UserCmd, usercmd_t, buttons)
DEFINE_FIELD_X(UserCmd, usercmd_t, pitch)
DEFINE_FIELD_X(UserCmd, usercmd_t, yaw)
DEFINE_FIELD_X(UserCmd, usercmd_t, roll)
DEFINE_FIELD_X(UserCmd, usercmd_t, forwardmove)
DEFINE_FIELD_X(UserCmd, usercmd_t, sidemove)
DEFINE_FIELD_X(UserCmd, usercmd_t, upmove)
DEFINE_FIELD_X(PlayerInfo, player_t, playerstate)
DEFINE_FIELD_X(PlayerInfo, player_t, original_oldbuttons)
DEFINE_FIELD_X(PlayerInfo, player_t, cls)
DEFINE_FIELD_X(PlayerInfo, player_t, DesiredFOV)
DEFINE_FIELD_X(PlayerInfo, player_t, FOV)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, viewz, viewz)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, viewheight, viewheight)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, deltaviewheight, deltaviewheight)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, bob, bob)
DEFINE_FIELD_FIXED_VECTOR_X(PlayerInfo, player_t, velx, vely, vel)
DEFINE_FIELD_X(PlayerInfo, player_t, centering)
DEFINE_FIELD_X(PlayerInfo, player_t, turnticks)
DEFINE_FIELD_X(PlayerInfo, player_t, attackdown)
DEFINE_FIELD_X(PlayerInfo, player_t, usedown)
DEFINE_FIELD_X(PlayerInfo, player_t, oldbuttons)
DEFINE_FIELD_X(PlayerInfo, player_t, health)
DEFINE_FIELD_X(PlayerInfo, player_t, inventorytics)
DEFINE_FIELD_X(PlayerInfo, player_t, CurrentPlayerClass)
DEFINE_FIELD_X(PlayerInfo, player_t, fragcount)
DEFINE_FIELD_X(PlayerInfo, player_t, WeaponState)
DEFINE_FIELD_X(PlayerInfo, player_t, ReadyWeapon)
DEFINE_FIELD_X(PlayerInfo, player_t, PendingWeapon)
DEFINE_FIELD_X(PlayerInfo, player_t, cheats)
DEFINE_FIELD_X(PlayerInfo, player_t, timefreezer)
DEFINE_FIELD_X(PlayerInfo, player_t, refire)
DEFINE_FIELD_X(PlayerInfo, player_t, waiting)
DEFINE_FIELD_X(PlayerInfo, player_t, killcount)
DEFINE_FIELD_X(PlayerInfo, player_t, itemcount)
DEFINE_FIELD_X(PlayerInfo, player_t, secretcount)
DEFINE_FIELD_X(PlayerInfo, player_t, damagecount)
DEFINE_FIELD_X(PlayerInfo, player_t, bonuscount)
DEFINE_FIELD_X(PlayerInfo, player_t, hazardcount)
DEFINE_FIELD_X(PlayerInfo, player_t, hazardinterval)
DEFINE_FIELD_X(PlayerInfo, player_t, hazardtype)
DEFINE_FIELD_X(PlayerInfo, player_t, poisoncount)
DEFINE_FIELD_X(PlayerInfo, player_t, poisontype)
DEFINE_FIELD_X(PlayerInfo, player_t, poisonpaintype)
DEFINE_FIELD_X(PlayerInfo, player_t, poisoner)
DEFINE_FIELD_X(PlayerInfo, player_t, attacker)
DEFINE_FIELD_X(PlayerInfo, player_t, extralight)
DEFINE_FIELD_X(PlayerInfo, player_t, fixedcolormap)
DEFINE_FIELD_X(PlayerInfo, player_t, fixedlightlevel)
DEFINE_FIELD_NAMED_X(PlayerInfo, player_t, morphTics, morphtics)
DEFINE_FIELD_X(PlayerInfo, player_t, MorphedPlayerClass)
DEFINE_FIELD_X(PlayerInfo, player_t, MorphStyle)
DEFINE_FIELD_X(PlayerInfo, player_t, MorphExitFlash)
DEFINE_FIELD_X(PlayerInfo, player_t, PremorphWeapon)
DEFINE_FIELD_X(PlayerInfo, player_t, chickenPeck)
DEFINE_FIELD_X(PlayerInfo, player_t, jumpTics)
DEFINE_FIELD_X(PlayerInfo, player_t, onground)
DEFINE_FIELD_X(PlayerInfo, player_t, respawn_time)
DEFINE_FIELD_X(PlayerInfo, player_t, camera)
DEFINE_FIELD_X(PlayerInfo, player_t, air_finished)
DEFINE_FIELD_X(PlayerInfo, player_t, LastDamageType)
DEFINE_FIELD_X(PlayerInfo, player_t, MUSINFOactor)
DEFINE_FIELD_X(PlayerInfo, player_t, MUSINFOtics)
DEFINE_FIELD_X(PlayerInfo, player_t, settings_controller)
DEFINE_FIELD_X(PlayerInfo, player_t, crouching)
DEFINE_FIELD_X(PlayerInfo, player_t, crouchdir)
DEFINE_FIELD_X(PlayerInfo, player_t, BlendR)
DEFINE_FIELD_X(PlayerInfo, player_t, BlendG)
DEFINE_FIELD_X(PlayerInfo, player_t, BlendB)
DEFINE_FIELD_X(PlayerInfo, player_t, BlendA)
DEFINE_FIELD_X(PlayerInfo, player_t, LogText)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, crouchfactor, crouchfactor)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, crouchoffset, crouchoffset)
DEFINE_FIELD_FIXED_X(PlayerInfo, player_t, crouchviewdelta, crouchviewdelta)
DEFINE_FIELD_X(PlayerInfo, player_t, ConversationNPC)
DEFINE_FIELD_X(PlayerInfo, player_t, ConversationPC)
DEFINE_FIELD_BAM_X(PlayerInfo, player_t, ConversationNPCAngle, ConversationNPCAngle)
DEFINE_FIELD_X(PlayerInfo, player_t, ConversationFaceTalker)

DEFINE_FIELD_X(LevelLocals, FLevelLocals, time)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, maptime)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, totaltime)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, starttime)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, partime)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, sucktime)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, cluster)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, clusterflags)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, levelnum)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, LevelName)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, MapName)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, NextMap)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, NextSecretMap)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, maptype)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, Music)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, musicorder)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, skytexture1)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, skytexture2)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, skyspeed1)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, skyspeed2)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, total_secrets)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, found_secrets)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, total_items)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, found_items)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, total_monsters)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, killed_monsters)
DEFINE_FIELD_SINGLE_X(LevelLocals, FLevelLocals, gravity, gravity)
DEFINE_FIELD_FIXED_X(LevelLocals, FLevelLocals, aircontrol, aircontrol)
DEFINE_FIELD_FIXED_X(LevelLocals, FLevelLocals, airfriction, airfriction)
DEFINE_FIELD_X(LevelLocals, FLevelLocals, airsupply)
DEFINE_FIELD_SINGLE_X(LevelLocals, FLevelLocals, teamdamage, teamdamage)

bool PlayerScriptRunsHere(const DObject *pawn)
{
	return PlayCodeRunsHere() || (consoleplayer >= 0 && consoleplayer < MAXPLAYERS && pawn == players[consoleplayer].mo);
}

void TicStarting()
{
	ScriptConsolePlayer = ComputeScriptConsolePlayer(playeringame, MAXPLAYERS, zx::net::IsServer(), consoleplayer);
	// [rc4l] The network events that arrived run before anything thinks, as UZDoom runs them from the tic's commands.
	RunNetworkEvents();
}

// [rc4l] FUA's give, which sends the item to clients; givecheat's differences from a script's give are left out.
DEFINE_ACTION_FUNCTION(AActor, GiveInventory)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(type, AInventory);
	PARAM_INT(amount);
	PARAM_BOOL(givecheat);
	(void)givecheat;
	ACTION_RETURN_BOOL(type != nullptr && DoGiveInv(self, type, amount));
}

DEFINE_ACTION_FUNCTION(AActor, CountInv)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(type, AInventory);
	PARAM_INT(selector);
	AActor *owner = COPY_AAPTR(self, selector);
	AInventory *item = owner != nullptr && type != nullptr ? owner->FindInventory(type) : nullptr;
	ACTION_RETURN_INT(item != nullptr ? item->Amount : 0);
}

DEFINE_ACTION_FUNCTION(AActor, FindInventory)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(type, AInventory);
	PARAM_BOOL(subclass);
	ACTION_RETURN_OBJECT(type != nullptr ? self->FindInventory(type, subclass) : nullptr);
}

DEFINE_ACTION_FUNCTION(AActor, GetPointer)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(selector);
	ACTION_RETURN_OBJECT(COPY_AAPTR(self, selector));
}

} // namespace zs
