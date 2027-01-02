/*
** thingdef.cpp
**
** Code pointers for Actor definitions
**
**---------------------------------------------------------------------------
** Copyright 2002-2006 Christoph Oelckers
** Copyright 2004-2006 Randy Heit
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
** 4. When not used as part of ZDoom or a ZDoom derivative, this code will be
**    covered by the terms of the GNU General Public License as published by
**    the Free Software Foundation; either version 2 of the License, or (at
**    your option) any later version.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#include "gi.h"
#include "g_level.h"
#include "actor.h"
#include "info.h"
#include "sc_man.h"
#include "tarray.h"
#include "w_wad.h"
#include "templates.h"
#include "r_defs.h"
#include "a_pickups.h"
#include "s_sound.h"
#include "cmdlib.h"
#include "p_lnspec.h"
#include "p_enemy.h"
#include "a_action.h"
#include "decallib.h"
#include "m_random.h"
#include "d_dehacked.h"
#include "team.h"			// [rc4l] teamgame (A_FindTracer friend check)
#include "features/subtic/subtic.h"	// [Doruk-Aksoy] SetActorSpeed
#include "features/mbf21/computation/codeptr_compute.h"	// [Doruk-Aksoy] UZDoom's MBF21 maths
#include <cmath>
#include <cstdint>
#include "d_event.h"		// [rc4l] BT_ATTACK (A_RefireTo)
#include "features/mbf21/computation/hitscan_spread_compute.h"
#include "features/a_fireprojectile/computation/fireprojectile_ammo_compute.h"
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] a half-turned caller's spawns and shots
#include "i_system.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "c_console.h"
#include "doomerrors.h"
#include "a_sharedglobal.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"	// [Doruk-Aksoy] a call's script position
#include "features/decorate-uzdoom/uservars.h"
#include "features/decorate-uzdoom/shadowaim.h"
#include "features/decorate-uzdoom/checks.h"	// [Doruk-Aksoy] the Check* tests the A_ jumps share with expressions
#include "features/decorate-uzdoom/computation/checks_compute.h"
#include "features/net-session/netrole.h"
#include "features/net-client/ownstops.h"   // [MGOOOOOO] whose A_StopSound a client leaves to the server
#include "features/acs-parity/acsparity.h"
#include "features/decorate-uzdoom/computation/decoratemath_compute.h"
#include "features/decorate-uzdoom/computation/decorateparams_compute.h"
#include "features/decorate-uzdoom/computation/radiusgive_compute.h"
#include "features/decorate-uzdoom/computation/weaponparams_compute.h"
#include "features/decorate-uzdoom/computation/actionparams_compute.h"
#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"
#include "features/decorate-uzdoom/computation/spritelook_compute.h"
#include "features/decorate-uzdoom/exactvalues.h"
#include "features/decals/decals.h"	// [Doruk-Aksoy] MarkActorSpray
#include "v_video.h"
#include "v_font.h"
#include "doomstat.h"
#include "v_palette.h"
#include "g_shared/a_specialspot.h"
#include "actorptrselect.h"
#include "m_bbox.h"
#include "r_data/r_translate.h"
#include "p_trace.h"
#include "p_setup.h"
#include "gstrings.h"
// [BB] new #includes.
#include "deathmatch.h"
#include "features/trnslate/trnslate.h"
#include "features/actor-flags/actorflags.h"
#include "features/net-replication/actorstate.h"
#include "features/net-replication/playerstate.h"
#include "features/net-replication/effects.h"	// [Doruk-Aksoy] A_SoundVolume to clients
#include "features/net-replication/stateprints.h"	// [MGOOOOOO] A_PrintBold to clients
#include "features/net-replication/statesounds.h"
#include "features/net-snapshot/ghostactor.h"	// [Doruk-Aksoy] MirrorTakesJump
#include "features/attach-light/attachlight.h"	// [Doruk-Aksoy] A_AttachLightDef, A_AttachLight, A_RemoveLight
#include "features/change-model/changemodel.h"	// [Doruk-Aksoy] A_ChangeModel and the model flag actions
#include "features/decorate-uzdoom/mugshot.h"	// [Doruk-Aksoy] A_SetMugshotState
#include "cl_main.h"
#include "cl_demo.h"
#include "invasion.h"
#include "sv_commands.h"
#include "p_acs.h"
#include "unlagged.h"
#include "d_netinf.h"
// [MGOOOOOO] Pure decision logic for A_JumpIfInput.
#include "features/jumpifinput/computation/jumpifinput_compute.h"
#include "features/actorresize/actorresize.h"
#include "features/actorresize/resize.h"   // [Doruk-Aksoy] ResizeActor
#include "features/spawnprojectile/computation/spawnprojectile_compute.h"
#include "features/sound-overlap/computation/sound_overlap_compute.h"   // [Doruk-Aksoy] A_StartSound's flags as a channel
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] ClientEffect
#include "features/net-snapshot/computation/toldrender_compute.h"	// [MGOOOOOO] SNAP_OWN_ANGLE
#include "features/net-snapshot/ghostactor.h"	// [Kaori-Chani] MirrorAimRef
#include "features/net-snapshot/missilerun.h"	// [Kaori-Chani] ShotOptions
#include "features/blockmap-filter/cellarrays.h"	// [Doruk-Aksoy] zx::cells::Refresh
#include "features/decorate-blocks/blocks.h"	// [Doruk-Aksoy] a { } block's jumps
#include "features/decorate-blocks/computation/blocks_compute.h"	// [Doruk-Aksoy] a { } block's native field writes
#include "features/own-eye/owneye.h"	// [Doruk-Aksoy] Placed
#include "features/warp/warp.h"	// [Doruk-Aksoy] ThingWarp, UZDoom's P_Thing_Warp
#include "features/sticky/sticky.h"	// [MGOOOOOO] A_fua_Stick, A_fua_Unstick
#include "p_effect.h"	// [Doruk-Aksoy] P_SpawnAcsParticle for A_SpawnParticle
#include "features/decorate-uzdoom/computation/actionflags_compute.h"	// [Doruk-Aksoy] A_Teleport's TF_OVERRIDE and TF_SENSITIVEZ
#include "features/decorate-uzdoom/clientside.h"   // [Doruk-Aksoy] UZDoom's client-side actors
#include "features/effects/effects.h"   // [Doruk-Aksoy] StandInToken, an effect record's own inventory tokens
#include "features/actor-refs/actorrefs.h"	// [Doruk-Aksoy] GivenTid
#include "features/accurate-aim/accurateaim.h"	// [Doruk-Aksoy] HitscanZ

static FRandom pr_camissile ("CustomActorfire");
static FRandom pr_camelee ("CustomMelee");
static FRandom pr_cabullet ("CustomBullet");
static FRandom pr_cajump ("CustomJump");
static FRandom pr_cwbullet ("CustomWpBullet");
static FRandom pr_cwjump ("CustomWpJump");
static FRandom pr_cwpunch ("CustomWpPunch");
static FRandom pr_grenade ("ThrowGrenade");
static FRandom pr_crailgun ("CustomRailgun");
static FRandom pr_spawndebris ("SpawnDebris");
static FRandom pr_spawnitemex ("SpawnItemEx");
static FRandom pr_burst ("Burst");
static FRandom pr_monsterrefire ("MonsterRefire");
static FRandom pr_teleport("A_Teleport");

//==========================================================================
//
// [BB] Used in all code pointers that spawn actors to handle
// the NETFL_CLIENTSIDEONLY property.
//
//==========================================================================
bool NETWORK_ShouldActorNotBeSpawned ( const AActor *pSpawner, const PClass *pSpawnType, const bool bForceClientSide )
{
	// [BB] Nothing to spawn.
	if ( pSpawnType == NULL )
		return true;

	bool bSpawnOnClient = ( bForceClientSide
	                        || ( pSpawner && ( pSpawner->NetworkFlags & NETFL_CLIENTSIDEONLY ) )
	                        || ( GetDefaultByType(pSpawnType)->NetworkFlags & NETFL_CLIENTSIDEONLY )
	                      );

	// [BB] Clients don't spawn non-client side only things.
	if ( NETWORK_InClientMode() && !bSpawnOnClient )
		return true;
	// [BB] The server doesn't spawn client side only things.
	else if ( ( NETWORK_GetState( ) == NETSTATE_SERVER ) && bSpawnOnClient )
		return true;
	else
		return false;
}

//==========================================================================
//
// ACustomInventory :: CallStateChain
//
// Executes the code pointers in a chain of states
// until there is no next state
//
//==========================================================================

bool ACustomInventory::CallStateChain (AActor *actor, FState * State)
{
	StateCallData StateCall;
	bool result = false;
	int counter = 0;

	while (State != NULL)
	{
		// Assume success. The code pointer will set this to false if necessary
		StateCall.State = State;
		StateCall.Result = true;
		if (State->CallAction(actor, this, &StateCall))
		{
			// collect all the results. Even one successful call signifies overall success.
			result |= StateCall.Result;
		}


		// Since there are no delays it is a good idea to check for infinite loops here!
		counter++;
		if (counter >= 10000)	break;

		if (StateCall.State == State) 
		{
			// Abort immediately if the state jumps to itself!
			if (State == State->GetNextState()) 
			{
				// [AK] The server handles state chain results, so if the client
				// reaches here, then it already succeeded on the server's end.
				// Thus, let it succeed on the client's end, even in this case,
				// because they likely didn't predict the result properly.
				if (NETWORK_InClientMode())
					return true;

				return false;
			}
			
			// If both variables are still the same there was no jump
			// so we must advance to the next state.
			State = State->GetNextState();
		}
		else 
		{
			State = StateCall.State;
		}
	}

	// [TP] The server handles state chain results. The client considers everything to succeed. This way, the client is
	// immune to state chain failure in event it cannot predict the result properly. Since the client is here, it has
	// already succeded on the server. Without this, clients would sometimes be unable to handle e.g. GiveInventory
	// messages properly for CustomInventory items with Pickup states that call ACS.
	if (NETWORK_InClientMode())
		return true;

	return result;
}

//==========================================================================
//
// A_RearrangePointers
//
// Allow an actor to change its relationship to other actors by
// copying pointers freely between TARGET MASTER and TRACER.
// Can also assign null value, but does not duplicate A_ClearTarget.
//
//==========================================================================


DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RearrangePointers)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(ptr_target, 0);
	ACTION_PARAM_INT(ptr_master, 1);
	ACTION_PARAM_INT(ptr_tracer, 2);
	ACTION_PARAM_INT(flags, 3);

	// Rearrange pointers internally

	// Fetch all values before modification, so that all fields can get original values
	AActor
		*gettarget = self->target,
		*getmaster = self->master,
		*gettracer = self->tracer;

	switch (ptr_target) // pick the new target
	{
	case AAPTR_MASTER:
		self->target = getmaster;
		if (!(PTROP_UNSAFETARGET & flags)) VerifyTargetChain(self);
		break;
	case AAPTR_TRACER:
		self->target = gettracer;
		if (!(PTROP_UNSAFETARGET & flags)) VerifyTargetChain(self);
		break;
	case AAPTR_NULL:
		self->target = NULL;
		// THIS IS NOT "A_ClearTarget", so no other targeting info is removed
		break;
	}

	// presently permitting non-monsters to set master
	switch (ptr_master) // pick the new master
	{
	case AAPTR_TARGET:
		self->master = gettarget;
		if (!(PTROP_UNSAFEMASTER & flags)) VerifyMasterChain(self);
		break;
	case AAPTR_TRACER:
		self->master = gettracer;
		if (!(PTROP_UNSAFEMASTER & flags)) VerifyMasterChain(self);
		break;
	case AAPTR_NULL:
		self->master = NULL;
		break;
	}

	switch (ptr_tracer) // pick the new tracer
	{
	case AAPTR_TARGET:
		self->tracer = gettarget;
		break; // no verification deemed necessary; the engine never follows a tracer chain(?)
	case AAPTR_MASTER:
		self->tracer = getmaster;
		break; // no verification deemed necessary; the engine never follows a tracer chain(?)
	case AAPTR_NULL:
		self->tracer = NULL;
		break;
	}
}

//==========================================================================
//
// A_TransferPointer
//
// Copy one pointer (MASTER, TARGET or TRACER) from this actor (SELF),
// or from this actor's MASTER, TARGET or TRACER.
//
// You can copy any one of that actor's pointers
//
// Assign the copied pointer to any one pointer in SELF,
// MASTER, TARGET or TRACER.
//
// Any attempt to make an actor point to itself will replace the pointer
// with a null value.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_TransferPointer)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(ptr_source, 0);
	ACTION_PARAM_INT(ptr_recepient, 1);
	ACTION_PARAM_INT(ptr_sourcefield, 2);
	ACTION_PARAM_INT(ptr_recepientfield, 3);
	ACTION_PARAM_INT(flags, 4);

	AActor *source, *recepient;

	// Exchange pointers with actors to whom you have pointers (or with yourself, if you must)

	source = COPY_AAPTR(self, ptr_source);
	COPY_AAPTR_NOT_NULL(self, recepient, ptr_recepient); // pick an actor to store the provided pointer value

	// convert source from dataprovider to data
 
	source = COPY_AAPTR(source, ptr_sourcefield);

	if (source == recepient) source = NULL; // The recepient should not acquire a pointer to itself; will write NULL

	if (ptr_recepientfield == AAPTR_DEFAULT) ptr_recepientfield = ptr_sourcefield; // If default: Write to same field as data was read from

	ASSIGN_AAPTR(recepient, ptr_recepientfield, source, flags);
}

//==========================================================================
//
// A_CopyFriendliness
//
// Join forces with one of the actors you are pointing to (MASTER by default)
//
// Normal CopyFriendliness reassigns health. This function will not.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CopyFriendliness)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(ptr_source, 0);
	
	if (self->player) return;

	AActor *source;
	COPY_AAPTR_NOT_NULL(self, source, ptr_source);
	self->CopyFriendliness(source, false, false); // No change in current target or health
}

//==========================================================================
//
// Simple flag changers
//
//==========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_SetSolid)
{
	self->flags |= MF_SOLID;
}

DEFINE_ACTION_FUNCTION(AActor, A_UnsetSolid)
{
	self->flags &= ~MF_SOLID;
}

DEFINE_ACTION_FUNCTION(AActor, A_SetFloat)
{
	self->flags |= MF_FLOAT;
}

DEFINE_ACTION_FUNCTION(AActor, A_UnsetFloat)
{
	self->flags &= ~(MF_FLOAT|MF_INFLOAT);
}

//==========================================================================
//
// Customizable attack functions which use actor parameters.
//
//==========================================================================
// [MGOOOOOO] The missile of DoAttack and A_CustomComboAttack, one body for both: height over the caller's feet, or hung that far under its top when reversed (features/reverse-gravity).
static void SpawnAttackMissile (AActor *self, const PClass *type, fixed_t height)
{
	// This seemingly senseless code is needed for proper aiming.
	const fixed_t rise = zx::reversegravity::SpawnRise (self, height + self->GetBobOffset(), type) - 32*FRACUNIT;
	self->z += rise;
	AActor *missile = P_SpawnMissileXYZ (self->x, self->y, self->z + 32*FRACUNIT, self, self->target, type, false);
	self->z -= rise;

	if (missile)
	{
		// automatic handling of seeker missiles
		if (missile->flags2&MF2_SEEKERMISSILE)
		{
			missile->tracer=self->target;
		}
		bool bSucces = P_CheckMissileSpawn(missile, self->radius, true, false);

		// [BC] If we're the server, tell clients to spawn the missile.
		if ( bSucces && ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
			SERVERCOMMANDS_SpawnMissile( missile );
	}
}

static void DoAttack (AActor *self, bool domelee, bool domissile,
					  int MeleeDamage, FSoundID MeleeSound, const PClass *MissileType,fixed_t MissileHeight)
{
	// [BC] Let the server play these sounds.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (self->target == NULL) return;

	A_FaceTarget (self);
	if (domelee && MeleeDamage>0 && self->CheckMeleeRange ())
	{
		int damage = pr_camelee.HitDice(MeleeDamage);
		if (MeleeSound) S_Sound (self, CHAN_WEAPON, MeleeSound, 1, ATTN_NORM, true );	// [BC] Inform the clients.
		int newdam = P_DamageMobj (self->target, self, self, damage, NAME_Melee);
		P_TraceBleed (newdam > 0 ? newdam : damage, self->target, self);
	}
	else if (domissile && MissileType != NULL)
	{
		SpawnAttackMissile (self, MissileType, MissileHeight);
	}
}

DEFINE_ACTION_FUNCTION(AActor, A_MeleeAttack)
{
	int MeleeDamage = self->GetClass()->Meta.GetMetaInt (ACMETA_MeleeDamage, 0);
	FSoundID MeleeSound =  self->GetClass()->Meta.GetMetaInt (ACMETA_MeleeSound, 0);
	DoAttack(self, true, false, MeleeDamage, MeleeSound, NULL, 0);
}

DEFINE_ACTION_FUNCTION(AActor, A_MissileAttack)
{
	const PClass *MissileType=PClass::FindClass((ENamedName) self->GetClass()->Meta.GetMetaInt (ACMETA_MissileName, NAME_None));
	fixed_t MissileHeight= self->GetClass()->Meta.GetMetaFixed (ACMETA_MissileHeight, 32*FRACUNIT);
	DoAttack(self, false, true, 0, 0, MissileType, MissileHeight);
}

DEFINE_ACTION_FUNCTION(AActor, A_ComboAttack)
{
	int MeleeDamage = self->GetClass()->Meta.GetMetaInt (ACMETA_MeleeDamage, 0);
	FSoundID MeleeSound =  self->GetClass()->Meta.GetMetaInt (ACMETA_MeleeSound, 0);
	const PClass *MissileType=PClass::FindClass((ENamedName) self->GetClass()->Meta.GetMetaInt (ACMETA_MissileName, NAME_None));
	fixed_t MissileHeight= self->GetClass()->Meta.GetMetaFixed (ACMETA_MissileHeight, 32*FRACUNIT);
	DoAttack(self, true, true, MeleeDamage, MeleeSound, MissileType, MissileHeight);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_BasicAttack)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(MeleeDamage, 0);
	ACTION_PARAM_SOUND(MeleeSound, 1);
	ACTION_PARAM_CLASS(MissileType, 2);
	ACTION_PARAM_FIXED(MissileHeight, 3);

	if (MissileType == NULL) return;
	DoAttack(self, true, true, MeleeDamage, MeleeSound, MissileType, MissileHeight);
}

//==========================================================================
//
// Custom sound functions. 
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_PlaySound)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_SOUND(soundid, 0);
	ACTION_PARAM_INT(channel, 1);
	ACTION_PARAM_FLOAT(volume, 2);
	ACTION_PARAM_BOOL(looping, 3);
	ACTION_PARAM_FLOAT(attenuation, 4);
	ACTION_PARAM_BOOL(local, 5);
	ACTION_PARAM_FLOAT(pitch, 6);

	// [BC] Let the server play these sounds.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	// [Doruk-Aksoy] uzdoom@578bf9b09c and 15eabfd055: local, heard only from the caller's view as ACS PlaySound's, and a pitch as A_StartSound's.
	const int enginePitch = ComputeStartSoundPitch( pitch );
	if ( local )
	{
		zx::netreplication::PlayLocalSound( self, looping ? ( channel | CHAN_LOOP | CHAN_NOSTOP ) : channel, soundid, volume, enginePitch );	// [Doruk-Aksoy] uzdoom@b7e1a35e6f: a loop does not restart itself
		return;
	}

	if (!looping)
	{
		// [AK] If we're the server, we have to update the list of looping sound channels.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			// [AK] Don't loop this sound if it's already looping on this channel.
			if (( channel & CHAN_LOOP ) && ( SERVER_IsChannelLooping( self, channel&7, soundid ) ))
				return;

			SERVER_UpdateLoopingChannels( self, channel, soundid, volume, attenuation, ( channel & CHAN_LOOP ) == false, enginePitch );
		}

		S_Sound (self, channel, soundid, volume, attenuation, true, enginePitch );	// [BC] Inform the clients.
	}
	else
	{
		if (!S_IsActorPlayingSomething (self, channel&7, soundid))
		{
			// [AK] Don't play the sound if it's already looping on this channel on the server.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( SERVER_IsChannelLooping( self, channel&7, soundid ) ))
				return;

			S_Sound (self, channel | CHAN_LOOP, soundid, volume, attenuation, false, enginePitch);

			// [BC] If we're the server, tell clients to play the sound.
			// [Dusk] We need to respect existing sound play since this is a looped sound.
			// [AK] Add this channel to the list of looping channels.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: not where the sound event already took it.
				if ( zx::netsnapshot::SoundTaken( self, channel | CHAN_LOOP, soundid ) == false )
					SERVERCOMMANDS_SoundActor( self, channel | CHAN_LOOP, S_GetName( soundid ),
						volume, attenuation, MAXPLAYERS, 0, true, enginePitch );
				SERVER_UpdateLoopingChannels( self, channel, soundid, volume, attenuation, false, enginePitch );
			}
		}
	}
}

// [Doruk-Aksoy] A_StopSound's body, which A_StopSoundEx runs too and A_StopSounds for each slot of its range.
static void StopSoundFromState(AActor *self, AActor *stateowner, int slot)
{
	// [AK] We need to handle this differently if the calling actor is a CustomInventory item
	// being picked up. Let the server tell the clients to stop the sound.
	if (( stateowner != NULL ) && ( stateowner != self ) && ( stateowner->IsKindOf( RUNTIME_CLASS( ACustomInventory ))))
	{
		if (( NETWORK_InClientMode( )) && (( stateowner->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ))
			return;
	}

	// [MGOOOOOO] A client runs another player's states a tic or two off the sounds the server tells it, and its own stop cut the shot after it.
	if ( zx::netclient::LeavesStopToServer( self ))
		return;

	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
	{
		S_StopSound(self, slot);
		return;
	}

	// [Doruk-Aksoy] Every stop goes out, as a client runs the state before the server's sounds reach it and stopped nothing.
	// [MGOOOOOO] Not by S_StopSound, which tells a player's stop a second time and a server has no sounds to stop.
	SERVERCOMMANDS_StopSound( self, slot );

	// [AK] If we're the server, remove this channel from the list of looping channels.
	SERVER_UpdateLoopingChannels( self, slot, 0, 0, 0, true );
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_StopSound)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(slot, 0);

	StopSoundFromState(self, stateowner, slot);
}

//==========================================================================
//
// [Doruk-Aksoy] A_StopSounds(chanmin, chanmax) and A_StopAllSounds, from
// uzdoom@4cf7c6351dcedf8b746dbf864fa9b07b1011d2cb and uzdoom@55284d46bf9eebcf2a332f16798e2302ec02388c.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_StopSounds)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(chanmin, 0);
	ACTION_PARAM_INT(chanmax, 1);

	const SoundSlotRange range = ComputeStopSoundsRange(chanmin, chanmax);
	for (int slot = range.first; slot <= range.last; slot++)
		StopSoundFromState(self, stateowner, slot);
}

DEFINE_ACTION_FUNCTION(AActor, A_StopAllSounds)
{
	const SoundSlotRange range = ComputeStopSoundsRange(0, 0);
	for (int slot = range.first; slot <= range.last; slot++)
		StopSoundFromState(self, stateowner, slot);
}

//==========================================================================
//
// [Doruk-Aksoy] A_SoundVolume(slot, volume), uzdoom@ca55d8993f0f65362fc247a12259aeb75ae60e5e: the server
// changes it and every client follows, as ACS SoundVolume does.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SoundVolume)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(slot, 0);
	ACTION_PARAM_FLOAT(volume, 1);

	if ( zx::net::InClientMode() && ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
		return;

	S_ChangeSoundVolume(self, slot, volume);
	zx::netreplication::SendSoundVolume(self, slot, volume);
}

//==========================================================================
//
// [Doruk-Aksoy] A_SoundPitch(slot, pitch), uzdoom@15eabfd055: the sounds on that one slot take the rate (1 normal),
// from the server to every client and into the loop a joiner hears.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SoundPitch)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(slot, 0);
	ACTION_PARAM_FLOAT(pitch, 1);

	if ( zx::net::InClientMode() && ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
		return;

	const int enginePitch = ComputeChannelPitch(pitch);
	S_ChangeSoundPitch(self, slot, enginePitch);
	zx::netreplication::SendSoundPitch(self, slot, enginePitch);
}

//==========================================================================
//
// These come from a time when DECORATE constants did not exist yet and
// the sound interface was less flexible. As a result the parameters are
// not optimal and these functions have been deprecated in favor of extending
// A_PlaySound and A_StopSound.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_PlayWeaponSound)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_SOUND(soundid, 0);
	ACTION_PARAM_BOOL(fullvol, 1);	// [Doruk-Aksoy] uzdoom: heard everywhere at full volume

	S_Sound (self, CHAN_WEAPON, soundid, 1, fullvol ? ATTN_NONE : ATTN_NORM);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_PlaySoundEx)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_SOUND(soundid, 0);
	ACTION_PARAM_NAME(channel, 1);
	ACTION_PARAM_BOOL(looping, 2);
	ACTION_PARAM_INT(attenuation_raw, 3);

	// [BB] Let the server play these sounds.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	float attenuation;
	switch (attenuation_raw)
	{
		case -1: attenuation = ATTN_STATIC;	break; // drop off rapidly
		default:
		case  0: attenuation = ATTN_NORM;	break; // normal
		case  1:
		case  2: attenuation = ATTN_NONE;	break; // full volume
	}

	if (channel < NAME_Auto || channel > NAME_SoundSlot7)
	{
		channel = NAME_Auto;
	}

	if (!looping)
	{
		// [AK] If we're the server, we have to update the list of looping sound channels.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			// [Doruk-Aksoy] The slot, as the looping branch below uses, not the channel name's index, which recorded a loop on the wrong slot.
			const int slot = int(channel) - NAME_Auto;

			// [AK] Don't loop this sound if it's already looping on this channel.
			if (( slot & CHAN_LOOP ) && ( SERVER_IsChannelLooping( self, slot & 7, soundid ) ))
				return;

			SERVER_UpdateLoopingChannels( self, slot, soundid, 1, attenuation, ( slot & CHAN_LOOP ) == false );
		}

		S_Sound (self, int(channel) - NAME_Auto, soundid, 1, attenuation, true );	// [BB] Inform the clients.
	}
	else
	{
		if (!S_IsActorPlayingSomething (self, int(channel) - NAME_Auto, soundid))
		{
			// [AK] If we're the server, check if this sound isn't already looping on the same channel.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( SERVER_IsChannelLooping( self, ( int(channel) - NAME_Auto ) & 7, soundid ) ) )
				return;

			S_Sound (self, (int(channel) - NAME_Auto) | CHAN_LOOP, soundid, 1, attenuation);

			// [BB] If we're the server, tell clients to play the sound, but only if they are not already playing something for this actor.
			// [AK] Add this channel to the list of looping channels.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: not where the sound event already took it.
				const int loopSlot = ( int(channel) - NAME_Auto ) | CHAN_LOOP;
				if ( zx::netsnapshot::SoundTaken( self, loopSlot, soundid ) == false )
					SERVERCOMMANDS_SoundActor( self, loopSlot, S_GetName( soundid ), 1, attenuation,
						MAXPLAYERS, 0, true );
				SERVER_UpdateLoopingChannels( self, int(channel) - NAME_Auto, soundid, 1, attenuation, false );
			}
		}
	}
}

//==========================================================================
//
// [rc4l] A_StartSound -- the modern successor to A_PlaySound. Ported from
// uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514 (actor.zs A_StartSound). Mods (Eviternity II
// among them) call it by name from DECORATE. `flags` carries uzdoom's EChanFlags:
//   CHANF_OVERLAP -- play beside what the slot already holds (features/sound-overlap).
//   CHANF_NOSTOP  -- do not start while the actor already plays this sound on the slot, as uzdoom's S_PlaySoundPitch checks.
//   CHANF_LOOP    -- loop, with the same server-side looping-channel bookkeeping as A_PlaySound.
//   CHANF_LISTENERZ, CHANF_MAYBE_LOCAL, CHANF_UI, CHANF_NOPAUSE -- passed on with the sound, as the channel flags they are here.
//   CHANF_LOCAL    -- [Doruk-Aksoy] heard unplaced at full volume only by the player whose view the actor is.
//   CHANF_SINGULAR -- [Doruk-Aksoy] start nothing while this sound already plays anywhere, as SNDINFO's $singular.
// `pitch` is honoured by the networked-sound-pitch change, and `startTime` starts the sound that many seconds in.
//
//==========================================================================
enum
{
	CHANF_LOOP		= 256,
};

// [Doruk-Aksoy] A_StartSound's body, which A_StartSoundIfNotSame runs too.
static void StartSoundFromState(AActor *self, FSoundID soundid, int slot, int flags, float volume, float attenuation, float pitch, float startTime)
{
	// [BC]-style: let the server drive actor sounds.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	// [Doruk-Aksoy] uzdoom@e82565373f: the flags go on with the sound, so CHANF_OVERLAP plays on the slot asked for and S_Sound weighs CHANF_NOSTOP.
	int channel = ComputeStartSoundChannel( slot, flags );

	// [rc4l] uzdoom pitch is a playback-rate multiplier (1.0 = normal, 0.0 = "use default"). Convert
	// to this engine's NORM_PITCH=128 integer scale; -1 means "no explicit pitch" so the normal
	// (possibly randomised) default is used and the client computes its own.
	const int enginePitch = ComputeStartSoundPitch( pitch );

	// [Doruk-Aksoy] uzdoom@b7e1a35e6f: a local sound plays with no source for whoever views from this actor, its loop and CHANF_NOSTOP with it.
	if ( flags & CHAN_LOCAL )
	{
		zx::netreplication::PlayLocalSound( self, ( flags & CHANF_LOOP ) ? ( channel | CHAN_LOOP ) : channel, soundid, volume, enginePitch, startTime );
		return;
	}

	if ( flags & CHANF_LOOP )
	{
		// [rc4l] Looping path mirrors A_PlaySound: don't restack a loop already playing on this
		// channel, and keep the server's looping-channel list in sync for late-joining clients.
		if ( S_IsActorPlayingSomething( self, channel & 7, soundid ) )
			return;

		if (( NETWORK_GetState() == NETSTATE_SERVER ) && SERVER_IsChannelLooping( self, channel & 7, soundid ))
			return;

		S_Sound( self, channel | CHAN_LOOP, soundid, volume, attenuation, false, enginePitch, startTime );

		if ( NETWORK_GetState() == NETSTATE_SERVER )
		{
			// [Doruk-Aksoy] uzdoom@1b80b7bf2f: a loop started partway in goes with its start time.
			// [Kaori-Chani] features/net-snapshot: else SoundActor, unless the sound event took it.
			if ( startTime > 0.f )
				zx::netreplication::SendSoundAt( self, channel | CHAN_LOOP, soundid, volume, attenuation, enginePitch, startTime, true );
			else if ( zx::netsnapshot::SoundTaken( self, channel | CHAN_LOOP, soundid ) == false )
				SERVERCOMMANDS_SoundActor( self, channel | CHAN_LOOP, S_GetName( soundid ),
					volume, attenuation, MAXPLAYERS, 0, true, enginePitch );
			SERVER_UpdateLoopingChannels( self, channel, soundid, volume, attenuation, false, enginePitch );
		}
	}
	else
	{
		// Non-looping: clear any looping record this channel held, then play + replicate.
		if ( NETWORK_GetState() == NETSTATE_SERVER )
			SERVER_UpdateLoopingChannels( self, channel, soundid, volume, attenuation, ( channel & CHAN_LOOP ) == false, enginePitch );

		S_Sound( self, channel, soundid, volume, attenuation, true, enginePitch, startTime );	// true = replicate to clients
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_StartSound)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_SOUND(soundid, 0);
	ACTION_PARAM_INT(slot, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_FLOAT(volume, 3);
	ACTION_PARAM_FLOAT(attenuation, 4);
	ACTION_PARAM_FLOAT(pitch, 5);
	ACTION_PARAM_FLOAT(startTime, 6);

	StartSoundFromState(self, soundid, slot, flags, volume, attenuation, pitch, startTime);
}

//==========================================================================
//
// [Doruk-Aksoy] A_StartSoundIfNotSame(sound, checkagainst, ...), uzdoom@c926b7533f4ab359492b6a95888811109052471d:
// A_StartSound unless the two sounds are the same for this actor, as a player's *land and *grunt can be.
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_StartSoundIfNotSame)
{
	ACTION_PARAM_START(8);
	ACTION_PARAM_SOUND(soundid, 0);
	ACTION_PARAM_SOUND(checkid, 1);
	ACTION_PARAM_INT(slot, 2);
	ACTION_PARAM_INT(flags, 3);
	ACTION_PARAM_FLOAT(volume, 4);
	ACTION_PARAM_FLOAT(attenuation, 5);
	ACTION_PARAM_FLOAT(pitch, 6);
	ACTION_PARAM_FLOAT(startTime, 7);

	if (!S_AreSoundsEquivalent(self, int(soundid), int(checkid)))
		StartSoundFromState(self, soundid, slot, flags, volume, attenuation, pitch, startTime);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_StopSoundEx)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_NAME(channel, 0);

	if (channel > NAME_Auto && channel <= NAME_SoundSlot7)
	{
		StopSoundFromState(self, stateowner, int(channel) - NAME_Auto);
	}
}

//==========================================================================
//
// [rc4l] A_NoiseAlert -- alerts nearby monsters (via sound flood-fill) to the caller's target.
// Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514 (mbf21.zs A_NoiseAlert), where it
// is `if (target) SoundAlert(target)`. Eviternity II calls it by name from DECORATE. Monster
// alerting is server-authoritative, so clients no-op (mirrors A_AlertMonsters).
//
//==========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_NoiseAlert)
{
	if ( NETWORK_InClientMode() )
		return;

	if ( self->target != NULL )
		P_NoiseAlert( self->target, self );
}

//==========================================================================
//
// Generic seeker missile function
//
//==========================================================================
static FRandom pr_seekermissile ("SeekerMissile");
enum
{
	SMF_LOOK = 1,
	SMF_PRECISE = 2,
	SMF_CURSPEED = 4,
};
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SeekerMissile)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(ang1, 0);
	ACTION_PARAM_INT(ang2, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_INT(chance, 3);
	ACTION_PARAM_INT(distance, 4);

	if ((flags & SMF_LOOK) && (self->tracer == 0) && (pr_seekermissile()<chance))
	{
		self->tracer = P_RoughMonsterSearch (self, distance, true);
	}
	if (!P_SeekerMissile(self, clamp<int>(ang1, 0, 90) * ANGLE_1, clamp<int>(ang2, 0, 90) * ANGLE_1, !!(flags & SMF_PRECISE), !!(flags & SMF_CURSPEED)))
	{
		if (flags & SMF_LOOK)
		{ // This monster is no longer seekable, so let us look for another one next time.
			self->tracer = NULL;
		}
	}
}

//==========================================================================
//
// Hitscan attack with a customizable amount of bullets (specified in damage)
//
//==========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_BulletAttack)
{
	int i;
	int bangle;
	int slope;
		
	if (!self->target) return;

	A_FaceTarget (self);
	bangle = self->angle;

	slope = (int)(P_AimLineAttack (self, bangle, MISSILERANGE));

	S_Sound (self, CHAN_WEAPON, self->Ext().AttackSound, 1, ATTN_NORM, true );	// [BC] Inform the clients.
	for (i = self->GetMissileDamage (0, 1); i > 0; --i)
    {
		int angle = bangle + (pr_cabullet.Random2() << 20);
		int damage = ((pr_cabullet()%5)+1)*3;
		P_LineAttack(self, angle, MISSILERANGE, slope, damage,
			NAME_Hitscan, NAME_BulletPuff);
    }
}


//==========================================================================
//
// Do the state jump
//
//==========================================================================
// [BC] Added clientUpdateFlags.
static void DoJump(AActor * self, FState * CallingState, FState *jumpto, StateCallData *statecall, ClientJumpUpdateFlags clientUpdateFlags)
{
	if (jumpto == NULL) return;
	// [Doruk-Aksoy] uzdoom@62afe5f0a9: a call in a { } block hands its jump to the block, which takes it only when returned.
	if (zx::decorateblocks::CaptureJump(self, CallingState, jumpto, clientUpdateFlags.GetValue())) return;
	// [Doruk-Aksoy] A snapshot mirror running a frame a jump passed takes its effects and not its jump, the record's set being where it goes.
	if (zx::netsnapshot::MirrorRunsAlone(self)) return;

	// [overlay] The psprite layer whose state action is currently running (0 = not a psprite
	// action), and its node. Used to route the jump to the executing layer below.
	pspdef_t *pspLayerPtr = NULL;
	const int pspLayer = (self->player != NULL) ? P_GetCurrentPSpriteLayer() : 0;
	if (pspLayer != 0)
		pspLayerPtr = self->player->psprites.Find(pspLayer);

	if (statecall != NULL)
	{
		statecall->State = jumpto;
	}
	// [overlay] A jump inside a psprite state action targets the layer that is executing.
	// Detecting that via the tracked current layer -- instead of matching CallingState against
	// psprites[ps_weapon/ps_flash].state -- means an overlay that happens to share a state
	// pointer with the weapon layer can no longer hijack it (which fired the weapon early).
	else if (pspLayerPtr != NULL && pspLayerPtr->state == CallingState)
	{
		// [BB] If we're the server, tell clients to change the thing's state.
		// [Doruk-Aksoy] Every layer's, an overlay's by FuaSetPlayerPSpriteLayer, since a client skips the jump itself.
		if (( clientUpdateFlags & CLIENTUPDATE_FRAME ) &&
			( NETWORK_GetState( ) == NETSTATE_SERVER ))
		{
			SERVER_HandleWeaponStateJump ( static_cast<ULONG>( self->player - players ), jumpto, pspLayer, CallingState );
		}

		P_SetPsprite(self->player, pspLayer, jumpto);
	}
	else if (CallingState == self->state)
	{
		// [BC] If we're the server, tell clients to change the thing's state.
		if (( clientUpdateFlags & CLIENTUPDATE_FRAME ) &&
			( NETWORK_GetState( ) == NETSTATE_SERVER ))
		{
			// [BB] The server calls the state function, so must the client. Otherwise
			// things like SXF_CLIENTSIDE wouldn't work if the corresponding call is 
			// right where we jump to.
			if (( clientUpdateFlags & CLIENTUPDATE_SKIPPLAYER ) &&
				( self->player ))
			{
				SERVERCOMMANDS_SetThingFrame( self, jumpto, ULONG( self->player - players ), SVCF_SKIPTHISCLIENT );
			}
			else
				SERVERCOMMANDS_SetThingFrame( self, jumpto );

			if ( clientUpdateFlags & CLIENTUPDATE_POSITION )
				SERVERCOMMANDS_MoveThing( self, CM_X|CM_Y|CM_Z );
		}

		// [Doruk-Aksoy] A snapshot mirror's jump (a range check's) never goes to a chain that ends, where SetState would destroy it, but holds its frame there as the advance does, until the leave.
		if ( zx::netsnapshot::MirrorTakesJump( self, jumpto ))
			self->SetState (jumpto);
		else
			self->tics = -1;
	}
	else
	{
		// something went very wrong. This should never happen.
		assert(false);
	}
}

// This is just to avoid having to directly reference the internally defined
// CallingState and statecall parameters in the code below.
// [BB] Added clientUpdateFlags.
#define ACTION_JUMP(offset,clientUpdateFlags) DoJump(self, CallingState, offset, statecall, clientUpdateFlags)

// [Doruk-Aksoy] A { } block's returned state, taken as DoJump takes an action's (features/decorate-blocks).
void zx::decorateblocks::ApplyJump(AActor *self, FState *calling, FState *jumpto, StateCallData *statecall, unsigned int clientUpdateFlags)
{
	DoJump(self, calling, jumpto, statecall, ClientJumpUpdateFlags::FromInt(clientUpdateFlags));
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Jump)
{
	ACTION_PARAM_START(3);
	// [Kaori-Chani] net-snapshot's synced draw, open before the parameters so a random() in them
	// rolls by its hash; it picks the jump's parameter or 0, else -1 for the roll.
	zx::netsnapshot::JumpDrawScope draw(self, stateowner);
	ACTION_PARAM_INT(count, 0);
	ACTION_PARAM_INT(maxchance, 1);

	int jumps = draw.Pick(count, maxchance);
	// [BC] Don't jump here in client mode.
	if ( NETWORK_InClientMode() && ( jumps < 0 ))
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if ((jumps < 0) && count >= 2 && (maxchance >= 256 || pr_cajump() < maxchance))
		jumps = 2 + (count == 2? 0 : (pr_cajump() % (count - 1)));
	if (jumps >= 2)
	{
		ACTION_PARAM_STATE(jumpto, jumps);
		// [Kaori-Chani] The draw's rolls end before the jump runs the states it lands on.
		draw.Close();
		ACTION_JUMP(jumpto, CLIENTUPDATE_FRAME ); // [BC] Random state changes shouldn't be client-side.
	}
	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
}

//==========================================================================
//
// [MGOOOOOO] A_JumpIfInput: jump if a player is pressing the given input buttons.
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfInput)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(keys, 0);
	ACTION_PARAM_STATE(jump, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_INT(ptr, 3);

	ACTION_SET_RESULT(false);	// [MGOOOOOO] Jumps should never set the inventory-chain result.

	// [MGOOOOOO] The server owns the input and decides the jump; clients wait for it to be
	// replicated, exactly like A_Jump. Input-driven state changes can't be trusted client-side.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	// [MGOOOOOO] Resolve whose input to read (default: self's player).
	AActor *owner = COPY_AAPTR( self, ptr );
	if (( owner == NULL ) || ( owner->player == NULL ))
		return;

	player_t *p = owner->player;
	if ( ComputeInputMatch( p->cmd.ucmd.buttons, p->oldbuttons, keys, flags ) )
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfHealthLower)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(health, 0);
	ACTION_PARAM_STATE(jump, 1);
	// [rc4l] uzdoom@5b71ce6dc: measure any pointed-to actor, not just self.
	ACTION_PARAM_INT(ptr_selector, 2);

	// [BC] Don't jump here in client mode.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	AActor *measured = COPY_AAPTR(self, ptr_selector);

	// [BC] Clients don't know what the actor's health is.
	if (measured && measured->health < health) ACTION_JUMP(jump, CLIENTUPDATE_FRAME);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTargetOutsideMeleeRange)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	// [EP] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ))
		return;

	if (!self->CheckMeleeRange())
	{
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION );	// [EP] Since monsters don't have targets on the client end, we need to send an update.
	}
	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTargetInsideMeleeRange)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	// [EP] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ))
		return;

	if (self->CheckMeleeRange())
	{
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION );	// [EP] Since monsters don't have targets on the client end, we need to send an update.
	}
	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
}
//==========================================================================
//
// State jump function
//
//==========================================================================
// [Doruk-Aksoy] UZDoom's CheckIfCloser: the exact distance across the ground (Distance2D), not P_AproxDistance's up to 12% over; no target is never closer.
static bool IsCloser(AActor *self, AActor *target, fixed_t dist, bool noz)
{
	return target != NULL && zx::decorateuzdoom::ComputeCloserThan(FIXED2DBL(target->Vec2To(self).x), FIXED2DBL(target->Vec2To(self).y),
		FIXED2DBL(self->z), FIXED2DBL(self->z + self->height), FIXED2DBL(target->z), FIXED2DBL(target->z + target->height), FIXED2DBL(dist), noz);
}

void DoJumpIfCloser(AActor *target, DECLARE_PARAMINFO)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_FIXED(dist, 0);
	ACTION_PARAM_STATE(jump, 1);
	ACTION_PARAM_BOOL(noz, 2);	// [Doruk-Aksoy] uzdoom@62afe5f0a9: across the ground only

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (IsCloser(self, target, dist, noz))
	{
		ACTION_JUMP(jump,CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION);	// [BC] Since monsters don't have targets on the client end, we need to send an update.
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfCloser)
{
	AActor *target;

	// [BC] Don't jump here in client mode.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (!self->player)
	{
		target = self->target;
	}
	else
	{
		// Does the player aim at something that can be shot?
		FTranslatedLineTarget aimed;
		P_BulletSlope(self, &aimed, ALF_PORTALRESTRICT);
		target = aimed;
	}
	DoJumpIfCloser(target, PUSH_PARAMINFO);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTracerCloser)
{
	DoJumpIfCloser(self->tracer, PUSH_PARAMINFO);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfMasterCloser)
{
	DoJumpIfCloser(self->master, PUSH_PARAMINFO);
}

//==========================================================================
//
// State jump function
//
//==========================================================================
void DoJumpIfInventory(AActor * owner, DECLARE_PARAMINFO)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_CLASS(Type, 0);
	ACTION_PARAM_INT(ItemAmount, 1);
	ACTION_PARAM_STATE(JumpOffset, 2);
	ACTION_PARAM_INT(setowner, 3);

	// [BC] Don't jump here in client mode.
	ClientJumpUpdateFlags clientUpdateFlags = 0;
	if (( self->player ) &&
		(( CallingState == self->player->psprites[ps_weapon].state ) || ( CallingState == self->player->psprites[ps_flash].state )))
	{
	}
	else
	{
		if ( NETWORK_InClientMode() )
		{
			if ((( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ) &&
				(( self->player == NULL ) || (( self->player - players ) != consoleplayer )))
			{
				return;
			}
		}

		clientUpdateFlags |= CLIENTUPDATE_FRAME;

		// The player should know his own inventory.
		if ( self->player )
			clientUpdateFlags |= CLIENTUPDATE_SKIPPLAYER;
		else
			clientUpdateFlags |= CLIENTUPDATE_POSITION;
	}

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (!Type) return;
	COPY_AAPTR_NOT_NULL(owner, owner, setowner); //  returns if owner ends up being NULL

	if (zx::decorateuzdoom::CheckInventory(owner, Type, ItemAmount))
		ACTION_JUMP(JumpOffset, clientUpdateFlags);	// [BC] Clients don't necessarily have inventory information.
}

bool zx::decorateuzdoom::CheckInventory(AActor *owner, const PClass *type, int amount)
{
	int *token = NULL;
	if (type != NULL && zx::effects::StandInToken(owner, type, token))
		return token != NULL && zx::effects::ComputeTokenReached(*token, static_cast<AInventory *>(GetDefaultByType(type))->MaxAmount, amount);
	AInventory *item = (owner != NULL && type != NULL) ? owner->FindInventory(type) : NULL;
	return item != NULL && zx::decorateuzdoom::ComputeInventoryReached(item->Amount, item->MaxAmount, amount);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfInventory)
{
	DoJumpIfInventory(self, PUSH_PARAMINFO);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfInTargetInventory)
{
	DoJumpIfInventory(self->target, PUSH_PARAMINFO);
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfArmorType)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_NAME(Type, 0);
	ACTION_PARAM_STATE(JumpOffset, 1);
	ACTION_PARAM_INT(amount, 2);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckArmorType(self, Type, amount))
		ACTION_JUMP(JumpOffset, 0);	// [BB] Clients know the player's inventory, so this is hopefully okay.
}

bool zx::decorateuzdoom::CheckArmorType(AActor *self, FName type, int amount)
{
	ABasicArmor *armor = (ABasicArmor *)self->FindInventory(NAME_BasicArmor);
	return armor != NULL && armor->ArmorType == type && armor->Amount >= amount;
}

//==========================================================================
//
// Parameterized version of A_Explode
//
//==========================================================================

enum
{
	XF_HURTSOURCE = 1,
	XF_NOTMISSILE = 4,
};

// [Doruk-Aksoy] A_Explode's explosion, which DeHackEd's A_NailBomb and MBF21's A_RadiusDamage share as uzdoom@3c961a2aa's own functions.
static void DoExplode(AActor *self, int damage, double distance, int flags, bool alert, double fulldmgdistance, int nails, int naildamage,
	const PClass *pufftype, FName damagetype, fixed_t nailrange)
{
	// [BB] This is server side.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if (damage < 0)	// get parameters from metadata
	{
		damage = self->GetClass()->Meta.GetMetaInt (ACMETA_ExplosionDamage, 128);
		distance = self->GetClass()->Meta.GetMetaInt (ACMETA_ExplosionRadius, damage);
		flags = !self->GetClass()->Meta.GetMetaInt (ACMETA_DontHurtShooter);
		alert = false;
	}
	else
	{
		if (distance <= 0) distance = damage;
	}
	// NailBomb effect, from SMMU but not from its source code: instead it was implemented and
	// generalized from the documentation at http://www.doomworld.com/eternity/engine/codeptrs.html

	if (nails)
	{
		angle_t ang;
		for (int i = 0; i < nails; i++)
		{
			ang = i*(ANGLE_MAX/nails);
			// Comparing the results of a test wad with Eternity, it seems A_NailBomb does not aim
			P_LineAttack (self, ang, nailrange, 0,
				//P_AimLineAttack (self, ang, MISSILERANGE), 
				naildamage, NAME_Hitscan, pufftype);
		}
	}

	// [Doruk-Aksoy] The XF_ flags mapped to RADF_ ones, so XF_EXPLICITDAMAGETYPE never reads as RADF_NODAMAGE.
	if (zx::decorateuzdoom::ComputeExplodeUsesOwnDamageType(damagetype == NAME_None, flags))
		damagetype = self->DamageType;
	P_RadiusAttack (self, self->target, damage, distance, damagetype, zx::decorateuzdoom::ComputeExplodeRadiusFlags(flags), fulldmgdistance);
	if (!(flags & zx::decorateuzdoom::kXfNoSplash))
		P_CheckSplash(self, FLOAT2FIXED(distance));
	if (alert && self->target != NULL && self->target->player != NULL)
	{
		P_NoiseAlert(self->target, self);
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Explode)
{
	ACTION_PARAM_START(10);
	ACTION_PARAM_INT(damage, 0);
	ACTION_PARAM_DOUBLE(distance, 1);	// [Doruk-Aksoy] uzdoom: fractional distances
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_BOOL(alert, 3);
	ACTION_PARAM_DOUBLE(fulldmgdistance, 4);
	ACTION_PARAM_INT(nails, 5);
	ACTION_PARAM_INT(naildamage, 6);
	ACTION_PARAM_CLASS(pufftype, 7);
	ACTION_PARAM_NAME(damagetype, 8);	// [Doruk-Aksoy] uzdoom@62afe5f0a9: damagetype and nailrange
	ACTION_PARAM_FIXED(nailrange, 9);

	DoExplode(self, damage, distance, flags, alert, fulldmgdistance, nails, naildamage, pufftype, damagetype, nailrange);
}

// [Doruk-Aksoy] uzdoom@3c961a2aa: DeHackEd's A_NailBomb, an explosion with 30 nails, a function of its own so no other A_Explode is taken for it.
DEFINE_ACTION_FUNCTION(AActor, A_NailBomb)
{
	DoExplode(self, -1, -1, zx::decorateuzdoom::kXfHurtSource, false, 0, 30, 10, PClass::FindClass(NAME_BulletPuff), NAME_None, MISSILERANGE);
}

// [Doruk-Aksoy] uzdoom@3c961a2aa: MBF21's A_RadiusDamage, A_Explode with its damage and distance alone.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RadiusDamage)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(damage, 0);
	ACTION_PARAM_INT(distance, 1);
	DoExplode(self, damage, distance, zx::decorateuzdoom::kXfHurtSource, false, 0, 0, 10, PClass::FindClass(NAME_BulletPuff), NAME_None, MISSILERANGE);
}

//==========================================================================
//
// A_RadiusThrust
//
//==========================================================================

enum
{
	RTF_AFFECTSOURCE = 1,
	RTF_NOIMPACTDAMAGE = 2,
	RTF_NOTMISSILE = 4,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RadiusThrust)
{
	// [BB] This is server side.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(force, 0);
	ACTION_PARAM_DOUBLE(distance, 1);	// [Doruk-Aksoy] uzdoom: fractional distances
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_DOUBLE(fullthrustdistance, 3);
	ACTION_PARAM_NAME(species, 4);	// [Doruk-Aksoy] uzdoom: only that species is pushed

	bool sourcenothrust = false;

	if (force == 0) force = 128;
	if (distance <= 0) distance = abs(force);

	// Temporarily negate MF2_NODMGTHRUST on the shooter, since it renders this function useless.
	if (!(flags & RTF_NOTMISSILE) && self->target != NULL && self->target->flags2 & MF2_NODMGTHRUST)
	{
		sourcenothrust = true;
		self->target->flags2 &= ~MF2_NODMGTHRUST;
	}

	P_RadiusAttack (self, self->target, force, distance, self->DamageType, flags | RADF_NODAMAGE, fullthrustdistance, species);
	P_CheckSplash(self, FLOAT2FIXED(distance));

	if (sourcenothrust)
	{
		self->target->flags2 |= MF2_NODMGTHRUST;
	}
}

//==========================================================================
//
// Execute a line special / script
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CallSpecial)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_INT(special, 0);
	ACTION_PARAM_INT(arg1, 1);
	ACTION_PARAM_INT(arg2, 2);
	ACTION_PARAM_INT(arg3, 3);
	ACTION_PARAM_INT(arg4, 4);
	ACTION_PARAM_INT(arg5, 5);

	// [BC] Don't do this in client mode.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
		{
			ACTION_SET_RESULT( false );
			return;
		}
	}

	bool res = !!P_ExecuteSpecial(special, NULL, self, false, arg1, arg2, arg3, arg4, arg5);

	ACTION_SET_RESULT(res);
}

// [Doruk-Aksoy] A shooter put beside itself, past an interactive portal there, while its missile spawns or its rail fires.
static void OffsetShooter(AActor *self, fixed_t dx, fixed_t dy)
{
	fixed_t x = self->x + dx, y = self->y + dy;
	P_PortalOffset(self->x, self->y, x, y);
	self->x = x;
	self->y = y;
}

//==========================================================================
//
// The ultimate code pointer: Fully customizable missiles!
//
//==========================================================================
enum CM_Flags
{
	CMF_AIMMODE = 3,
	CMF_TRACKOWNER = 4,
	CMF_CHECKTARGETDEAD = 8,

	CMF_ABSOLUTEPITCH = 16,
	CMF_OFFSETPITCH = 32,
	CMF_SAVEPITCH = 64,

	CMF_ABSOLUTEANGLE = 128,

	// [rc4l] Selects A_CustomMissile's historic inverted pitch arithmetic. A_CustomMissile forces
	// this on; A_SpawnProjectile leaves it off and gets upstream's corrected form. See
	// features/spawnprojectile/computation/spawnprojectile_compute.h for the derivation.
	CMF_BADPITCH = 256,

	// [Kaori-Chani] A player's missile run on past its death, or not at all (missilerun.h).
	CMF_UNLAGDEATH = 512,
	CMF_NOUNLAGGED = 4096
};

// [rc4l] The compute unit mirrors these flags; keep the two definitions from drifting apart.
static_assert( CMF_ABSOLUTEPITCH == zx::ZX_CMF_ABSOLUTEPITCH, "CMF_ABSOLUTEPITCH mismatch" );
static_assert( CMF_OFFSETPITCH == zx::ZX_CMF_OFFSETPITCH, "CMF_OFFSETPITCH mismatch" );
static_assert( CMF_BADPITCH == zx::ZX_CMF_BADPITCH, "CMF_BADPITCH mismatch" );

//==========================================================================
//
// [rc4l] Shared body of A_SpawnProjectile and A_CustomMissile.
//
// The two differ only in the pitch arithmetic (CMF_BADPITCH, forced on by A_CustomMissile) and in
// A_SpawnProjectile's extra `ptr` parameter, which chooses which actor the shot aims at instead of
// always using target. Passing AAPTR_TARGET reproduces the old behaviour exactly.
//
//==========================================================================
static void ZX_SpawnProjectile( AActor *self, const PClass *ti, fixed_t SpawnHeight, fixed_t Spawnofs_XY,
								angle_t Angle, int flags, angle_t pitch, int ptr )
{
	const zx::netsnapshot::ShotOptions shot( !!( flags & CMF_NOUNLAGGED ),
		!!( flags & CMF_UNLAGDEATH ));
	int aimmode = flags & CMF_AIMMODE;

	AActor * targ;
	AActor * missile;

	// [rc4l] Which actor the missile is aimed at. A_CustomMissile passes AAPTR_TARGET, so this
	// resolves to self->target and its behaviour is unchanged.
	AActor * ref = COPY_AAPTR( self, ptr );

	// [BB] Should the actor not be spawned, taking in account client side only actors?
	if ( NETWORK_ShouldActorNotBeSpawned ( self, ti ) )
		return;

	// [Kaori-Chani] features/net-snapshot: a mirror aims at a player where it draws it, and a
	// mirror missile whose target is gone back along its velocity, as the server's at the shooter.
	ref = zx::netsnapshot::MirrorAimRef( self, ref, aimmode, ptr );

	if (ref != NULL || aimmode==2)
	{
		if (ti) 
		{
			// [MGOOOOOO] features/reverse-gravity: a half-turned caller's side offset, turn and pitch turn over with it, and its heights hang the missile under its top.
			Spawnofs_XY = zx::reversegravity::BodyAxis (self, Spawnofs_XY);
			if (!(flags & CMF_ABSOLUTEANGLE)) Angle = zx::reversegravity::BodyTurn (self, Angle);
			pitch = zx::reversegravity::BodyTurn (self, pitch);
			angle_t ang = (self->angle - ANGLE_90) >> ANGLETOFINESHIFT;
			fixed_t x = FixedMul(Spawnofs_XY, finecosine[ang]);	// [Doruk-Aksoy] uzdoom: a fractional offset
			fixed_t y = FixedMul(Spawnofs_XY, finesine[ang]);
			fixed_t z = zx::reversegravity::SpawnRise (self, SpawnHeight + self->GetBobOffset() + (self->player? self->player->crouchoffset : 0), ti) - 32*FRACUNIT;
			const fixed_t homeX = self->x, homeY = self->y;

			switch (aimmode)
			{
			case 0:
			default:
				// same adjustment as above (in all 3 directions this time) - for better aiming!
				OffsetShooter(self, x, y);
				self->z += z;
				zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: offset without relinking while the missile spawns
				missile = P_SpawnMissileXYZ(self->x, self->y, self->z + 32*FRACUNIT, self, ref, ti, false);
				self->x = homeX;
				self->y = homeY;
				self->z -= z;
				zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: back
				break;

			case 1:
				x += homeX;
				y += homeY;
				P_PortalOffset(homeX, homeY, x, y);
				missile = P_SpawnMissileXYZ(x, y, self->z + zx::reversegravity::SpawnRise (self, self->GetBobOffset() + SpawnHeight, ti), self, ref, ti, false);
				break;

			case 2:
				OffsetShooter(self, x, y);
				zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: offset without relinking while the missile spawns
				missile = P_SpawnMissileAngleZSpeed(self, self->z + zx::reversegravity::SpawnRise (self, self->GetBobOffset() + SpawnHeight, ti), ti, self->angle, 0, GetDefaultByType(ti)->Speed, self, false);
				self->x = homeX;
				self->y = homeY;
				zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: back

				flags |= CMF_ABSOLUTEPITCH;

				break;
			}

			if (missile)
			{
				// Use the actual velocity instead of the missile's Speed property
				// so that this can handle missiles with a high vertical velocity 
				// component properly.

				fixed_t missilespeed;

				if ( zx::SpawnProjectileUsesPitch( flags ) )
				{
					// [rc4l] The pitch arithmetic lives in the compute unit because A_CustomMissile
					// and A_SpawnProjectile disagree about its sign; CMF_BADPITCH picks between
					// them. Doing it here by hand is what let the inversion go unnoticed upstream
					// for years.
					angle_t velPitch = 0;
					if (CMF_OFFSETPITCH & flags)
					{
						FVector2 velocity ((double)(missile->velx),(double)( missile->vely));
						velPitch = R_PointToAngle2(0,0, (fixed_t)velocity.Length(), missile->velz);
					}
					pitch = zx::ComputeSpawnProjectilePitch( flags, pitch, velPitch );

					ang = pitch >> ANGLETOFINESHIFT;
					const zx::SpawnProjectileVelocity vel = zx::ComputeSpawnProjectileVelocity(
						flags, finesine[ang].Raw(), finecosine[ang].Raw(), missile->Speed.Raw() );
					missilespeed = fixed_t::FromRaw( vel.speedXY );
					missile->velz = fixed_t::FromRaw( vel.velZ );
				}
				else
				{
					FVector2 velocity ((double)(missile->velx),(double)( missile->vely));
					missilespeed = (fixed_t)velocity.Length();
				}

				if (CMF_SAVEPITCH & flags)
				{
					missile->pitch = fixed_t::FromSignedBits(pitch);
					// In aimmode 0 and 1 without absolutepitch or offsetpitch, the pitch parameter
					// contains the unapplied parameter. In that case, it is set as pitch without
					// otherwise affecting the spawned actor.
				}

				missile->angle = (CMF_ABSOLUTEANGLE & flags) ? Angle : missile->angle + Angle ;

				ang = missile->angle >> ANGLETOFINESHIFT;
				missile->velx = FixedMul (missilespeed, finecosine[ang]);
				missile->vely = FixedMul (missilespeed, finesine[ang]);
	
				// handle projectile shooting projectiles - track the
				// links back to a real owner
                if (self->isMissile(!!(flags & CMF_TRACKOWNER)))
                {
                	AActor * owner=self ;//->target;
                	while (owner->isMissile(!!(flags & CMF_TRACKOWNER)) && owner->target) owner=owner->target;
                	targ=owner;
                	missile->target=owner;
					// automatic handling of seeker missiles
					if (self->flags & missile->flags2 & MF2_SEEKERMISSILE)
					{
						missile->tracer=self->tracer;
					}
                }
				else if (missile->flags2&MF2_SEEKERMISSILE)
				{
					// automatic handling of seeker missiles
					missile->tracer=self->target;
				}
				// we must redo the spectral check here because the owner is set after spawning so the FriendPlayer value may be wrong
				if (missile->flags4 & MF4_SPECTRAL)
				{
					if (missile->target != NULL)
					{
						missile->SetFriendPlayer(missile->target->player);
					}
					else
					{
						missile->FriendPlayer = 0;
					}
				}

				// [BB] The client did the spawning, so this has to be a client side only actor.
				// Needs to be done regardless of whether the spawn was successful.
				if ( NETWORK_InClientMode() )
					missile->NetworkFlags |= NETFL_CLIENTSIDEONLY;
				// [BC] If we're the server, tell clients to spawn the missile.
				else if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SpawnMissile( missile );

				P_CheckMissileSpawn(missile, self->radius);
			}
		}
	}
	else if (flags & CMF_CHECKTARGETDEAD)
	{
		// Target is dead and the attack shall be aborted.
		// [rc4l] uzdoom@2be3b776d: a dead monster must not jump back to its See state -- that
		// resurrects the animation. Non-monsters are unaffected.
		if (self->Cls().SeeState != NULL && (self->health > 0 || !(self->flags3 & MF3_ISMONSTER))) self->SetState(self->Cls().SeeState);
	}
}

//==========================================================================
//
// [rc4l] A_SpawnProjectile -- upstream's corrected successor to A_CustomMissile, with the pitch
// inversion fixed and a `ptr` parameter selecting what to aim at. Mods (Eviternity II among them)
// call this by name, and DECORATE rejected the whole file without it.
//
// Signature matches uzdoom@81fd6c819fd5a6b71a946ba6e95cb67a76e4cac7, declared upstream in their
// actor script definitions (actor.zs:1320).
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnProjectile)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_CLASS(ti, 0);
	ACTION_PARAM_FIXED(SpawnHeight, 1);
	ACTION_PARAM_FIXED(Spawnofs_XY, 2);
	ACTION_PARAM_ANGLE(Angle, 3);
	ACTION_PARAM_INT(flags, 4);
	ACTION_PARAM_ANGLE(pitch, 5);
	ACTION_PARAM_INT(ptr, 6);

	// [rc4l] CMF_BADPITCH is A_CustomMissile's compatibility path and must not be reachable from
	// here, or a mod could opt back into the very bug this function exists to avoid.
	ZX_SpawnProjectile( self, ti, SpawnHeight, Spawnofs_XY, Angle, flags & ~CMF_BADPITCH, pitch, ptr );
}

//==========================================================================
//
// [rc4l] A_CustomMissile -- deprecated upstream in favour of A_SpawnProjectile, kept here because
// the entire existing mod corpus calls it. Forces CMF_BADPITCH so its aim is bit-for-bit what it
// has always been, and always aims at target (upstream's deprecated wrapper does the same).
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomMissile)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_CLASS(ti, 0);
	ACTION_PARAM_FIXED(SpawnHeight, 1);
	ACTION_PARAM_FIXED(Spawnofs_XY, 2);
	ACTION_PARAM_ANGLE(Angle, 3);
	ACTION_PARAM_INT(flags, 4);
	ACTION_PARAM_ANGLE(pitch, 5);
	// [rc4l] uzdoom@91bfe4cce: aim at any pointer, not just target. ZX_SpawnProjectile already
	// took a ptr; A_CustomMissile simply hardcoded AAPTR_TARGET, so this only exposes it.
	ACTION_PARAM_INT(ptr, 6);

	ZX_SpawnProjectile( self, ti, SpawnHeight, Spawnofs_XY, Angle, flags | CMF_BADPITCH, pitch,
						ptr );
}

//==========================================================================
//
// An even more customizable hitscan attack
//
//==========================================================================
// [Doruk-Aksoy] A bullet's missile: its type, and its spawn height and sideways offset (uzdoom@3c7e1e0528).
struct BulletMissile
{
	const PClass *type;
	fixed_t height;
	fixed_t offsetXY;
	int slope;	// [Kaori-Chani] its aim from the shooter's body, where no puff gives it one
};

//==========================================================================
//
// [Doruk-Aksoy] uzdoom@7544adfc91's AimBulletMissile: the missile turned to the puff's base and sped along that line,
// taking the puff as the pointers its flags name, a stand-in puff destroyed, and the missile then sent.
//
//==========================================================================
static void AimBulletMissile(AActor *proj, AActor *puff, const FTranslatedLineTarget &hit, angle_t shotAngle, int shotPitch, int flags, bool standIn, bool customBulletAttack)
{
	if (proj != NULL && puff != NULL)
	{
		// [MGOOOOOO] features/sticky: one stuck where it spawned stays as the stick placed it.
		if (!zx::sticky::Stuck(proj))
		{
			// [Doruk-Aksoy] features/portals: a puff past a portal is not where the missile sees it, so it keeps the shot's own aim, as in UZDoom.
			if (hit.unlinked)
			{
				proj->angle = shotAngle;
				proj->pitch = shotPitch;
			}
			else
			{
				A_Face(proj, puff, 0, 0, 0, 0, FAF_BOTTOM);
			}
			const angle_t an = proj->angle >> ANGLETOFINESHIFT;
			const angle_t pitch = (angle_t)(proj->pitch) >> ANGLETOFINESHIFT;
			const fixed_t flat = FixedMul(proj->Speed, finecosine[pitch]);
			proj->velx = FixedMul(flat, finecosine[an]);
			proj->vely = FixedMul(flat, finesine[an]);
			proj->velz = -FixedMul(proj->Speed, finesine[pitch]);
		}
		const int pointers = ComputeBulletMissilePointers(flags, customBulletAttack, standIn);
		if (pointers & kBulletMissileTarget) proj->target = puff;
		if (pointers & kBulletMissileMaster) proj->master = puff;
		if (pointers & kBulletMissileTracer) proj->tracer = puff;
	}
	if (puff != NULL && standIn)
		puff->Destroy();
	zx::netreplication::SendSpawnedMissile(proj);
}

//==========================================================================
//
// [Doruk-Aksoy] A_CustomBulletAttack's missile for one bullet (uzdoom@3c7e1e0528): spawned beside the shooter at
// SpawnHeight, turned to the bullet's puff or to a stand-in puff where the bullet would have landed.
//
//==========================================================================
static void FireCustomBulletMissile(AActor *self, const PClass *missile, fixed_t height, fixed_t offsetXY, AActor *puff, FTranslatedLineTarget &hit,
	angle_t pangle, int slope, int aimSlope, fixed_t range, const PClass *pufftype, int flags, int laflags)
{
	const angle_t side = (pangle - ANGLE_90) >> ANGLETOFINESHIFT;
	const fixed_t homeX = self->x, homeY = self->y;
	// [MGOOOOOO] features/reverse-gravity: a half-turned shooter's side offset turns over with it, and its height hangs the missile under its top.
	offsetXY = zx::reversegravity::BodyAxis (self, offsetXY);
	// [Doruk-Aksoy] The shooter stands at the offset only while the missile spawns, as UZDoom's SetXYZ does.
	OffsetShooter(self, FixedMul(offsetXY, finecosine[side]), FixedMul(offsetXY, finesine[side]));
	AActor *proj = P_SpawnMissileAngleZSpeed(self, self->z + zx::reversegravity::SpawnRise (self, self->GetBobOffset() + height, missile), missile, self->angle, 0,
		GetDefaultByType(missile)->Speed, self, false, false);
	self->x = homeX;
	self->y = homeY;
	if (proj == NULL)
		return;
	const bool standIn = (puff == NULL);
	if (standIn)
		puff = P_LineAttack(self, pangle, range, slope, 0, NAME_Hitscan, pufftype, laflags | LAF_NOINTERACT, &hit);
	if (puff == NULL)
	{
		zx::netreplication::SendSpawnedMissile(proj);
		return;
	}
	AimBulletMissile(proj, puff, hit, pangle, aimSlope, flags, standIn, true);
}

enum CBA_Flags
{
	CBAF_AIMFACING = 1,
	CBAF_NORANDOM = 2,
	CBAF_EXPLICITANGLE = 4,
	CBAF_NOPITCH = 8,
	CBAF_NORANDOMPUFFZ = 16,
};

// [MGOOOOOO] One bullet's turn and pitch off its aim, as given or spread at random, which turn over with a half-turned shooter (features/reverse-gravity).
static void SpreadBullet(const AActor *self, bool explicitAngle, angle_t spreadXY, angle_t spreadZ, int &angle, int &slope)
{
	angle_t turn, tilt;
	if (explicitAngle)
	{
		turn = spreadXY;
		tilt = spreadZ;
	}
	else
	{
		turn = pr_cwbullet.Random2() * (spreadXY / 255);
		tilt = pr_cwbullet.Random2() * (spreadZ / 255);
	}
	angle += zx::reversegravity::BodyTurn (self, turn);
	slope += zx::reversegravity::BodyTurn (self, tilt);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomBulletAttack)
{
	ACTION_PARAM_START(11);
	ACTION_PARAM_ANGLE(Spread_XY, 0);
	ACTION_PARAM_ANGLE(Spread_Z, 1);
	ACTION_PARAM_INT(NumBullets, 2);
	ACTION_PARAM_INT(DamagePerBullet, 3);
	ACTION_PARAM_CLASS(pufftype, 4);
	ACTION_PARAM_FIXED(Range, 5);
	ACTION_PARAM_INT(Flags, 6);
	// [rc4l] uzdoom@91bfe4cce: aim at any pointer, not just target.
	ACTION_PARAM_INT(ptr, 7);
	// [Doruk-Aksoy] uzdoom@3c7e1e0528: a missile fired at each bullet's puff.
	ACTION_PARAM_CLASS(Missile, 8);
	ACTION_PARAM_FIXED(SpawnHeight, 9);
	ACTION_PARAM_FIXED(SpawnOfsXY, 10);

	AActor *ref = COPY_AAPTR(self, ptr);

	if(Range==0) Range=MISSILERANGE;

	int i;
	int bangle;
	int bslope = 0;
	int laflags = (Flags & CBAF_NORANDOMPUFFZ)? LAF_NORANDOMPUFFZ : 0;

	if (ref != NULL || (Flags & CBAF_AIMFACING))
	{
		// [rc4l] uzdoom@d7d022144: face the chosen pointer directly through A_Face, rather than
		// going via A_FaceTarget which can only ever look at target.
		if (!(Flags & CBAF_AIMFACING)) A_Face(self, ref);
		bangle = self->angle;

		if (!pufftype) pufftype = PClass::FindClass(NAME_BulletPuff);

		if (!(Flags & CBAF_NOPITCH)) bslope = (int)(P_AimLineAttack (self, bangle, MISSILERANGE));

		S_Sound (self, CHAN_WEAPON, self->Ext().AttackSound, 1, ATTN_NORM, true );	// [BB] Inform the clients.
		for (i=0 ; i<NumBullets ; i++)
		{
			int angle = bangle;
			int slope = bslope;
			SpreadBullet(self, (Flags & CBAF_EXPLICITANGLE) != 0, Spread_XY, Spread_Z, angle, slope);

			int damage = DamagePerBullet;

			if (!(Flags & CBAF_NORANDOM))
				damage *= ((pr_cabullet()%3)+1);

			FTranslatedLineTarget hit;
			AActor *puff = P_LineAttack(self, angle, Range, slope, damage, NAME_Hitscan, pufftype, laflags, &hit);
			if (Missile != NULL && !zx::net::InClientMode())
				FireCustomBulletMissile(self, Missile, SpawnHeight, SpawnOfsXY, puff, hit, angle, slope, bslope, Range, pufftype, Flags, laflags);
		}
    }
}

//==========================================================================
//
// A fully customizable melee attack
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomMeleeAttack)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(damage, 0);
	ACTION_PARAM_SOUND(MeleeSound, 1);
	ACTION_PARAM_SOUND(MissSound, 2);
	ACTION_PARAM_NAME(DamageType, 3);
	ACTION_PARAM_BOOL(bleed, 4);

	// [BB] This is handled by the server.
	if ( NETWORK_InClientMode() && ( ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ) )
		return;

	if (DamageType==NAME_None) DamageType = NAME_Melee;	// Melee is the default type

	if (!self->target)
		return;
				
	A_FaceTarget (self);
	if (self->CheckMeleeRange ())
	{
		if (MeleeSound) S_Sound (self, CHAN_WEAPON, MeleeSound, 1, ATTN_NORM, true );	// [BB] Inform the clients.
		int newdam = P_DamageMobj (self->target, self, self, damage, DamageType);
		if (bleed) P_TraceBleed (newdam > 0 ? newdam : damage, self->target, self);
	}
	else
	{
		if (MissSound) S_Sound (self, CHAN_WEAPON, MissSound, 1, ATTN_NORM, true );	// [BB] Inform the clients.
	}
}

//==========================================================================
//
// A fully customizable combo attack
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomComboAttack)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_CLASS(ti, 0);
	ACTION_PARAM_FIXED(SpawnHeight, 1);
	ACTION_PARAM_INT(damage, 2);
	ACTION_PARAM_SOUND(MeleeSound, 3);
	ACTION_PARAM_NAME(DamageType, 4);
	ACTION_PARAM_BOOL(bleed, 5);

	if (!self->target)
		return;
				
	A_FaceTarget (self);

	// [BB] This is handled server-side.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if (self->CheckMeleeRange ())
	{
		if (DamageType==NAME_None) DamageType = NAME_Melee;	// Melee is the default type
		if (MeleeSound) S_Sound (self, CHAN_WEAPON, MeleeSound, 1, ATTN_NORM, true );	// [BB] Inform the clients.
		int newdam = P_DamageMobj (self->target, self, self, damage, DamageType);
		if (bleed) P_TraceBleed (newdam > 0 ? newdam : damage, self->target, self);
	}
	else if (ti) 
	{
		SpawnAttackMissile (self, ti, SpawnHeight);
	}
}

//==========================================================================
//
// State jump function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfNoAmmo)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (!ACTION_CALL_FROM_WEAPON()) return;

	if (!self->player->ReadyWeapon->CheckAmmo(self->player->ReadyWeapon->bAltFire, false, true))
	{
		ACTION_JUMP(jump, 0);	// [BC] Clients have ammo information.
	}

}


//==========================================================================
//
// An even more customizable hitscan attack
//
//==========================================================================
enum FB_Flags
{
	FBF_USEAMMO = 1,
	FBF_NORANDOM = 2,
	FBF_EXPLICITANGLE = 4,
	FBF_NOPITCH = 8,
	FBF_NOFLASH = 16,
	FBF_NORANDOMPUFFZ = 32,
};

//==========================================================================
//
// [Doruk-Aksoy] A_FireBullets' missile for one bullet, on the server: fired along the shooter's aim and turned to the
// bullet's puff, or to a stand-in puff where the bullet would have landed (uzdoom@376c9b0306).
//
//==========================================================================
static void FireBulletMissile(AActor *self, const BulletMissile &missile, AActor *puff, FTranslatedLineTarget &hit, int bangle,
	fixed_t range,
	const PClass *pufftype, int flags, int laflags)
{
	if (missile.type == NULL || zx::net::InClientMode())
		return;
	const angle_t side = (self->angle - ANGLE_90) >> ANGLETOFINESHIFT;
	const fixed_t offsetXY = zx::reversegravity::BodyAxis (self, missile.offsetXY);	// [MGOOOOOO] turned over with a half-turned shooter
	AActor *proj = P_SpawnPlayerMissile(self, FixedMul(offsetXY, finecosine[side]), FixedMul(offsetXY, finesine[side]),
		missile.height, missile.type, bangle, NULL, NULL, false, true, false);
	if (proj == NULL)
		return;
	const bool standIn = (puff == NULL);
	if (standIn)
		puff = P_LineAttack(self, bangle, range, missile.slope, 0, NAME_Hitscan, pufftype,
			laflags | LAF_NOINTERACT, &hit);
	AimBulletMissile(proj, puff, hit, bangle, missile.slope, flags, standIn, false);
}

// [BB] This functions is needed to keep code duplication at a minimum while applying the spread power.
void A_FireBulletsHelper ( AActor *self,
						   int NumberOfBullets,
						   const int DamagePerBullet,
						   const player_t * player,
						   const int bangle,
						   const int bslope,
						   const fixed_t Range,
						   const PClass * PuffType,
						   const angle_t Spread_XY,
						   const angle_t Spread_Z,
						   const int Flags,
						   const int laflags,
						   const BulletMissile &missile )
{
	if ((NumberOfBullets==1 && !player->refire) || NumberOfBullets==0)
	{
		int damage = DamagePerBullet;

		if (!(Flags & FBF_NORANDOM))
			damage *= ((pr_cwbullet()%3)+1);

		FTranslatedLineTarget hit;
		AActor *puff = P_LineAttack(self, bangle, Range, bslope, damage, NAME_Hitscan, PuffType, laflags, &hit);
		FireBulletMissile(self, missile, puff, hit, bangle, Range, PuffType, Flags, laflags);
	}
	else 
	{
		if (NumberOfBullets == -1) NumberOfBullets = 1;
		for (int i=0 ; i<NumberOfBullets ; i++)
		{
			int angle = bangle;
			int slope = bslope;
			SpreadBullet(self, (Flags & FBF_EXPLICITANGLE) != 0, Spread_XY, Spread_Z, angle, slope);
			int damage = DamagePerBullet;

			if (!(Flags & FBF_NORANDOM))
				damage *= ((pr_cwbullet()%3)+1);

			FTranslatedLineTarget hit;
			AActor *puff = P_LineAttack(self, angle, Range, slope, damage, NAME_Hitscan, PuffType, laflags, &hit);
			// [Doruk-Aksoy] Each missile leaves along the shooter's own aim, as UZDoom's do.
			FireBulletMissile(self, missile, puff, hit, bangle, Range, PuffType, Flags, laflags);
		}
	}
}
// [BB] This function should be called by all bullet firing weapons to reduce code duplication.
// [Doruk-Aksoy] uzdoom@3c7e1e0528: Missile, SpawnHeight and SpawnOfsXY fire a missile at each bullet's puff.
void A_CustomFireBullets( AActor *self,
						  angle_t Spread_XY,
						  angle_t Spread_Z,
						  int NumberOfBullets,
						  int DamagePerBullet,
						  const PClass * PuffType,
						  const char *AttackSound = NULL,
						  int Flags = 1,
						  fixed_t Range = 0,
						  const bool pPlayAttacking = true,
						  const PClass *Missile = NULL,
						  fixed_t SpawnHeight = 32 * FRACUNIT,
						  fixed_t SpawnOfsXY = 0 ){
  	if ( self->player == NULL)
		return;

	if (!self->player) return;

	player_t * player=self->player;
	AWeapon * weapon=player->ReadyWeapon;

	//int i;
	int bangle;
	int bslope = 0;
	int laflags = (Flags & FBF_NORANDOMPUFFZ)? LAF_NORANDOMPUFFZ : 0;
	BulletMissile missile = { Missile, SpawnHeight, SpawnOfsXY, 0 };

	if ((Flags & FBF_USEAMMO) && weapon)
	{
		if (!weapon->DepleteAmmo(weapon->bAltFire, true)) return;	// out of ammo
	}
	
	if (Range == 0) Range = PLAYERMISSILERANGE;

	// [BB] Allow to disable the execution of PlayAttacking2.
	if ( pPlayAttacking && !(Flags & FBF_NOFLASH))
	{
		// [BC] If we're the server, tell clients to update this player's state.
		if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( player ))
			SERVERCOMMANDS_SetPlayerState( ULONG( player - players ), STATE_PLAYER_ATTACK2, ULONG( player - players ), SVCF_SKIPTHISCLIENT );

		// [BB] Clients only do this for "their" player.
		if ( NETWORK_IsConsolePlayerOrNotInClientMode( player ) )
			static_cast<APlayerPawn *>(self)->PlayAttacking2 ();
	}

	if (!(Flags & FBF_NOPITCH)) bslope = P_BulletSlope(self);
	if (Missile != NULL && !(Flags & FBF_NOPITCH))
		missile.slope = P_BulletSlope(self, NULL, ALF_MISSILEAIM);
	bangle = self->angle;

	if (!PuffType) PuffType = PClass::FindClass(NAME_BulletPuff);

	// [BC] If we're the server, tell clients that a weapon is being fired.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		if ( player )
			SERVERCOMMANDS_WeaponSound( ULONG( player - players ), AttackSound ? AttackSound : S_GetName( weapon->Ext().AttackSound ), ULONG( player - players ), SVCF_SKIPTHISCLIENT );
		else
			SERVERCOMMANDS_SoundActor( self, CHAN_WEAPON, AttackSound ? AttackSound : S_GetName( weapon->Ext().AttackSound ), 1, ATTN_NORM, player ? ULONG( player - players ) : MAXPLAYERS, SVCF_SKIPTHISCLIENT );
	}

	// [BB] Client's should only play weapon sounds, if they are looking through the eyes of the player
	// firing the sound. Otherwise the sound is played because of the SERVERCOMMANDS_WeaponSound command.
	// We always have to play our own sounds though.
	if ( (weapon != NULL) && NETWORK_IsConsolePlayerOrSpiedByConsolePlayerOrNotInClientMode ( player ) )
	{
		if ( AttackSound )
			S_Sound (self, CHAN_WEAPON, AttackSound, 1, ATTN_NORM);
		else
			S_Sound (self, CHAN_WEAPON, weapon->Ext().AttackSound, 1, ATTN_NORM);
	}

	// [BC] Weapons are handled by the server.
	// [BB] To make hitscan decals kinda work online, we may not stop here yet.
	// [CK] This also includes predicted puffs and blood decals.
	if ( NETWORK_InClientMode()
		&& cl_hitscandecalhack == false
		&& CLIENT_ShouldPredictPuffs( ) == false )
	{
		return;
	}

	A_FireBulletsHelper ( self, NumberOfBullets, DamagePerBullet, player, bangle, bslope, Range, PuffType, Spread_XY, Spread_Z, Flags, laflags, missile );

	if ( self->player->cheats2 & CF2_SPREAD )
	{
		A_FireBulletsHelper ( self, NumberOfBullets, DamagePerBullet, player, bangle + ( ANGLE_45 / 3 ), bslope, Range, PuffType, Spread_XY, Spread_Z, Flags, laflags, missile );
		A_FireBulletsHelper ( self, NumberOfBullets, DamagePerBullet, player, bangle - ( ANGLE_45 / 3 ), bslope, Range, PuffType, Spread_XY, Spread_Z, Flags, laflags, missile );
	}

	// [BB] Even with the online hitscan decal hack (and clientside puffs), a client has to stop here.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	// [BB] If the player hit a player with his attack, potentially give him a medal.
	PLAYER_CheckStruckPlayer( self );

	// [BB] Tell all the bots that a weapon was fired.
	// This is more or less a hack, so that the bots are notified when the
	// decorate versions of the Doom weapons are fired.
	const char* pzsWeaponName = weapon->GetClass( )->TypeName.GetChars( );
	if ( stricmp( pzsWeaponName, "Pistol" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDPISTOL, BOTEVENT_ENEMY_FIREDPISTOL, BOTEVENT_PLAYER_FIREDPISTOL );
	}
	else if ( stricmp( pzsWeaponName, "Shotgun" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDSHOTGUN, BOTEVENT_ENEMY_FIREDSHOTGUN, BOTEVENT_PLAYER_FIREDSHOTGUN );
	}
	else if ( stricmp( pzsWeaponName, "Chaingun" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDCHAINGUN, BOTEVENT_ENEMY_FIREDCHAINGUN, BOTEVENT_PLAYER_FIREDCHAINGUN );
	}
	else if ( stricmp( pzsWeaponName, "SuperShotgun" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDSSG, BOTEVENT_ENEMY_FIREDSSG, BOTEVENT_PLAYER_FIREDSSG );
	}
	else if ( stricmp( pzsWeaponName, "Minigun" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDMINIGUN, BOTEVENT_ENEMY_FIREDMINIGUN, BOTEVENT_PLAYER_FIREDMINIGUN );
	}
	else if ( stricmp( pzsWeaponName, "BFG10k" ) == 0 )
	{
		BOTS_PostWeaponFiredEvent( ULONG( player - players ), BOTEVENT_FIREDBFG10K, BOTEVENT_ENEMY_FIREDBFG10K, BOTEVENT_PLAYER_FIREDBFG10K );
	}

}


DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FireBullets)
{
	ACTION_PARAM_START(10);
	ACTION_PARAM_ANGLE(Spread_XY, 0);
	ACTION_PARAM_ANGLE(Spread_Z, 1);
	ACTION_PARAM_INT(NumberOfBullets, 2);
	ACTION_PARAM_INT(DamagePerBullet, 3);
	ACTION_PARAM_CLASS(PuffType, 4);
	ACTION_PARAM_INT(Flags, 5);
	ACTION_PARAM_FIXED(Range, 6);
	// [Doruk-Aksoy] uzdoom@3c7e1e0528: a missile fired at each bullet's puff.
	ACTION_PARAM_CLASS(Missile, 7);
	ACTION_PARAM_FIXED(SpawnHeight, 8);
	ACTION_PARAM_FIXED(SpawnOfsXY, 9);

	if (!self->player) return;

	A_CustomFireBullets( self, Spread_XY, Spread_Z, NumberOfBullets, DamagePerBullet, PuffType, NULL, Flags, Range, true, Missile, SpawnHeight, SpawnOfsXY);
}


//==========================================================================
//
// A_FireProjectile
//
//==========================================================================
// [BB] This functions is needed to keep code duplication at a minimum while applying the spread power.
void A_FireCustomMissileHelper ( AActor * self,
								 const fixed_t x,
								 const fixed_t y,
								 const fixed_t z,
								 const fixed_t shootangle,
								 const PClass * ti,
								 const angle_t Angle,
								 const INTBOOL AimAtAngle,
								 FTranslatedLineTarget &linetarget,
								 const INTBOOL NoAutoAim,			// [rc4l] A_FireProjectile FPF_NOAUTOAIM
								 const INTBOOL TransferTranslation )	// [rc4l] A_FireProjectile FPF_TRANSFERTRANSLATION
{
	// [BB] Don't tell the clients to spawn the missile yet. This is done later
	// after we are done manipulating angle and velocity.
	// [rc4l] NoAutoAim maps to P_SpawnPlayerMissile's nofreeaim (arg 9): the shot keeps the exact
	// pitch instead of vertically autoaiming at a target.
	AActor * misl=P_SpawnPlayerMissile (self, x, y, z, ti,(angle_t)( shootangle), &linetarget,	NULL, NoAutoAim ? true : false, true, false);
	// automatic handling of seeker missiles
	if (misl)
	{
		if (linetarget.Seekable() && misl->flags2&MF2_SEEKERMISSILE) misl->tracer=linetarget;
		if (!AimAtAngle && !zx::sticky::Stuck (misl))	// [MGOOOOOO] features/sticky: one stuck where it spawned stays as the stick placed it
		{
			// This original implementation is to aim straight ahead and then offset
			// the angle from the resulting direction.
			FVector3 velocity((double)(misl->velx),(double)( misl->vely), 0);
			fixed_t missilespeed = (fixed_t)velocity.Length();
			misl->angle += Angle;
			angle_t an = misl->angle >> ANGLETOFINESHIFT;
			misl->velx = FixedMul (missilespeed, finecosine[an]);
			misl->vely = FixedMul (missilespeed, finesine[an]);
		}
		if (misl->flags4&MF4_SPECTRAL) misl->health=-1;

		// [rc4l] FPF_TRANSFERTRANSLATION: the projectile inherits the shooter's translation.
		if (TransferTranslation)
			misl->Translation = self->Translation;

		// [BC] If we're the server, tell clients to spawn this missile.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_SpawnMissileExact( misl );
			// [rc4l] Replicate the transferred translation after the actor exists on clients.
			if (TransferTranslation)
				SERVERCOMMANDS_SetThingTranslation( misl );
		}
	}
}

// [rc4l] Flags for A_FireProjectile, matching uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514
// (constants.zs). All three are honoured: FPF_AIMATANGLE offsets the aim by `angle`, FPF_NOAUTOAIM
// maps to P_SpawnPlayerMissile's nofreeaim, and FPF_TRANSFERTRANSLATION copies the shooter's
// translation onto the projectile (replicated in multiplayer).
enum
{
	FPF_AIMATANGLE			= 1,
	FPF_TRANSFERTRANSLATION	= 2,
	FPF_NOAUTOAIM			= 4,
	// [Kaori-Chani] As CMF_NOUNLAGGED and CMF_UNLAGDEATH.
	FPF_NOUNLAGGED			= 8,
	FPF_UNLAGDEATH			= 16,
};

//==========================================================================
//
// [rc4l] ZX_FireProjectile -- shared body of A_FireProjectile and its deprecated predecessor
// A_FireCustomMissile. Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514
// (stateprovider.zs A_FireProjectile), where A_FireCustomMissile is a thin
// wrapper that calls A_FireProjectile with a negated pitch. PitchAdjust is added to the player's
// pitch; A_FireCustomMissile passes the negated form so its aim stays bit-for-bit what it has
// always been.
//
//==========================================================================
static void ZX_FireProjectile( AActor *self, const PClass *ti, const angle_t Angle, const INTBOOL UseAmmo,
							   const fixed_t SpawnOfs_XY, const fixed_t SpawnHeight, const INTBOOL AimAtAngle,
							   const fixed_t PitchAdjust, const INTBOOL NoAutoAim = false,
							   const INTBOOL TransferTranslation = false,
							   const bool CalledFromWeapon = true,
							   const bool CalledFromInventory = false )
{
	if (!self->player) return;

	player_t *player=self->player;
	AWeapon * weapon=player->ReadyWeapon;
	FTranslatedLineTarget linetarget;

	// [rc4l] uzdoom@bc206f21a -- only use ammo when called from a weapon, not when an actor
	// state or an inventory item calls this. ACTION_CALL_FROM_WEAPON() reads CallingState and
	// statecall, which are only in scope inside DEFINE_ACTION_FUNCTION, so the callers evaluate
	// it and pass the answer in. Upstream's modern A_FireProjectile gates the same way, on
	// stateinfo.mStateType == STATE_Psprite.
	// [MGOOOOOO] An inventory item's chain spends it again, as on Zandronum, where MM8BDM's classes fire their weapons' shots from CustomInventory items.
	if (zx::fireprojectile::ComputeFireProjectileUsesAmmo(UseAmmo, weapon != NULL, CalledFromWeapon, CalledFromInventory))
	{
		if (!weapon->DepleteAmmo(weapon->bAltFire, true)) return;	// out of ammo
	}

	// [BB] Should the actor not be spawned, taking in account client side only actors?
	if ( NETWORK_ShouldActorNotBeSpawned ( self, ti ) )
		return;

	if (ti)
	{
		// [MGOOOOOO] features/reverse-gravity: a half-turned shooter's side offset, turn and pitch turn over with it (P_SpawnPlayerMissile hangs its height).
		const fixed_t sideOfs = zx::reversegravity::BodyAxis (self, SpawnOfs_XY);
		const angle_t turn = zx::reversegravity::BodyTurn (self, Angle);
		angle_t ang = (self->angle - ANGLE_90) >> ANGLETOFINESHIFT;
		fixed_t x = FixedMul(sideOfs, finecosine[ang]);	// [Doruk-Aksoy] uzdoom: a fractional offset
		fixed_t y = FixedMul(sideOfs, finesine[ang]);
		fixed_t z = SpawnHeight;
		fixed_t shootangle = fixed_t::FromUnsignedBits(self->angle);

		if (AimAtAngle) shootangle+=fixed_t::FromUnsignedBits(turn);

		// Temporarily adjusts the pitch
		fixed_t SavedPlayerPitch = self->pitch;
		self->pitch += zx::reversegravity::BodyAxis (self, PitchAdjust);

		A_FireCustomMissileHelper( self, x, y, z, shootangle, ti, turn , AimAtAngle, linetarget, NoAutoAim, TransferTranslation );

		if (NULL != self->player )
		{
			if ( self->player->cheats2 & CF2_SPREAD )
			{
				A_FireCustomMissileHelper( self, x, y, z, shootangle + ( ANGLE_45 / 3 ), ti, turn, AimAtAngle, linetarget, NoAutoAim, TransferTranslation );
				A_FireCustomMissileHelper( self, x, y, z, shootangle - ( ANGLE_45 / 3 ), ti, turn, AimAtAngle, linetarget, NoAutoAim, TransferTranslation );
			}
		}

		self->pitch = SavedPlayerPitch;
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FireCustomMissile)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_CLASS(ti, 0);
	ACTION_PARAM_ANGLE(Angle, 1);
	ACTION_PARAM_BOOL(UseAmmo, 2);
	ACTION_PARAM_FIXED(SpawnOfs_XY, 3);
	ACTION_PARAM_FIXED(SpawnHeight, 4);
	// [rc4l] uzdoom@e56e525d0: this parameter is an FPF_ flag word, not a bool. It was a bool
	// originally, and reading it as one means a mod passing FPF_TRANSFERTRANSLATION (2) silently
	// gets AimAtAngle instead. Upstream widened it here and it is still an int at their HEAD --
	// compatibility.zs declares the deprecated wrapper as `int flags = 0` -- so this is their end
	// state, not an intermediate one. uzdoom@7d7f146ce's follow-up (apply the translation only to a
	// missile that actually spawned) is already handled inside ZX_FireProjectile.
	ACTION_PARAM_INT(Flags, 5);
	ACTION_PARAM_ANGLE(pitch, 6);

	// [rc4l] Deprecated upstream in favour of A_FireProjectile, kept because the existing mod corpus
	// calls it. Negates pitch to match upstream's deprecated wrapper (A_FireProjectile(..., -pitch)).
	const zx::netsnapshot::ShotOptions shot( !!( Flags & FPF_NOUNLAGGED ),
		!!( Flags & FPF_UNLAGDEATH ));
	ZX_FireProjectile( self, ti, Angle, UseAmmo, SpawnOfs_XY, SpawnHeight,
					   Flags & FPF_AIMATANGLE, -fixed_t::FromSignedBits(pitch),
					   Flags & FPF_NOAUTOAIM, Flags & FPF_TRANSFERTRANSLATION,
					   ACTION_CALL_FROM_WEAPON(), ACTION_CALL_FROM_INVENTORY() );
}

//==========================================================================
//
// [rc4l] A_FireProjectile -- upstream's successor to A_FireCustomMissile. Mods (Eviternity II among
// them) call it by name from DECORATE, and the whole file was rejected without it. `flags` carries
// FPF_AIMATANGLE; the pitch sign is upstream's (added, not subtracted -- the opposite of the
// deprecated wrapper).
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FireProjectile)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_CLASS(ti, 0);
	ACTION_PARAM_ANGLE(Angle, 1);
	ACTION_PARAM_BOOL(UseAmmo, 2);
	ACTION_PARAM_FIXED(SpawnOfs_XY, 3);
	ACTION_PARAM_FIXED(SpawnHeight, 4);
	ACTION_PARAM_INT(flags, 5);
	ACTION_PARAM_ANGLE(pitch, 6);

	const zx::netsnapshot::ShotOptions shot( !!( flags & FPF_NOUNLAGGED ),
		!!( flags & FPF_UNLAGDEATH ));
	ZX_FireProjectile( self, ti, Angle, UseAmmo, SpawnOfs_XY, SpawnHeight,
					   flags & FPF_AIMATANGLE, fixed_t::FromSignedBits(pitch),
					   flags & FPF_NOAUTOAIM, flags & FPF_TRANSFERTRANSLATION,
					   ACTION_CALL_FROM_WEAPON(), ACTION_CALL_FROM_INVENTORY() );
}


//==========================================================================
//
// A_CustomPunch
//
// Berserk is not handled here. That can be done with A_CheckIfInventory
//
//==========================================================================

enum
{
	CPF_USEAMMO = 1,
	CPF_DAGGER = 2,
	CPF_PULLIN = 4,
	CPF_NORANDOMPUFFZ = 8,
	CPF_NOTURN = 16,	// [rc4l] uzdoom@fd354dbe9
	CPF_STEALARMOR = 32,	// [Doruk-Aksoy] uzdoom@a150e0686c
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomPunch)
{
	ACTION_PARAM_START(10);
	ACTION_PARAM_INT(Damage, 0);
	ACTION_PARAM_BOOL(norandom, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_CLASS(PuffType, 3);
	ACTION_PARAM_FIXED(Range, 4);
	ACTION_PARAM_FIXED(LifeSteal, 5);
	ACTION_PARAM_INT(lifestealmax, 6);	// [Doruk-Aksoy] uzdoom@a150e0686c
	ACTION_PARAM_CLASS(armorbonustype, 7);
	ACTION_PARAM_SOUND(MeleeSound, 8);	// [Doruk-Aksoy] uzdoom@8594bfaa8b
	ACTION_PARAM_SOUND(MissSound, 9);

	if (!self->player) return;

	player_t *player=self->player;
	AWeapon * weapon=player->ReadyWeapon;


	angle_t 	angle;
	int 		pitch;
	FTranslatedLineTarget linetarget;
	int			actualdamage;

	// [BC] Weapons are handled by the server.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (!norandom) Damage *= (pr_cwpunch()%8+1);

	angle = self->angle + (pr_cwpunch.Random2() << 18);
	if (Range == 0) Range = MELEERANGE;
	pitch = (int)(P_AimLineAttack (self, angle, Range, &linetarget));

	// only use ammo when actually hitting something!
	if ((flags & CPF_USEAMMO) && linetarget && weapon)
	{
		if (!weapon->DepleteAmmo(weapon->bAltFire, true)) return;	// out of ammo

		if ( (NETWORK_GetState( ) == NETSTATE_SERVER) && ( weapon->Owner ) && ( weapon->Owner->player ) )
		{
			// [BB] If we're the server, tell the client that he lost ammo.
			if ( weapon->Ammo1 )
				SERVERCOMMANDS_TakeInventory( weapon->Owner->player - players, weapon->AmmoType1, weapon->Ammo1->Amount );
			if ( weapon->Ammo2 )
				SERVERCOMMANDS_TakeInventory( weapon->Owner->player - players, weapon->AmmoType2, weapon->Ammo2->Amount );
		}
	}

	if (!PuffType) PuffType = PClass::FindClass(NAME_BulletPuff);
	int puffFlags = LAF_ISMELEEATTACK | ((flags & CPF_NORANDOMPUFFZ) ? LAF_NORANDOMPUFFZ : 0);

	P_LineAttack (self, angle, Range, pitch, Damage, NAME_Melee, PuffType, puffFlags, &linetarget, &actualdamage);

	// [Doruk-Aksoy] uzdoom@8594bfaa8b: a miss plays MissSound, a hit MeleeSound over the weapon's AttackSound.
	switch (ComputePunchSound(linetarget != NULL, weapon != NULL, MeleeSound != 0, MissSound != 0))
	{
	case kPunchSoundMiss:	S_Sound (self, CHAN_WEAPON, MissSound, 1, ATTN_NORM, true );	break;
	case kPunchSoundMelee:	S_Sound (self, CHAN_WEAPON, MeleeSound, 1, ATTN_NORM, true );	break;
	case kPunchSoundAttack:	S_Sound (self, CHAN_WEAPON, weapon->Ext().AttackSound, 1, ATTN_NORM, true );	break;	// [BC] Inform the clients.
	default:	break;
	}

	// turn to face target
	if (linetarget)
	{

		// [EP] Is the actor's health changed by the life steal?
		const int prevhealth = self->health;

		// [Doruk-Aksoy] uzdoom@a150e0686c: CPF_STEALARMOR drains into armour, and lifestealmax caps either.
		if (LifeSteal && !(linetarget->flags5 & MF5_DONTDRAIN))
			P_StealLife (self, (int)((actualdamage * LifeSteal) >> FRACBITS), lifestealmax, !!(flags & CPF_STEALARMOR), armorbonustype);

		// [rc4l] uzdoom@fd354dbe9: CPF_NOTURN keeps the attacker's facing.
		if (!(flags & CPF_NOTURN))
		{
			self->angle = linetarget.AngleFrom(self);
		}

		if (flags & CPF_PULLIN) self->flags |= MF_JUSTATTACKED;
		if (flags & CPF_DAGGER) P_DaggerAlert (self, linetarget);
		// [BC] Inform the clients about the correct angle and the updated health.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_SetThingAngleExact( self );
			if ( self->player && prevhealth != self->health )
				SERVERCOMMANDS_SetPlayerHealth( self->player - players );
		}
	}
}


//==========================================================================
//
// customizable railgun attack function
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RailAttack)
{
	ACTION_PARAM_START(18);
	ACTION_PARAM_INT(Damage, 0);
	ACTION_PARAM_INT(Spawnofs_XY, 1);
	ACTION_PARAM_BOOL(UseAmmo, 2);
	ACTION_PARAM_COLOR(Color1, 3);
	ACTION_PARAM_COLOR(Color2, 4);
	ACTION_PARAM_INT(Flags, 5);
	ACTION_PARAM_FLOAT(MaxDiff, 6);
	ACTION_PARAM_CLASS(PuffType, 7);
	ACTION_PARAM_ANGLE(Spread_XY, 8);
	ACTION_PARAM_ANGLE(Spread_Z, 9);
	ACTION_PARAM_FIXED(Range, 10);
	ACTION_PARAM_INT(Duration, 11);
	ACTION_PARAM_FLOAT(Sparsity, 12);
	ACTION_PARAM_FLOAT(DriftSpeed, 13);
	ACTION_PARAM_CLASS(SpawnClass, 14);
	ACTION_PARAM_FIXED(Spawnofs_Z, 15);
	// [Doruk-Aksoy] uzdoom@6a6836b1e7 and uzdoom@2d4eb8dde4: the trail's spiral start and the hits the rail stops after.
	ACTION_PARAM_INT(SpiralOffset, 16);
	ACTION_PARAM_INT(Limit, 17);
	
	if(Range==0) Range=8192*FRACUNIT;
	if(Sparsity==0) Sparsity=1.0;

	if (!self->player) return;

	AWeapon * weapon=self->player->ReadyWeapon;

	// only use ammo when actually hitting something!
	if (UseAmmo)
	{
		if (!weapon->DepleteAmmo(weapon->bAltFire, true)) return;	// out of ammo
	}

	// [BC] Don't actually do the attack in client mode.
	// [Spleen] Railgun is handled by the server unless unlagged
	if ( NETWORK_InClientMode()
		&& !UNLAGGED_DrawRailClientside( self ) )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	angle_t angle;
	angle_t slope;

	if (Flags & RAF_EXPLICITANGLE)
	{
		angle = Spread_XY;
		slope = Spread_Z;
	}
	else
	{
		angle = pr_crailgun.Random2() * (Spread_XY / 255);
		slope = pr_crailgun.Random2() * (Spread_Z / 255);
	}

	FRailParams p;
	p.source = self;
	p.damage = Damage;
	p.offset_xy = Spawnofs_XY;
	p.offset_z = Spawnofs_Z;
	p.color1 = Color1;
	p.color2 = Color2;
	p.maxdiff = MaxDiff;
	p.flags = Flags;
	p.puff = PuffType;
	p.angleoffset = angle;
	p.pitchoffset = slope;
	p.distance = Range;
	p.duration = Duration;
	p.sparsity = Sparsity;
	p.drift = DriftSpeed;
	p.spawnclass = SpawnClass;
	p.SpiralOffset = SpiralOffset;
	p.limit = Limit;
	P_RailAttackWithPossibleSpread (p);
}

//==========================================================================
//
// also for monsters
//
//==========================================================================
enum
{
	CRF_DONTAIM = 0,
	CRF_AIMPARALLEL = 1,
	CRF_AIMDIRECT = 2,
	CRF_EXPLICITANGLE = 4,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CustomRailgun)
{
	ACTION_PARAM_START(19);
	ACTION_PARAM_INT(Damage, 0);
	ACTION_PARAM_INT(Spawnofs_XY, 1);
	ACTION_PARAM_COLOR(Color1, 2);
	ACTION_PARAM_COLOR(Color2, 3);
	ACTION_PARAM_INT(Flags, 4);
	ACTION_PARAM_INT(aim, 5);
	ACTION_PARAM_FLOAT(MaxDiff, 6);
	ACTION_PARAM_CLASS(PuffType, 7);
	ACTION_PARAM_ANGLE(Spread_XY, 8);
	ACTION_PARAM_ANGLE(Spread_Z, 9);
	ACTION_PARAM_FIXED(Range, 10);
	ACTION_PARAM_INT(Duration, 11);
	ACTION_PARAM_FLOAT(Sparsity, 12);
	ACTION_PARAM_FLOAT(DriftSpeed, 13);
	ACTION_PARAM_CLASS(SpawnClass, 14);
	ACTION_PARAM_FIXED(Spawnofs_Z, 15);
	// [Doruk-Aksoy] uzdoom@6a6836b1e7: the trail's spiral start; limit (17) is read and, as in UZDoom, left unused.
	ACTION_PARAM_INT(SpiralOffset, 16);
	// [Doruk-Aksoy] uzdoom@06c97d898b: how many tics of the target's movement the aim trails behind.
	ACTION_PARAM_FIXED(VelEffect, 18);

	if(Range==0) Range=8192*FRACUNIT;
	if(Sparsity==0) Sparsity=1.0;

	FTranslatedLineTarget linetarget;

	fixed_t saved_x = self->x;
	fixed_t saved_y = self->y;
	angle_t saved_angle = self->angle;
	fixed_t saved_pitch = self->pitch;

	if (aim && self->target == NULL)
	{
		return;
	}
	// [RH] Andy Baker's stealth monsters
	if (self->flags & MF_STEALTH)
	{
		self->visdir = 1;
	}

	self->flags &= ~MF_AMBUSH;

	// [BB] Don't actually do the attack in client mode, unless necessary for unlagged.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self )
		&& !UNLAGGED_DrawRailClientside( self ) )
	{
		return;
	}

	if (aim)
	{
		self->angle = self->AngleTo(self->target);
	}
	self->pitch = P_AimLineAttack (self, self->angle, MISSILERANGE, &linetarget, ANGLE_1*60, 0, aim ? self->target : NULL);
	if (linetarget == NULL && aim)
	{
		// We probably won't hit the target, but aim at it anyway so we don't look stupid.
		const fixedvec2 to = self->Vec2To(self->target);
		FVector2 xydiff((double)to.x, (double)to.y);
		double zdiff = (double)((double)((self->target->z + (self->target->height>>1)) -
						(self->z + (self->height>>1) - self->floorclip)));
		self->pitch = int(atan2(zdiff, xydiff.Length()) * ANGLE_180 / -M_PI);
	}
	// Let the aim trail behind the player
	if (aim)
	{
		saved_angle = self->angle = self->AngleTo(self->target, -FixedMul(self->target->velx, VelEffect), -FixedMul(self->target->vely, VelEffect));

		if (aim == CRF_AIMDIRECT)
		{
			// Tricky: We must offset to the angle of the current position
			// but then change the angle again to ensure proper aim.
			// [Doruk-Aksoy] The fine index of the angle, as uzdoom@671291227e's float angles have it: the whole angle read far past the tables.
			OffsetShooter(self, Spawnofs_XY * finecosine[self->angle >> ANGLETOFINESHIFT], Spawnofs_XY * finesine[self->angle >> ANGLETOFINESHIFT]);
			zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: offset without relinking while the rail fires
			Spawnofs_XY = 0;
			self->angle = self->AngleTo(self->target, -FixedMul(self->target->velx, VelEffect), -FixedMul(self->target->vely, VelEffect));
		}

		// [Doruk-Aksoy] uzdoom@5b98eade's shadow check from where the rail fires; the angle is restored afterwards, not set to the spread (uzdoom@671291227e).
		const angle_t shootAngle = (self->angle + Spread_XY - ANG90) >> ANGLETOFINESHIFT;
		fixed_t shadowPenalty;
		if (zx::decorateuzdoom::PerformShadowChecks(self, self->target, self->x + Spawnofs_XY * finecosine[shootAngle],
			self->y + Spawnofs_XY * finesine[shootAngle], P_RailShootZ(self, Spawnofs_Z, Flags), shadowPenalty))
		{
			self->angle += zx::decorateuzdoom::ShadowSpread(self, pr_crailgun.Random2(), zx::decorateuzdoom::SHADOW_STEP_FACE, shadowPenalty);
			if (self->flags9 & MF9_SHADOWAIMVERT)
				self->pitch += fixed_t::FromSignedBits(zx::decorateuzdoom::ShadowSpread(self, pr_crailgun.Random2(), zx::decorateuzdoom::SHADOW_STEP_FACE, shadowPenalty));
		}
	}

	angle_t angle = (self->angle - ANG90) >> ANGLETOFINESHIFT;

	angle_t angleoffset;
	angle_t slopeoffset;

	if (Flags & CRF_EXPLICITANGLE)
	{
		angleoffset = Spread_XY;
		slopeoffset = Spread_Z;
	}
	else
	{
		angleoffset = pr_crailgun.Random2() * (Spread_XY / 255);
		slopeoffset = pr_crailgun.Random2() * (Spread_Z / 255);
	}

	FRailParams p;
	p.source = self;
	p.damage = Damage;
	p.offset_xy = Spawnofs_XY;
	p.offset_z = Spawnofs_Z;
	p.color1 = Color1;
	p.color2 = Color2;
	p.maxdiff = MaxDiff;
	p.flags = Flags;
	p.puff = PuffType;
	p.angleoffset = angleoffset;
	p.pitchoffset = slopeoffset;
	p.distance = Range;
	p.duration = Duration;
	p.sparsity = Sparsity;
	p.drift = DriftSpeed;
	p.spawnclass = SpawnClass;
	p.SpiralOffset = SpiralOffset;
	P_RailAttackWithPossibleSpread (p);

	self->x = saved_x;
	self->y = saved_y;
	zx::cells::Refresh (self);	// [Doruk-Aksoy] features/blockmap-filter: back
	self->angle = saved_angle;
	self->pitch = saved_pitch;
}

//===========================================================================
//
// DoGiveInventory
//
//===========================================================================

EXTERN_CVAR(Bool, sv_unlimited_pickup)

// [rc4l] uzdoom@b69edbbec (the redo of the reverted uzdoom@a4c07a9ee) -- A_GiveToChildren and
// A_GiveToSiblings share this code but take NO third parameter, so reading one consumed a
// parameter that was never passed. use_aaptr makes the read conditional.
static void DoGiveInventory(AActor * receiver, bool use_aaptr, DECLARE_PARAMINFO)
{
	ACTION_PARAM_START(2+use_aaptr);
	ACTION_PARAM_CLASS(mi, 0);
	ACTION_PARAM_INT(amount, 1);
	bool	bNeedClientUpdate;

	if (use_aaptr)
	{
		ACTION_PARAM_INT(setreceiver, 2);
		COPY_AAPTR_NOT_NULL(receiver, receiver, setreceiver);
	}

	bool res=true;
	// [BC] Don't jump here in client mode.
	if (( self->player ) &&
		(( CallingState == self->player->psprites[ps_weapon].state ) || ( CallingState == self->player->psprites[ps_flash].state )))
	{
		bNeedClientUpdate = false;
	}
	else
	{
		bNeedClientUpdate = true;
		
		// [BB] The server will let the client know about the outcome.
		if ( NETWORK_InClientModeAndActorNotClientHandled ( self ) )
			return;
	}

	
	if (amount==0) amount=1;
	// [Doruk-Aksoy] features/effects: a record keeps its tokens' amounts itself.
	int *token = NULL;
	if (mi != NULL && zx::effects::StandInToken(receiver, mi, token))
	{
		if (token != NULL) *token = zx::effects::ComputeTokenGive(*token, amount, static_cast<AInventory *>(GetDefaultByType(mi))->MaxAmount, sv_unlimited_pickup);
		ACTION_SET_RESULT(token != NULL);
		return;
	}
	if (mi) 
	{
		AInventory *item = static_cast<AInventory *>(Spawn (mi, 0, 0, 0, NO_REPLACE));
		if (item->IsKindOf(RUNTIME_CLASS(AHealth)))
		{
			item->Amount *= amount;
		}
		else
		{
			item->Amount = amount;
		}
		item->flags |= MF_DROPPED;
		item->ClearCounters();
		if (!item->CallTryPickup (receiver))
		{
			item->Destroy ();
			res = false;
		}
		else
		{
			res = true;
			// [BB] If we're the server, give the item to the clients.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER ) &&
				( bNeedClientUpdate ))
			{
				SERVERCOMMANDS_GiveInventoryNotOverwritingAmount( receiver, item );
			}
		}
	}
	else res = false;
	ACTION_SET_RESULT(res);

}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_GiveInventory)
{
	DoGiveInventory(self, true, PUSH_PARAMINFO);
}	

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_GiveToTarget)
{
	DoGiveInventory(self->target, true, PUSH_PARAMINFO);
}	

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_GiveToChildren)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor * mo;

	while ((mo = it.Next()))
	{
		if (mo->master == self) DoGiveInventory(mo, false, PUSH_PARAMINFO);
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_GiveToSiblings)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor * mo;

	if (self->master != NULL)
	{
		while ((mo = it.Next()))
		{
			if (mo->master == self->master && mo != self) DoGiveInventory(mo, false, PUSH_PARAMINFO);
		}
	}
}

//===========================================================================
//
// [AK] A_GivePlayerMedal
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS( AActor, A_GivePlayerMedal )
{
	ACTION_PARAM_START( 3 );
	ACTION_PARAM_NAME( medal, 0 );
	ACTION_PARAM_BOOL( silent, 1 );
	ACTION_PARAM_INT( receiver, 2 );

	bool result = false;

	// [AK] Use one of the actor's pointers to determine who gets the medal.
	COPY_AAPTR_NOT_NULL( self, self, receiver );

	// [AK] Don't let the clients give medals to players.
	if (( NETWORK_InClientMode( ) == false ) && ( self->player != nullptr ))
		result = MEDAL_GiveMedal( self->player - players, medal, silent );

	ACTION_SET_RESULT( result );
}

//===========================================================================
//
// A_TakeInventory
//
//===========================================================================

enum
{
	TIF_NOTAKEINFINITE = 1,
};

// [rc4l] uzdoom@b69edbbec -- same as DoGiveInventory: the ToChildren/ToSiblings entry points
// pass no fourth parameter.
void DoTakeInventory(AActor * receiver, bool use_aaptr, DECLARE_PARAMINFO)
{
	ACTION_PARAM_START(3+use_aaptr);
	ACTION_PARAM_CLASS(item, 0);
	ACTION_PARAM_INT(amount, 1);
	ACTION_PARAM_INT(flags, 2);
	bool	bNeedClientUpdate;

	
	// [BC] Don't jump here in client mode.
	if (( self->player ) &&
		(( CallingState == self->player->psprites[ps_weapon].state ) || ( CallingState == self->player->psprites[ps_flash].state )))
	{
		bNeedClientUpdate = false;
	}
	else
	{
		bNeedClientUpdate = true;
		
		if ( NETWORK_InClientMode() )
		{
			return;
		}
	}
	if (!item)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	if (use_aaptr)
	{
		ACTION_PARAM_INT(setreceiver, 3);
		COPY_AAPTR_NOT_NULL(receiver, receiver, setreceiver);
	}

	// [Doruk-Aksoy] features/effects: a record keeps its tokens' amounts itself.
	int *token = NULL;
	if (zx::effects::StandInToken(receiver, item, token))
	{
		ACTION_SET_RESULT(token != NULL && *token > 0);
		if (token != NULL) *token = zx::effects::ComputeTokenTake(*token, amount);
		return;
	}

	bool res = false;

	AInventory * inv = receiver->FindInventory(item);

	if (inv && !inv->IsKindOf(RUNTIME_CLASS(AHexenArmor)))
	{
		if (inv->Amount > 0)
		{
			res = true;
		}
		// Do not take ammo if the "no take infinite/take as ammo depletion" flag is set
		// and infinite ammo is on
		if (flags & TIF_NOTAKEINFINITE &&
			((dmflags & DF_INFINITE_AMMO) || (receiver->player->cheats & CF_INFINITEAMMO)) &&
			inv->IsKindOf(RUNTIME_CLASS(AAmmo)))
		{
			// Nothing to do here, except maybe res = false;? Would it make sense?
		}
		else if (!amount || amount>=inv->Amount) 
		{
			// [BC] Take the player's inventory.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER ) &&
				( bNeedClientUpdate ) &&
				( inv->Owner ) &&
				( inv->Owner->player ))
			{
				SERVERCOMMANDS_TakeInventory( inv->Owner->player - players, inv->GetClass(), 0 );
			}
			if (inv->ItemFlags&IF_KEEPDEPLETED) inv->Amount=0;
			else inv->Destroy();
		}
		else
		{
			inv->Amount-=amount;

			// [BC] Take the player's inventory.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER ) &&
				( bNeedClientUpdate ) &&
				( inv->Owner ) &&
				( inv->Owner->player ))
			{
				SERVERCOMMANDS_TakeInventory( inv->Owner->player - players, inv->GetClass(), inv->Amount );
			}
		}
	}
	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_TakeInventory)
{
	DoTakeInventory(self, true, PUSH_PARAMINFO);
}	

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_TakeFromTarget)
{
	DoTakeInventory(self->target, true, PUSH_PARAMINFO);
}	

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_TakeFromChildren)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor * mo;

	while ((mo = it.Next()))
	{
		if (mo->master == self) DoTakeInventory(mo, false, PUSH_PARAMINFO);
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_TakeFromSiblings)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor * mo;

	if (self->master != NULL)
	{
		while ((mo = it.Next()))
		{
			if (mo->master == self->master && mo != self) DoTakeInventory(mo, false, PUSH_PARAMINFO);
		}
	}
}

//===========================================================================
//
// A_SetInventory
//
//===========================================================================

// [Doruk-Aksoy] uzdoom@5dc94a10c3: sets an owner's amount outright, taking, raising or giving as ComputeSetInventory decides.
bool P_SetInventory (AActor *mobj, const PClass *itemtype, int amount, bool beyondMax, bool send)
{
	AInventory *item = mobj->FindInventory(itemtype);
	const AInventory *def = item ? item : static_cast<AInventory *>(GetDefaultByType(itemtype));
	const SetInventoryPlan plan = ComputeSetInventory(item != NULL, item ? item->Amount : 0, def->MaxAmount, amount, beyondMax);
	switch (plan.step)
	{
	case kSetInvTake:
		return P_TakeItemBy(mobj, item, plan.amount, send);
	case kSetInvRaise:
		item->Amount = plan.amount;
		if (send && mobj->player)
			zx::netreplication::SendInventoryAmount(int(mobj->player - players), item);
		return true;
	case kSetInvNoneWanted:
		return true;
	case kSetInvGive:
	{
		AInventory *given = static_cast<AInventory *>(Spawn(itemtype, 0, 0, 0, NO_REPLACE));
		given->Amount = plan.amount;
		given->flags |= MF_DROPPED;
		given->ItemFlags |= IF_IGNORESKILL;
		given->ClearCounters();
		if (!given->CallTryPickup(mobj))
		{
			given->Destroy();
			return false;
		}
		if (send)
			zx::netreplication::SendGivenInventory(mobj, given);
		return true;
	}
	default:
		return false;
	}
}

// [Doruk-Aksoy] uzdoom@5dc94a10c3: P_SetInventory on the pointer's actor, a voodoo doll's player for a doll.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetInventory)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_CLASS(itemtype, 0);
	ACTION_PARAM_INT(amount, 1);
	ACTION_PARAM_INT(ptr, 2);
	ACTION_PARAM_BOOL(beyondMax, 3);

	// [Doruk-Aksoy] A player's own weapon runs it on its client too, as A_GiveInventory does; else the server sends what changed.
	const bool fromOwnWeapon = self->player && (CallingState == self->player->psprites[ps_weapon].state || CallingState == self->player->psprites[ps_flash].state);
	if (!fromOwnWeapon && zx::net::InClientMode())
		return;

	ACTION_SET_RESULT(false);
	AActor *mobj = COPY_AAPTR(self, ptr);
	if (itemtype == NULL || !itemtype->IsDescendantOf(RUNTIME_CLASS(AInventory)) || mobj == NULL)
		return;
	if (mobj->player != NULL && mobj->player->mo != NULL)
		mobj = mobj->player->mo;
	ACTION_SET_RESULT(P_SetInventory(mobj, itemtype, amount, beyondMax, !fromOwnWeapon));
}

// [Doruk-Aksoy] features/decorate-methods: a player's weapon layer is the running action's when it runs on self.
zx::decoratemethods::ChangeSide ACTION_ChangeSide(AActor *self)
{
	const zx::decorateuzdoom::ActionContext &running = zx::decorateuzdoom::g_actionContext;
	const bool ownWeapon = self->player != NULL && running.self == self && running.stateType == zx::decorateuzdoom::kStateCallPsprite;
	// [Kaori-Chani] A snapshot mirror reads as client-handled, but changes nothing, as it starts no
	// named script (codeptr_NamedScriptHeld).
	const bool held = NETWORK_InClientModeAndActorNotClientHandled(self)
		|| ((self->NetworkFlags & NETFL_MIRROR) != 0);
	return zx::decoratemethods::ComputeChangeSide(ownWeapon, held);
}

//===========================================================================
//
// A_SetChaseThreshold
//
//===========================================================================

// [Doruk-Aksoy] uzdoom@75100d76fb: sets how long a monster keeps its target, or with def what each new target resets it to; the server's AI alone reads either.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetChaseThreshold)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(threshold, 0);
	ACTION_PARAM_BOOL(def, 1);
	ACTION_PARAM_INT(ptr, 2);

	if (zx::net::InClientMode())
		return;
	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj == NULL)
		return;
	if (def)
		mobj->SetExt(&ZxActorExt::DefThreshold, ComputeChaseThreshold(threshold));
	else
		mobj->threshold = ComputeChaseThreshold(threshold);
}

//===========================================================================
//
// Common code for A_SpawnItem and A_SpawnItemEx
//
//===========================================================================

enum SIX_Flags
{
	SIXF_TRANSFERTRANSLATION	= 0x00000001,
	SIXF_ABSOLUTEPOSITION		= 0x00000002,
	SIXF_ABSOLUTEANGLE			= 0x00000004,
	SIXF_ABSOLUTEVELOCITY		= 0x00000008,
	SIXF_SETMASTER				= 0x00000010,
	SIXF_NOCHECKPOSITION		= 0x00000020,
	SIXF_TELEFRAG				= 0x00000040,
	SIXF_CLIENTSIDE				= 0x00000080,	// only used by Skulldronum
	SIXF_TRANSFERAMBUSHFLAG		= 0x00000100,
	SIXF_TRANSFERPITCH			= 0x00000200,
	SIXF_TRANSFERPOINTERS		= 0x00000400,
	SIXF_USEBLOODCOLOR			= 0x00000800,
	SIXF_CLEARCALLERTID			= 0x00001000,
	SIXF_MULTIPLYSPEED			= 0x00002000,
	SIXF_TRANSFERSCALE			= 0x00004000,
	SIXF_TRANSFERSPECIAL		= 0x00008000,
	SIXF_CLEARCALLERSPECIAL		= 0x00010000,
	SIXF_TRANSFERSTENCILCOL		= 0x00020000,
	SIXF_TRANSFERALPHA			= 0x00040000,
	SIXF_TRANSFERRENDERSTYLE	= 0x00080000,
	SIXF_SETTARGET				= 0x00100000,
	SIXF_SETTRACER				= 0x00200000,
	SIXF_NOPOINTERS				= 0x00400000,
	SIXF_ORIGINATOR				= 0x00800000,	// [rc4l] uzdoom@f766a1ab3
	SIXF_TRANSFERSPRITEFRAME	= 0x01000000,	// [rc4l] uzdoom@b37a98689
	SIXF_TRANSFERROLL			= 0x02000000,	// [rc4l] uzdoom@0f4bca860
	SIXF_ISTARGET				= 0x04000000,	// [Doruk-Aksoy] uzdoom@62afe5f0a9: the spawner points at what it spawned
	SIXF_ISMASTER				= 0x08000000,
	SIXF_ISTRACER				= 0x10000000,
	// [Kaori-Chani] As CMF_NOUNLAGGED and CMF_UNLAGDEATH.
	SIXF_NOUNLAGGED				= 0x20000000,
	SIXF_UNLAGDEATH				= 0x40000000,
};

// [BB] Changed return value to bool (returns false if the actor already was destroyed).
static bool InitSpawnedItem(AActor *self, AActor *mo, int flags)
{
	if (mo == NULL)
	{
		return false;
	}
	AActor *originator = self;

	if (!(mo->flags2 & MF2_DONTTRANSLATE))
	{
		if (flags & SIXF_TRANSFERTRANSLATION)
		{
			mo->Translation = self->Translation;
		}
		else if (flags & SIXF_USEBLOODCOLOR)
		{
			// [XA] Use the spawning actor's BloodColor to translate the newly-spawned object.
			PalEntry bloodcolor = self->GetBloodColor();
			mo->Translation = TRANSLATION(TRANSLATION_Blood, bloodcolor.a);
		}
	}
	if (flags & SIXF_TRANSFERPOINTERS)
	{
		mo->target = self->target;
		mo->master = self->master; // This will be overridden later if SIXF_SETMASTER is set
		mo->tracer = self->tracer;
	}

	mo->angle = self->angle;
	if (flags & SIXF_TRANSFERPITCH)
	{
		mo->pitch = self->pitch;
	}
	// [rc4l] uzdoom@f766a1ab3: SIXF_ORIGINATOR keeps the immediate spawner as originator instead
	// of walking up the missile chain to whoever fired it.
	if (!(flags & SIXF_ORIGINATOR))
	{
		while (originator && originator->isMissile())
		{
			originator = originator->target;
		}
	}

	if (flags & SIXF_TELEFRAG) 
	{
		P_TeleportMove(mo, mo->x, mo->y, mo->z, true);
		// This is needed to ensure consistent behavior.
		// Otherwise it will only spawn if nothing gets telefragged
		flags |= SIXF_NOCHECKPOSITION;	
	}
	if (mo->flags3 & MF3_ISMONSTER)
	{
		if (!(flags & SIXF_NOCHECKPOSITION) && !P_TestMobjLocation(mo))
		{
			// The monster is blocked so don't spawn it at all!
			mo->ClearCounters();
			mo->Destroy();
			return false;
		}
		// [rc4l] uzdoom@97d5d614c: NOPOINTERS must win here too, or the friendliness transfer
		// below re-establishes the very pointers it is meant to clear.
		else if (originator && !(flags & SIXF_NOPOINTERS))
		{
			if (originator->flags3 & MF3_ISMONSTER)
			{
				// If this is a monster transfer all friendliness information
				mo->CopyFriendliness(originator, true);
				if (flags & SIXF_SETMASTER) mo->master = originator;	// don't let it attack you (optional)!
			}
			else if (originator->player)
			{
				// A player always spawns a monster friendly to him
				mo->flags |= MF_FRIENDLY;
				mo->SetFriendPlayer(originator->player);

				AActor * attacker=originator->player->attacker;
				if (attacker)
				{
					if (!(attacker->flags&MF_FRIENDLY) || 
						(deathmatch && attacker->FriendPlayer!=0 && attacker->FriendPlayer!=mo->FriendPlayer))
					{
						// Target the monster which last attacked the player
						mo->LastHeard = mo->target = attacker;
					}
				}
			}
		}
	}
	else if (!(flags & SIXF_TRANSFERPOINTERS))
	{
		// If this is a missile or something else set the target to the originator
		mo->target = originator ? originator : self;
	}
	if (flags & SIXF_NOPOINTERS)
	{
		//[MC]Intentionally eliminate pointers. Overrides TRANSFERPOINTERS, but is overridden by SETMASTER/TARGET/TRACER.
		mo->LastHeard = NULL; //Sanity check.
		mo->target = NULL;
		mo->master = NULL;
		mo->tracer = NULL;
	}
	if (flags & SIXF_SETMASTER)
	{
		mo->master = originator;
	}
	if (flags & SIXF_SETTARGET)
	{
		mo->target = originator;
	}
	if (flags & SIXF_SETTRACER)
	{
		mo->tracer = originator;
	}
	if (flags & SIXF_TRANSFERSCALE)
	{
		mo->scaleX = self->scaleX;
		mo->scaleY = self->scaleY;
	}
	if (flags & SIXF_TRANSFERAMBUSHFLAG)
	{
		mo->flags = (mo->flags & ~MF_AMBUSH) | (self->flags & MF_AMBUSH);
	}
	if (flags & SIXF_CLEARCALLERTID)
	{
		self->RemoveFromHash();
		self->tid = 0;
	}
	if (flags & SIXF_TRANSFERSPECIAL)
	{
		mo->special = self->special;
		memcpy(mo->args, self->args, sizeof(self->args));
	}
	if (flags & SIXF_CLEARCALLERSPECIAL)
	{
		self->special = 0;
		memset(self->args, 0, sizeof(self->args));
	}
	if (flags & SIXF_TRANSFERSTENCILCOL)
	{
		mo->SetExt(&ZxActorExt::fillcolor, self->Ext().fillcolor);
	}
	if (flags & SIXF_TRANSFERALPHA)
	{
		mo->alpha = self->alpha;
	}
	if (flags & SIXF_TRANSFERRENDERSTYLE)
	{
		mo->RenderStyle = self->RenderStyle;
	}

	// [rc4l] uzdoom@b37a98689 -- lets a spawned actor inherit the caller's current sprite and frame,
	// so a static prop can be made to match whatever the spawner was showing.
	if (flags & SIXF_TRANSFERSPRITEFRAME)
	{
		mo->sprite = self->sprite;
		mo->frame = self->frame;
	}

	// [rc4l] uzdoom@0f4bca860 -- roll renders here now (+ROLLSPRITE), so this is observable.
	if (flags & SIXF_TRANSFERROLL)
	{
		mo->roll = self->roll;
	}

	if (flags & SIXF_ISTARGET)
		self->target = mo;
	if (flags & SIXF_ISMASTER)
		self->master = mo;
	if (flags & SIXF_ISTRACER)
		self->tracer = mo;

	return true;
}

//===========================================================================
//
// A_SpawnItem
//
// Spawns an item in front of the caller like Heretic's time bomb
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnItem)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_CLASS(missile, 0);
	ACTION_PARAM_FIXED(distance, 1);
	ACTION_PARAM_FIXED(zheight, 2);
	ACTION_PARAM_BOOL(useammo, 3);
	ACTION_PARAM_BOOL(transfer_translation, 4);

	if (!missile) 
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// Don't spawn monsters if this actor has been massacred
	if (self->DamageType == NAME_Massacre && GetDefaultByType(missile)->flags3&MF3_ISMONSTER) return;

	if (distance==0) 
	{
		// use the minimum distance that does not result in an overlap
		distance=(self->radius+GetDefaultByType(missile)->radius)>>FRACBITS;
	}

	if (ACTION_CALL_FROM_WEAPON())
	{
		// Used from a weapon so use some ammo
		AWeapon * weapon=self->player->ReadyWeapon;

		if (!weapon) return;
		if (useammo && !weapon->DepleteAmmo(weapon->bAltFire)) return;
	}

	// [BB] Should the actor not be spawned, taking in account client side only actors?
	if ( NETWORK_ShouldActorNotBeSpawned ( self, missile ) )
		return;

	AActor * mo = P_SpawnBeside(self, missile,
					self->x + FixedMul(distance, finecosine[self->angle>>ANGLETOFINESHIFT]), 
					self->y + FixedMul(distance, finesine[self->angle>>ANGLETOFINESHIFT]), 
					zx::reversegravity::SpawnZ (self, self->GetBobOffset() + zheight, missile), ALLOW_REPLACE);	// [MGOOOOOO] hung under a reversed caller's top

	int flags = (transfer_translation ? SIXF_TRANSFERTRANSLATION : 0) + (useammo ? SIXF_SETMASTER : 0);
	bool res = InitSpawnedItem(self, mo, flags);
	if ( mo && res )
	{
		// [BC] If we're the server and the spawn was not blocked, tell clients to spawn the item.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_SpawnThing( mo );

			if ( mo->angle != 0 )
				SERVERCOMMANDS_SetThingAngle( mo );

			if ( mo->Translation )
				SERVERCOMMANDS_SetThingTranslation( mo );
		}
		// [BB] The client did the spawning, so this has to be a client side only actor.
		else if ( NETWORK_InClientMode() )
			mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;
	}
	ACTION_SET_RESULT(res);	// for an inventory item's use state
}

//===========================================================================
//
// A_SpawnItemEx
//
// Enhanced spawning function
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnItemEx)
{
	ACTION_PARAM_START(11);
	ACTION_PARAM_CLASS(missile, 0);
	ACTION_PARAM_FIXED(xofs, 1);
	ACTION_PARAM_FIXED(yofs, 2);
	ACTION_PARAM_FIXED(zofs, 3);
	ACTION_PARAM_FIXED(xvel, 4);
	ACTION_PARAM_FIXED(yvel, 5);
	ACTION_PARAM_FIXED(zvel, 6);
	ACTION_PARAM_ANGLE(Angle, 7);
	ACTION_PARAM_INT(flags, 8);
	ACTION_PARAM_INT(chance, 9);
	ACTION_PARAM_INT(tid, 10);

	if (!missile) 
	{
		ACTION_SET_RESULT(false);
		return;
	}

	if (chance > 0 && pr_spawnitemex()<chance) return;

	// Don't spawn monsters if this actor has been massacred
	if (self->DamageType == NAME_Massacre && GetDefaultByType(missile)->flags3&MF3_ISMONSTER) return;

	fixed_t x,y;

	// [MGOOOOOO] features/reverse-gravity: what a half-turned caller gives in its own frame turns over with it.
	const zx::reversegravity::SpawnFrame turned = zx::reversegravity::ComputeSpawnItemExFrame (zx::reversegravity::Reversed (self),
		{ yofs.Raw(), yvel.Raw(), zvel.Raw(), Angle }, (flags & SIXF_ABSOLUTEANGLE) != 0, (flags & SIXF_ABSOLUTEPOSITION) != 0, (flags & SIXF_ABSOLUTEVELOCITY) != 0);
	yofs = fixed_t::FromRaw (turned.side);
	yvel = fixed_t::FromRaw (turned.sideVel);
	zvel = fixed_t::FromRaw (turned.upVel);
	Angle = turned.turn;

	if (!(flags & SIXF_ABSOLUTEANGLE))
	{
		Angle += self->angle;
	}

	angle_t ang = Angle >> ANGLETOFINESHIFT;

	if (flags & SIXF_ABSOLUTEPOSITION)
	{
		x = self->x + xofs;
		y = self->y + yofs;
	}
	else
	{
		// in relative mode negative y values mean 'left' and positive ones mean 'right'
		// This is the inverse orientation of the absolute mode!
		x = self->x + FixedMul(xofs, finecosine[ang]) + FixedMul(yofs, finesine[ang]);
		y = self->y + FixedMul(xofs, finesine[ang]) - FixedMul(yofs, finecosine[ang]);
	}

	if (!(flags & SIXF_ABSOLUTEVELOCITY))
	{
		// Same orientation issue here!
		fixed_t newxvel = FixedMul(xvel, finecosine[ang]) + FixedMul(yvel, finesine[ang]);
		yvel = FixedMul(xvel, finesine[ang]) - FixedMul(yvel, finecosine[ang]);
		xvel = newxvel;
	}

	// [BB] Should the actor not be spawned, taking in account client side only actors?
	if ( NETWORK_ShouldActorNotBeSpawned ( self, missile, !!( flags & SIXF_CLIENTSIDE ) ) )
		return;

	const zx::netsnapshot::ShotOptions shot( !!( flags & SIXF_NOUNLAGGED ),
		!!( flags & SIXF_UNLAGDEATH ));
	AActor *mo = P_SpawnBeside(self, missile, x, y, zx::reversegravity::SpawnZ (self, self->GetBobOffset() + zofs, missile), ALLOW_REPLACE);	// [MGOOOOOO] hung under a reversed caller's top
	bool res = InitSpawnedItem(self, mo, flags);
	ACTION_SET_RESULT(res);	// for an inventory item's use state
	if (res)
	{
		if (tid != 0)
		{
			assert(mo->tid == 0);
			mo->tid = zx::actorrefs::GivenTid(tid, "A_SpawnItemEx");
			mo->AddToHash();
		}
		if (flags & SIXF_MULTIPLYSPEED)
		{
			mo->velx = FixedMul(xvel, mo->Speed);
			mo->vely = FixedMul(yvel, mo->Speed);
			mo->velz = FixedMul(zvel, mo->Speed);
		}
		else
		{
			mo->velx = xvel;
			mo->vely = yvel;
			mo->velz = zvel;
		}
		mo->angle = Angle;
		// [Kaori-Chani] A player's missile, nothing having checked that it fits.
		zx::netsnapshot::PlanMissileRun(mo);

		// [BB] If we're the server and the spawn was not blocked, tell clients to spawn the item
		if ( res && (NETWORK_GetState( ) == NETSTATE_SERVER) )
		{
			SERVERCOMMANDS_SpawnThing( mo );

			// [BB] Set the angle and velocity if necessary.
			SERVER_SetThingNonZeroAngleAndVelocity( mo );

			// [rc4l] Ported from zandronum@82def1c76e84d25ba0faeac658ad01b813c48c60: a spawned actor's TID reaches clients.
			// [AK] Sync the TID if necessary.
			if ( mo->tid != 0 )
				SERVERCOMMANDS_SetThingTID( mo );

			if ( mo->Translation )
				SERVERCOMMANDS_SetThingTranslation( mo );

			// [TRSR] It is useful to always sync the AAPTR_TARGET field for missiles.
			// [BB] To properly handle actor-actor bouncing, the client must know the target.
			if ( mo->flags & MF_MISSILE || mo->BounceFlags != BOUNCE_None )
				SERVERCOMMANDS_SetThingTarget ( mo );

			// [BB] Set scale if necessary.
			SERVERCOMMANDS_UpdateThingScaleNotAtDefault ( mo );

			// [rc4l] Ported from zandronum@0b7f9c3c54f6e7e5cf4effecd5326b002a113c6b: SXF_TRANSFERSTENCILCOL reaches clients.
			// [AK] Set the stencil color if necessary.
			if ( mo->Ext().fillcolor != mo->GetDefault( )->Ext().fillcolor )
				SERVERCOMMANDS_SetThingProperty( mo, APROP_StencilColor );

			zx::netreplication::SendTakenLook( mo, !!( flags & SIXF_TRANSFERSPRITEFRAME ), !!( flags & SIXF_TRANSFERALPHA ), !!( flags & SIXF_TRANSFERRENDERSTYLE ), !!( flags & SIXF_TRANSFERROLL ));	// [MGOOOOOO]
			zx::netreplication::SendHiddenFrom( mo );	// [MGOOOOOO]
		}

		// [BC] Flag this actor as being client-spawned.
		if ( NETWORK_InClientMode() )
		{
			mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;
		}
	}
}

//===========================================================================
//
// A_ThrowGrenade
//
// Throws a grenade (like Hexen's fighter flechette)
//
//===========================================================================
// [Kaori-Chani] A_ThrowGrenade's flags, as CMF_NOUNLAGGED and CMF_UNLAGDEATH.
enum
{
	TGR_NOUNLAGGED	= 1,
	TGR_UNLAGDEATH	= 2,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ThrowGrenade)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_CLASS(missile, 0);
	ACTION_PARAM_FIXED(zheight, 1);
	ACTION_PARAM_FIXED(xyvel, 2);
	ACTION_PARAM_FIXED(zvel, 3);
	ACTION_PARAM_BOOL(useammo, 4);
	ACTION_PARAM_INT(flags, 5);

	if (missile == NULL) return;

	if (ACTION_CALL_FROM_WEAPON())
	{
		// Used from a weapon, so use some ammo
		AWeapon *weapon = self->player->ReadyWeapon;

		if (!weapon) return;
		if (useammo && !weapon->DepleteAmmo(weapon->bAltFire)) return;
	}

	// [BC] Weapons are handled by the server.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	const zx::netsnapshot::ShotOptions shot( !!( flags & TGR_NOUNLAGGED ),
		!!( flags & TGR_UNLAGDEATH ));
	AActor * bo;

	bo = Spawn(missile, self->x, self->y, 
			zx::reversegravity::SpawnZ (self, self->GetBobOffset() + zheight + 35*FRACUNIT + (self->player? self->player->crouchoffset : 0), missile),	// [MGOOOOOO] hung under a reversed thrower's top
			ALLOW_REPLACE);
	if (bo)
	{
		P_PlaySpawnSound(bo, self);
		if (xyvel != 0)
			bo->Speed = xyvel;
		bo->angle = self->angle + (((pr_grenade()&7) - 4) << 24);

		angle_t pitch = angle_t(-self->pitch) >> ANGLETOFINESHIFT;
		angle_t angle = bo->angle >> ANGLETOFINESHIFT;

		// There are two vectors we are concerned about here: xy and z. We rotate
		// them separately according to the shooter's pitch and then sum them to
		// get the final velocity vector to shoot with.

		fixed_t xy_xyscale = FixedMul(bo->Speed, finecosine[pitch]);
		fixed_t xy_velz = FixedMul(bo->Speed, finesine[pitch]);
		fixed_t xy_velx = FixedMul(xy_xyscale, finecosine[angle]);
		fixed_t xy_vely = FixedMul(xy_xyscale, finesine[angle]);

		pitch = angle_t(self->pitch) >> ANGLETOFINESHIFT;
		// [MGOOOOOO] features/reverse-gravity: the lift off its aim turns over with a half-turned thrower.
		const fixed_t lift = zx::reversegravity::BodyAxis (self, zvel);
		fixed_t z_xyscale = FixedMul(lift, finesine[pitch]);
		fixed_t z_velz = FixedMul(lift, finecosine[pitch]);
		fixed_t z_velx = FixedMul(z_xyscale, finecosine[angle]);
		fixed_t z_vely = FixedMul(z_xyscale, finesine[angle]);

		bo->velx = xy_velx + z_velx + (self->velx >> 1);
		bo->vely = xy_vely + z_vely + (self->vely >> 1);
		bo->velz = xy_velz + z_velz;

		bo->target = self;

		// [BC] Tell clients to spawn this missile.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SpawnMissileExact( bo );

		P_CheckMissileSpawn (bo, self->radius);
	} 
	else ACTION_SET_RESULT(false);
}


//===========================================================================
//
// A_Recoil
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Recoil)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_FIXED(xyvel, 0);

	// [BB] For non-player non-clientsideonly actors, this is server side.
	// Note: I'm not sure whether this should be server side also for players.
	if ( NETWORK_InClientMode() )
	{
		if ( (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ) && ( self->player == NULL ) )
			return;
	}

	angle_t angle = self->angle + ANG180;
	angle >>= ANGLETOFINESHIFT;
	self->velx += FixedMul (xyvel, finecosine[angle]);
	self->vely += FixedMul (xyvel, finesine[angle]);

	// [BB] Set the thing's velocity, also resync the position.
	if ( ( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( self->player == NULL ) )
		SERVERCOMMANDS_MoveThingExact( self, CM_X|CM_Y|CM_Z|CM_VELX|CM_VELY );
}


//===========================================================================
//
// A_SelectWeapon
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SelectWeapon)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_CLASS(cls, 0);
	ACTION_PARAM_INT(flags, 1);	// [Doruk-Aksoy] uzdoom@a1a0da1f13: SWF_SELECTPRIORITY picks the best weapon when the named one is missing

	AInventory *found = (cls != NULL && self->player != NULL) ? self->FindInventory(cls) : NULL;
	AWeapon *weaponitem = (found != NULL && found->IsKindOf(RUNTIME_CLASS(AWeapon))) ? static_cast<AWeapon*>(found) : NULL;

	switch (ComputeSelectWeapon(flags, self->player != NULL, cls != NULL, weaponitem != NULL))
	{
	case kSelectNamed:
		if (self->player->ReadyWeapon != weaponitem)
		{
			self->player->PendingWeapon = weaponitem;
		}
		break;
	case kSelectBest:
		self->player->mo->PickNewWeapon(NULL);
		break;
	default:
		ACTION_SET_RESULT(false);
		break;
	}
}


//===========================================================================
//
// A_Print
//
//===========================================================================
EXTERN_CVAR(Float, con_midtime)

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Print)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_STRING(text, 0);
	ACTION_PARAM_FLOAT(time, 1);
	ACTION_PARAM_NAME(fontname, 2);

	if (text[0] == '$') text = GStrings(text+1);
	// [BB] The server always generates the message and just checks whom to send it to.
	if (self->CheckLocalView (consoleplayer) ||
		(self->target!=NULL && self->target->CheckLocalView (consoleplayer))
		|| ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
	{
		float saved = con_midtime;
		FFont *font = NULL;
		
		if (fontname != NAME_None)
		{
			font = V_GetFont(fontname);
		}
		if (time > 0)
		{
			con_midtime = time;
		}
		
		FString formatted = strbin1(text);
		C_MidPrint(font != NULL ? font : SmallFont, formatted.GetChars());
		// [BB] The server sends out the message and doesn't have a screen.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			LONG player = -1;
			if ( self->player )
				player = ULONG(self->player-players);
			else if ( self->target && self->target->player )
				player = ULONG(self->target->player-players);
			// [BB] We can't use SERVERCOMMANDS_PrintMid since time and font may be altered.
			// To avoid writing yet another special server command for this, just use
			// SERVERCOMMANDS_PrintHUDMessage and fill it with the default arguments of used
			// in C_MidPrint.
			if ( player >= 0 )
				SERVERCOMMANDS_PrintHUDMessage( text, 1.5f, 0.375f, 0, 0, HUDMESSAGETYPE_NORMAL | HUDMESSAGE_NET_LOG, CR_GOLD, con_midtime, 0.0f, 0.0f, (fontname != NAME_None) ? fontname.GetChars() : "SmallFont", MAKE_ID('C', 'N', 'T', 'R'), ULONG(player), SVCF_ONLYTHISCLIENT );
		}

		con_midtime = saved;
	}
	ACTION_SET_RESULT(false);	// Prints should never set the result for inventory state chains!
}

//===========================================================================
//
// A_PrintBold
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_PrintBold)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_STRING(text, 0);
	ACTION_PARAM_FLOAT(time, 1);
	ACTION_PARAM_NAME(fontname, 2);

	ACTION_SET_RESULT(false);	// Prints should never set the result for inventory state chains!
	// [MGOOOOOO] features/net-replication: another player's body's comes from the server.
	if (zx::netreplication::StateSoundScope::Mutes(self))
		return;

	float saved = con_midtime;
	FFont *font = NULL;
	
	if (text[0] == '$') text = GStrings(text+1);
	zx::netreplication::TellStateBold(self, text, time, fontname);
	if (fontname != NAME_None)
	{
		font = V_GetFont(fontname);
	}
	if (time > 0)
	{
		con_midtime = time;
	}
	
	FString formatted = strbin1(text);
	C_MidPrintBold(font != NULL ? font : SmallFont, formatted.GetChars());
	con_midtime = saved;
}

//===========================================================================
//
// A_Log
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Log)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STRING(text, 0);
	ACTION_PARAM_BOOL(local, 1);	// [Doruk-Aksoy] uzdoom@62afe5f0a9: only where this actor is the one viewed

	ACTION_SET_RESULT(false);	// Prints should never set the result for inventory state chains!
	if (local && !self->CheckLocalView(consoleplayer)) return;
	if (text[0] == '$') text = GStrings(text+1);
	FString formatted = strbin1(text);
	Printf("%s\n", formatted.GetChars());
}

//=========================================================================
//
// A_LogInt, A_LogFloat
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_LogFloat, and each one's local.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_LogInt)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(num, 0);
	ACTION_PARAM_BOOL(local, 1);
	ACTION_SET_RESULT(false);	// Prints should never set the result for inventory state chains!
	if (local && !self->CheckLocalView(consoleplayer)) return;
	Printf("%d\n", num);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_LogFloat)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_DOUBLE(num, 0);
	ACTION_PARAM_BOOL(local, 1);
	ACTION_SET_RESULT(false);	// Prints should never set the result for inventory state chains!
	if (local && !self->CheckLocalView(consoleplayer)) return;
	Printf("%g\n", num);
}

// [Doruk-Aksoy] A render style and its alpha, set on the server (or an actor of this client's own) and sent, as A_SetTranslucent always did.
static void SetActorStyleAndAlpha(AActor *self, fixed_t alpha, ERenderStyle style)
{
	// [Leo] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	self->RenderStyle.Flags &= ~STYLEF_Alpha1;
	self->alpha = clamp<fixed_t>(alpha, 0, FRACUNIT);
	self->RenderStyle = style;

	// [Leo] Inform the clients about the alpha change and RenderStyle.
	if ( NETWORK_IsActorClientHandled( self ) == false )
	{
		zx::netreplication::SendThingProperty(self, APROP_RenderStyle);
		zx::netreplication::SendThingProperty(self, APROP_Alpha);
	}
}

//===========================================================================
//
// A_SetTranslucent
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetTranslucent)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_DOUBLE(alpha, 0);
	ACTION_PARAM_INT(mode, 1);

	mode = mode == 0 ? STYLE_Translucent : mode == 2 ? STYLE_Fuzzy : STYLE_Add;
	SetActorStyleAndAlpha(self, FLOAT2FIXED(alpha), ERenderStyle(mode));
	zx::decorateuzdoom::KeepExactWrite(self, zx::decorateblocks::kNativeFieldAlpha, alpha);
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_SetRenderStyle sets any render style with its alpha, as A_SetTranslucent sets three.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetRenderStyle)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_DOUBLE(alpha, 0);
	ACTION_PARAM_INT(mode, 1);

	SetActorStyleAndAlpha(self, FLOAT2FIXED(alpha), ERenderStyle(mode));
	zx::decorateuzdoom::KeepExactWrite(self, zx::decorateblocks::kNativeFieldAlpha, alpha);
}

//===========================================================================
//
// A_SetTranslation, A_fua_ResetTranslation
//
// [Doruk-Aksoy] uzdoom@a505e910: a named translation, None (and "", which DECORATE hands over as None) clearing it and an unknown name ignored.
// [Doruk-Aksoy] A_fua_ResetTranslation restores the class's own, which UZDoom's DECORATE has no way to ask for.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetTranslation)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_NAME(trname, 0);
	zx::trnslate::SetActorTranslation(self, false, R_FindCustomTranslation(trname), false);
}

DEFINE_ACTION_FUNCTION(AActor, A_fua_ResetTranslation)
{
	zx::trnslate::SetActorTranslation(self, true, INVALID_TRANSLATION, false);
}

//===========================================================================
//
// A_fua_Stick, A_fua_Unstick
//
// [MGOOOOOO] features/sticky: sticks the caller to the actor a pointer names, where it is or at an offset (FUA_STICK_ flags), and lets it go.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_fua_Stick)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(ptr, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_FIXED(xofs, 2);
	ACTION_PARAM_FIXED(yofs, 3);
	ACTION_PARAM_FIXED(zofs, 4);

	// [MGOOOOOO] The server decides a stick and tells its clients.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	ACTION_SET_RESULT(zx::sticky::StickTo(self, COPY_AAPTR(self, ptr), flags, FIXED2DBL(xofs), FIXED2DBL(yofs), FIXED2DBL(zofs)));
}

DEFINE_ACTION_FUNCTION(AActor, A_fua_Unstick)
{
	// [MGOOOOOO] The server decides a release and tells its clients.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	ACTION_SET_RESULT(zx::sticky::Unstick(self));
}

//===========================================================================
//
// A_fua_SetAnimSpeed
//
// [Doruk-Aksoy] features/subtic: sets the speed an actor, or a weapon it holds, plays a phase's frames at ("*" for every phase), 1 to clear it.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_fua_SetAnimSpeed)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_STRING(phase, 0);
	ACTION_PARAM_FLOAT(speed, 1);
	ACTION_PARAM_INT(ptr, 2);
	ACTION_PARAM_CLASS(weapon, 3);

	AActor *target = zx::subtic::AnimSpeedTarget(COPY_AAPTR(self, ptr), weapon);
	ACTION_SET_RESULT(target != NULL && zx::subtic::SetActorSpeed(target, phase, speed));
}

//===========================================================================
//
// A_fua_SetMinAnimTics
//
// [Doruk-Aksoy] features/subtic: sets the shortest run a speed may make of an actor's, or a held weapon's, phase ("*" for every phase), negative to clear it.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_fua_SetMinAnimTics)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_STRING(phase, 0);
	ACTION_PARAM_FLOAT(tics, 1);
	ACTION_PARAM_INT(ptr, 2);
	ACTION_PARAM_CLASS(weapon, 3);

	AActor *target = zx::subtic::AnimSpeedTarget(COPY_AAPTR(self, ptr), weapon);
	ACTION_SET_RESULT(target != NULL && zx::subtic::SetActorMinTics(target, phase, zx::subtic::ComputeOwnMinTicsFromTics(tics)));
}

//===========================================================================
//
// A_fua_DieFromSpawn
//
// [Doruk-Aksoy] features/udmf-keys: UZDoom's DieFromSpawn, a map thing placed dead killed with no source once the level is up.
//
//===========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_fua_DieFromSpawn)
{
	// [Doruk-Aksoy] The server kills it and its Die tells the clients.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	self->Die(NULL, NULL);
}

//===========================================================================
//
// A_FadeIn
//
// Fades the actor in
//
//===========================================================================
// [rc4l] uzdoom@08570ec48
enum FadeFlags
{
	FTF_REMOVE =	1 << 0,
	FTF_CLAMP =		1 << 1,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FadeIn)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FIXED(reduce, 0);
	ACTION_PARAM_INT(flags, 1);

	// [BB] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	if (reduce == 0)
	{
		reduce = FRACUNIT/10;
	}

	// [BB] If the RenderStyle is changed, we have to inform the clients.
	const bool renderStyleChanged = !!( self->RenderStyle.Flags & STYLEF_Alpha1 );

	self->RenderStyle.Flags &= ~STYLEF_Alpha1;
	self->alpha += reduce;

	// [BB] Inform the clients about the alpha change and possibly about RenderStyle.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
	{
		if ( renderStyleChanged )
			SERVERCOMMANDS_SetThingProperty( self, APROP_RenderStyle );
		zx::netreplication::SendFadedAlpha( self );
	}

	// [rc4l] uzdoom@08570ec48: FTF_CLAMP pins alpha at 1.0, FTF_REMOVE destroys once opaque.
	// Placed after the broadcast above so clients are told the final alpha before the actor goes.
	if (self->alpha >= (FRACUNIT * 1))
	{
		if (flags & FTF_CLAMP)
			self->alpha = (FRACUNIT * 1);
		if (flags & FTF_REMOVE)
		{
			// [rc4l] Same guard the other A_Fade* carry: never delete a live player body.
			if ( self->player && ( self->player->mo == self ) )
			{
				Printf ( PRINT_BOLD, "Warning: A_FadeIn may not delete player bodies that are still associated to a player!\n" );
				return;
			}
			if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
				SERVERCOMMANDS_DestroyThing( self );
			self->HideOrDestroyIfSafe ();
		}
	}
}

//===========================================================================
//
// A_FadeOut
//
// fades the actor out and destroys it when done
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FadeOut)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FIXED(reduce, 0);
	ACTION_PARAM_INT(flags, 1);	// [rc4l] uzdoom@08570ec48: was `bool remove`; FTF_REMOVE is bit 0, so the old true/false still means the same thing

	// [BB] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	if (reduce == 0)
	{
		reduce = FRACUNIT/10;
	}
	// [BB] If the RenderStyle is changed, we have to inform the clients.
	const bool renderStyleChanged = !!( self->RenderStyle.Flags & STYLEF_Alpha1 );

	self->RenderStyle.Flags &= ~STYLEF_Alpha1;
	self->alpha -= reduce;

	// [BB] Inform the clients about the alpha change and possibly about RenderStyle.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
	{
		if ( renderStyleChanged )
			SERVERCOMMANDS_SetThingProperty( self, APROP_RenderStyle );
		zx::netreplication::SendFadedAlpha( self );
	}

	// [BB] Only destroy the actor if it's not needed for a map reset. Otherwise just hide it.
	if (self->alpha <= 0 && (flags & FTF_CLAMP))
		self->alpha = 0;
	if (self->alpha <= 0 && (flags & FTF_REMOVE))
	{
		// [BB] Deleting player bodies is a very bad idea.
		if ( self->player && ( self->player->mo == self ) )
		{
			Printf ( PRINT_BOLD, "Warning: A_FadeOut may not delete player bodies that are still associated to a player!\n" );
			return;
		}

		// [BB] Tell clients to destroy the actor.
		if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
			SERVERCOMMANDS_DestroyThing( self );

		self->HideOrDestroyIfSafe ();
	}
}

//===========================================================================
//
// A_FadeTo
//
// fades the actor to a specified transparency by a specified amount and
// destroys it if so desired
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FadeTo)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_FIXED(target, 0);
	ACTION_PARAM_FIXED(amount, 1);
	ACTION_PARAM_INT(flags, 2);	// [rc4l] uzdoom@08570ec48

	// [EP] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	// [EP] Store the old values of alpha and renderstyle for bandwidth.
	BYTE oldrenderstyleflags = self->RenderStyle.Flags;
	fixed_t oldalpha = self->alpha;

	self->RenderStyle.Flags &= ~STYLEF_Alpha1;

	if (self->alpha > target)
	{
		self->alpha -= amount;

		if (self->alpha < target)
		{
			self->alpha = target;
		}
	}
	else if (self->alpha < target)
	{
		self->alpha += amount;

		if (self->alpha > target)
		{
			self->alpha = target;
		}
	}

	// [EP] Inform the clients about possible alpha and renderstyle changes.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
	{
		if ( self->RenderStyle.Flags != oldrenderstyleflags )
			SERVERCOMMANDS_SetThingProperty( self, APROP_RenderStyle );
		if ( self->alpha != oldalpha )
			zx::netreplication::SendFadedAlpha( self );
	}

	// [EP] Only destroy the actor if it's not needed for a map reset. Otherwise just hide it.
	if (flags & FTF_CLAMP)
	{
		if (self->alpha > (FRACUNIT * 1))
			self->alpha = (FRACUNIT * 1);
		else if (self->alpha < 0)
			self->alpha = 0;
	}
	if (self->alpha == target && (flags & FTF_REMOVE))
	{
		// [EP] Deleting player bodies is a very bad idea.
		if ( self->player && ( self->player->mo == self ) )
		{
			Printf ( PRINT_BOLD, "Warning: A_FadeTo may not delete player bodies that are still associated to a player!\n" );
			return;
		}

		// [EP] Tell clients to destroy the actor.
		if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( self ) == false ))
			SERVERCOMMANDS_DestroyThing( self );

		self->HideOrDestroyIfSafe();
	}
}

//===========================================================================
//
// A_Scale(float scalex, optional float scaley)
//
// Scales the actor's graphics. If scaley is 0, use scalex.
//
//===========================================================================
static void SetActorScale(AActor *ref, fixed_t scalex, fixed_t scaley);

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetScale)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_DOUBLE(scalex, 0);
	ACTION_PARAM_DOUBLE(scaley, 1);
	ACTION_PARAM_INT(ptr, 2);	// [rc4l] uzdoom@19b43d475
	ACTION_PARAM_BOOL(usezero, 3);	// [Doruk-Aksoy] uzdoom@62afe5f0a9: a vertical 0 kept rather than taken from scalex

	// [rc4l] uzdoom@19b43d475 -- `ref` is the actor actually acted on, so the Zandronum
	// gate and broadcast below follow it rather than self; COPY_AAPTR must therefore run
	// before the client guard, or a client could mutate an actor the server owns.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	const double scaleY = zx::decorateuzdoom::ComputeSetScaleY(scalex, scaley, usezero);
	SetActorScale(ref, FLOAT2FIXED(scalex), FLOAT2FIXED(scaleY));
	zx::decorateuzdoom::KeepExactWrite(ref, zx::decorateblocks::kNativeFieldScaleX, scalex);
	zx::decorateuzdoom::KeepExactWrite(ref, zx::decorateblocks::kNativeFieldScaleY, scaleY);
}

// [Doruk-Aksoy] A_SetScale's write of ref's scale, set on the server (or an actor of this client's own) and sent when it changed.
static void SetActorScale(AActor *ref, fixed_t scalex, fixed_t scaley)
{
	// [EP] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( ref ) )
		return;

	// [EP] Save the previous scale values.
	fixed_t savedScaleX = ref->scaleX;
	fixed_t savedScaleY = ref->scaleY;

	ref->scaleX = scalex;
	ref->scaleY = scaley;

	// [EP] Tell the clients to change the scale if anything changed.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( ref ) == false ))
	{
		unsigned int scaleFlags = 0;
		if ( savedScaleX != ref->scaleX )
			scaleFlags |= ACTORSCALE_X;
		if ( savedScaleY != ref->scaleY )
			scaleFlags |= ACTORSCALE_Y;

		if ( scaleFlags != 0 )
			SERVERCOMMANDS_SetThingScale( ref, scaleFlags );
	}
}

//===========================================================================
//
// A_SetMass(int mass)
//
// Sets the actor's mass.
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetMass)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(mass, 0);

	self->Mass = mass;
}

//===========================================================================
//
// A_SetSize(float newradius = -1, float newheight = -1, bool testpos = false)
//
// Changes the actor's radius and/or height at runtime. A negative value keeps
// the current dimension. When testpos is true the change is reverted if the
// actor no longer fits at its current position.
//
// [ZandroX] Ported from GZDoom/UZDoom's A_SetSize:
// https://github.com/UZDoom/UZDoom/blob/master/src/playsim/p_actionfunctions.cpp
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSize)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_FIXED(newradius, 0);
	ACTION_PARAM_FIXED(newheight, 1);
	ACTION_PARAM_BOOL(testpos, 2);

	// [ZandroX] Server-authoritative: pure clients wait for the SetThingSize
	// broadcast, but the local player's own (client-handled) pawn still applies
	// the change locally so movement prediction uses the new size.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	// [ZandroX] A negative argument means "keep the current dimension".
	newradius = ActorResize::ComputeResolvedDimension( newradius, self->radius );
	newheight = ActorResize::ComputeResolvedDimension( newheight, self->height );

	// [Doruk-Aksoy] Through ResizeActor, which tells the clients what changed, as fua_SetActorSize and APROP_Radius/Height do.
	ACTION_SET_RESULT( zx::actorresize::ResizeActor( self, newradius, newheight, testpos ));
}

//===========================================================================
//
// A_SetHitSize(float hitradius = -1, float hitheight = -1, int hitsides = -1)
//
// Changes the actor's attack extent (HitRadius / HitHeight) at runtime. A
// negative value keeps the current dimension; 0 clears it so the extent falls
// back to the physical radius/height.
//
// [ZandroX] The attack extent is server-authoritative (see AActor::SetHitSize),
// so -- like the HitRadius/HitHeight DECORATE properties -- it is not broadcast.
//
// [MGOOOOOO] features/hitshape: hitsides sets fua_HitSides the same way, -1 keeping it and 0 returning to the box.
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetHitSize)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_FIXED(hitradius, 0);
	ACTION_PARAM_FIXED(hitheight, 1);
	ACTION_PARAM_INT(hitsides, 2);

	// [ZandroX] Server-authoritative: pure clients keep the class default.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	// [ZandroX] A negative argument means "keep the current dimension".
	hitradius = ActorResize::ComputeResolvedDimension( hitradius, self->projectilepassradius );
	hitheight = ActorResize::ComputeResolvedDimension( hitheight, self->projectilepassheight );

	self->SetHitSize( hitradius, hitheight );
	if ( hitsides >= 0 )
		self->SetHitSides( hitsides );
}

//===========================================================================
//
// A_SetFloatBobPhase
//
// Changes the FloatBobPhase of the actor.
//
//===========================================================================

// [rc4l] uzdoom@643d37ab7
//===========================================================================
//
// A_QuakeEx
//
// Extended version of A_Quake. Takes individual axis into account and can
// take a flag.
//===========================================================================

// [rc4l] uzdoom@7050d0322, settled by uzdoom@2827c13d0
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_QuakeEx)
{
	ACTION_PARAM_START(18);	// [rc4l] uzdoom@dca5f0e90..e29b8b209 -- QF_WAVE wave speeds
	// [Doruk-Aksoy] uzdoom@62afe5f0a9's double intensities and radii, and the falloff, high point, roll, multipliers and damage (features/quake).
	ACTION_PARAM_DOUBLE(intensityX, 0);
	ACTION_PARAM_DOUBLE(intensityY, 1);
	ACTION_PARAM_DOUBLE(intensityZ, 2);
	ACTION_PARAM_INT(duration, 3);
	ACTION_PARAM_DOUBLE(damrad, 4);
	ACTION_PARAM_DOUBLE(tremrad, 5);
	ACTION_PARAM_SOUND(sound, 6);
	ACTION_PARAM_INT(flags, 7);
	ACTION_PARAM_DOUBLE(mulWaveX, 8);
	ACTION_PARAM_DOUBLE(mulWaveY, 9);
	ACTION_PARAM_DOUBLE(mulWaveZ, 10);
	ACTION_PARAM_DOUBLE(falloff, 11);
	ACTION_PARAM_INT(highpoint, 12);
	ACTION_PARAM_DOUBLE(rollIntensity, 13);
	ACTION_PARAM_DOUBLE(rollWave, 14);
	ACTION_PARAM_DOUBLE(damageMultiplier, 15);
	ACTION_PARAM_DOUBLE(thrustMultiplier, 16);
	ACTION_PARAM_INT(damage, 17);
	P_StartQuakeXYZ(self, 0, intensityX, intensityY, intensityZ, duration, damrad, tremrad, sound, flags, mulWaveX, mulWaveY, mulWaveZ,
		falloff, highpoint, rollIntensity, rollWave, damageMultiplier, thrustMultiplier, damage);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetFloatBobPhase)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(bob, 0);

	//Respect float bob phase limits.
	if (self && (bob >= 0 && bob <= 63))
		self->FloatBobPhase = bob;
}

//===========================================================================
// A_SetHealth
//
// Changes the health of the actor.
// Takes a pointer as well.
//===========================================================================

// [rc4l] uzdoom@4fd87a1ce
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetHealth)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(health, 0);
	ACTION_PARAM_INT(ptr, 1);

	AActor *mobj = COPY_AAPTR(self, ptr);

	if (!mobj)
	{
		return;
	}

	// [rc4l] Health is server-authoritative: a client must not set it itself or it will fight
	// the server's value. The broadcasts below are what actually move it to the clients.
	if ( NETWORK_InClientMode() )
		return;

	player_t *player = mobj->player;
	if (player)
	{
		if (health <= 0)
			player->mo->health = mobj->health = player->health = 1; //Copied from the buddha cheat.
		else
			player->mo->health = mobj->health = player->health = health;

		// [rc4l] Tell the clients about the new health.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetPlayerHealth( player - players );
	}
	else if (mobj)
	{
		if (health <= 0)
			mobj->health = 1;
		else
			mobj->health = health;

		// [rc4l] Tell the clients about the new health.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetThingHealth( mobj );
	}
}

//===========================================================================
// A_ResetHealth
//
// Resets the actor's health to its default.
// Takes a pointer as well.
//===========================================================================

// [rc4l] uzdoom@19b43d475, with uzdoom@d1cca79c3's SpawnHealth() folded in -- d1cca79c3 lands
// three days later and only replaces GetDefault()->health with SpawnHealth(), which also honours
// the actor's max-health modifiers. Taking the settled form rather than the value it replaced.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ResetHealth)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(ptr, 0);

	AActor *mobj = COPY_AAPTR(self, ptr);

	if (!mobj)
	{
		return;
	}

	// [rc4l] Server-authoritative, as with A_SetHealth.
	if ( NETWORK_InClientMode() )
		return;

	player_t *player = mobj->player;
	if (player && (player->mo->health > 0))
	{
		player->health = player->mo->health = player->mo->GetDefault()->health; //Copied from the resurrect cheat.

		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetPlayerHealth( player - players );
	}
	else if (mobj && (mobj->health > 0))
	{
		mobj->health = mobj->SpawnHealth();

		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetThingHealth( mobj );
	}
}

//===========================================================================
//
// A_SetRipperLevel(int level)
// A_SetRipMin(int minimum)
// A_SetRipMax(int maximum)
//
// [MGOOOOOO] Ported from uzdoom@cc166593e86ec132f92f83283c651135d49686a3: the three
// tiered-ripping setters in upstream's actors/actor.zs. Only the semantics are taken --
// these are native DECORATE codepointers here and pull in no VM surface, so the insulation
// policy is not touched. A_SetRipperLevel sets a projectile's rip tier; A_SetRipMin and
// A_SetRipMax set a victim's resistance window.
//
// These are inputs to a server-authoritative decision (PIT_CheckThing's rip path runs
// its damage on the server only), so -- like the HitRadius properties above -- they are
// not broadcast.
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetRipperLevel)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(level, 0);

	self->SetExt(&ZxActorExt::RipperLevel, level);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetRipMin)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(minimum, 0);

	self->SetExt(&ZxActorExt::RipLevelMin, minimum);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetRipMax)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(maximum, 0);

	self->SetExt(&ZxActorExt::RipLevelMax, maximum);
}

//===========================================================================
//
// A_ResetRipCounters
//
// [MGOOOOOO] Refills this projectile's rip budgets: clears the damage/hit totals and
// forgets every victim it has already ripped, so RipperCount starts over on all of them.
// Lets a ripper "recharge" from its own state machine instead of needing ACS.
//
//===========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_ResetRipCounters)
{
	self->ResetRipCounters();
}

//===========================================================================
//
// A_SpawnDebris
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnDebris)
{
	int i;
	AActor * mo;

	ACTION_PARAM_START(4);
	ACTION_PARAM_CLASS(debris, 0);
	ACTION_PARAM_BOOL(transfer_translation, 1);
	ACTION_PARAM_FIXED(mult_h, 2);
	ACTION_PARAM_FIXED(mult_v, 3);

	if (debris == NULL) return;

	// [BB] Should the actor not be spawned, taking in account client side only actors?
	if ( NETWORK_ShouldActorNotBeSpawned ( self, debris ) )
		return;

	// only positive values make sense here
	if (mult_v<=0) mult_v=FRACUNIT;
	if (mult_h<=0) mult_h=FRACUNIT;
	
	for (i = 0; i < GetDefaultByType(debris)->health; i++)
	{
		mo = P_SpawnBeside(self, debris, self->x+((pr_spawndebris()-128)<<12),
			self->y + ((pr_spawndebris()-128)<<12), 
			self->z + (pr_spawndebris()*self->height/256+self->GetBobOffset()), ALLOW_REPLACE);
		if (mo)
		{
			// [BB]
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SpawnThing( mo );
			else if ( NETWORK_InClientMode() )
				mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;

			if (transfer_translation)
			{
				mo->Translation = self->Translation;

				// [BB]
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SetThingTranslation( mo );
			}
			if (i < mo->GetClass()->ActorInfo->NumOwnedStates)
			{
				// [BB]
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SetThingFrame( mo, mo->GetClass()->ActorInfo->OwnedStates + i );

				mo->SetState(mo->GetClass()->ActorInfo->OwnedStates + i);
			}
			mo->velz = FixedMul(mult_v, ((pr_spawndebris()&7)+5)*FRACUNIT);
			mo->velx = FixedMul(mult_h, pr_spawndebris.Random2()<<(FRACBITS-6));
			mo->vely = FixedMul(mult_h, pr_spawndebris.Random2()<<(FRACBITS-6));

			// [BB]
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_MoveThing( self, CM_VELX|CM_VELY|CM_VELZ );
		}
	}
}


//===========================================================================
//
// A_CheckSight
// jumps if no player can see this actor
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckSight)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckIfSeen(self))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);	// [BB] Inform the clients about the jump.
}

// [Doruk-Aksoy] UZDoom's CheckIfSeen: true when no player sees self, A_CheckSight's jump.
bool zx::decorateuzdoom::CheckIfSeen(AActor *self)
{
	// [BB] If this is a CLIENTSIDEONLY actor, a client only checks whether the consoleplayer sees it.
	// [Dusk] If the actor does NOT have CLIENTSIDEONLY, the client does nothing.
	if ( NETWORK_InClientMode() )
	{
		return ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) &&
			!P_CheckSight( players[consoleplayer].camera, self, SF_IGNOREVISIBILITY );
	}
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (playeringame[i])
		{
			// [TP] Spectators do not count.
			if (players[i].bSpectating)
				continue;

			// Always check sight from each player.
			if (P_CheckSight(players[i].mo, self, SF_IGNOREVISIBILITY))
			{
				return false;
			}
			// If a player is viewing from a non-player, then check that too.
			if (players[i].camera != NULL && players[i].camera->player == NULL &&
				P_CheckSight(players[i].camera, self, SF_IGNOREVISIBILITY))
			{
				return false;
			}
		}
	}
	return true;
}

//===========================================================================
//
// A_CheckSightOrRange
// Jumps if this actor is out of range of all players *and* out of sight.
// Useful for maps with many multi-actor special effects.
//
//===========================================================================
static bool DoCheckSightOrRange(AActor *self, AActor *camera, double range, bool twodi)	// [rc4l] uzdoom@ba3988290
{
	if (camera == NULL)
	{
		return false;
	}
	// Check distance first, since it's cheaper than checking sight.
	const fixedvec2 fromcam = camera->Vec2To(self);
	double dx = (double)fromcam.x;
	double dy = (double)fromcam.y;
	double dz;
	fixed_t eyez = zx::reversegravity::SightZ (camera);	// same eye height as P_CheckSight
	if (eyez > self->z + self->height)
	{
		dz = (double)(self->z + self->height - eyez);
	}
	else if (eyez < self->z)
	{
		dz = (double)(self->z - eyez);
	}
	else
	{
		dz = 0;
	}
	// [rc4l] uzdoom@ba3988290 -- twodi drops the height term, so the check is a flat 2D radius.
	double distance = (dx * dx) + (dy * dy) + (twodi == 0 ? (dz * dz) : 0);
	if (distance <= range)
	{ // Within range
		return true;
	}

	// Now check LOS.
	if (P_CheckSight(camera, self, SF_IGNOREVISIBILITY))
	{ // Visible
		return true;
	}
	return false;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckSightOrRange)
{
	ACTION_PARAM_START(3);
	double range = EvalExpressionF(ParameterIndex+0, self);
	ACTION_PARAM_STATE(jump, 1);
	ACTION_PARAM_BOOL(twodi, 2);	// [rc4l] uzdoom@ba3988290

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckSightOrRange(self, range, twodi))
		ACTION_JUMP(jump, 0);	// [BB] This is hopefully okay.
}

// [Doruk-Aksoy] Whether no player, nor a non-player camera a player views from, passes near: A_CheckSightOrRange's and A_CheckRange's jump.
static bool NoPlayerNear(AActor *self, double range, bool twodi, bool (*near)(AActor *, AActor *, double, bool))
{
	range = (double)(range * range * (double(FRACUNIT) * double(FRACUNIT)));		// no need for square roots
	for (int i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i])
		{
			// [Doruk-Aksoy] Always check from each player as this machine draws it, a remote player's mirror, which its pawn only follows once a tic.
			if (near(self, zx::netsnapshot::DrawnPlayerActor(i), range, twodi))
			{
				return false;
			}
			// If a player is viewing from a non-player, check that too.
			if (players[i].camera != NULL && players[i].camera->player == NULL &&
				near(self, players[i].camera, range, twodi))
			{
				return false;
			}
		}
	}
	return true;
}

bool zx::decorateuzdoom::CheckSightOrRange(AActor *self, double range, bool twodi)
{
	return NoPlayerNear(self, range, twodi, DoCheckSightOrRange);
}

//===========================================================================
//
// A_CheckRange
// Jumps if this actor is out of range of all players.
//
//===========================================================================
static bool DoCheckRange(AActor *self, AActor *camera, double range, bool twodi)
{
	if (camera == NULL)
	{
		return false;
	}
	// Check distance first, since it's cheaper than checking sight.
	const fixedvec2 fromcam = camera->Vec2To(self);
	double dx = (double)fromcam.x;
	double dy = (double)fromcam.y;
	double dz;
	fixed_t eyez = zx::reversegravity::SightZ (camera);	// same eye height as P_CheckSight
	if (twodi){	// [rc4l] two_dimension: measure the horizontal distance only, ignoring height.
		dz = 0;
	}
	else if (eyez > self->z + self->height){
		dz = (double)(self->z + self->height - eyez);
	}
	else if (eyez < self->z){
		dz = (double)(self->z - eyez);
	}
	else{
		dz = 0;
	}
	if ((dx*dx) + (dy*dy) + (dz*dz) <= range){
		// Within range
		return true;
	}
	return false;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckRange)
{
	ACTION_PARAM_START(3);
	double range = EvalExpressionF(ParameterIndex+0, self);
	ACTION_PARAM_STATE(jump, 1);
	ACTION_PARAM_BOOL(twodi, 2);	// [rc4l] two_dimension: measure horizontal distance only (uzdoom checks.zs A_CheckRange)

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckRange(self, range, twodi))
		ACTION_JUMP(jump, 0);	// [BB] Let's hope that the clients know enough.
}

bool zx::decorateuzdoom::CheckRange(AActor *self, double range, bool twodi)
{
	return NoPlayerNear(self, range, twodi, DoCheckRange);
}


//===========================================================================
//
// Inventory drop
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DropInventory)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_CLASS(drop, 0);
	ACTION_PARAM_INT(amount, 1);

	// [BC] This is handled server-side.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (drop)
	{
		AInventory * inv = self->FindInventory(drop);
		if (inv)
		{
			self->DropInventory(inv, amount);
		}
	}
}

//==========================================================================
//
// [Doruk-Aksoy] A_CopySpriteFrame(from, to, flags), as UZDoom's: the server copies and sends the result.
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CopySpriteFrame)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(from, 0);
	ACTION_PARAM_INT(to, 1);
	ACTION_PARAM_INT(flags, 2);

	ACTION_SET_RESULT(false);
	if ( zx::net::InClientMode() && ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
		return;

	AActor *copyfrom = COPY_AAPTR(self, from);
	AActor *copyto = COPY_AAPTR(self, to);
	const SpriteFrameCopy copy = ComputeCopySpriteFrame(copyfrom != NULL, copyto != NULL, copyfrom == copyto, flags);
	if (!copy.copies)
		return;

	if (copy.sprite) copyto->sprite = copyfrom->sprite;
	if (copy.frame) copyto->frame = copyfrom->frame;
	zx::netreplication::SendCopiedLook( copyto, copyto == self );
	ACTION_SET_RESULT(true);
}

//==========================================================================
//
// [Doruk-Aksoy] A_SprayDecal(name, dist), as far as UZDoom's DECORATE reaches; each machine marks its own walls, a server none.
//
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SprayDecal)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STRING(name, 0);
	ACTION_PARAM_FIXED(dist, 1);

	zx::decals::MarkActorSpray(self, name, dist);
}

//===========================================================================
//
// A_SpawnParticle
//
//===========================================================================

// [Doruk-Aksoy] Ported from uzdoom@c099cd4581 and uzdoom@f787056198: each client spawns the particle as it runs the state, and a server, which draws nothing, spawns none.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnParticle)
{
	ACTION_PARAM_START(17);
	ACTION_PARAM_COLOR(color, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(lifetime, 2);
	ACTION_PARAM_DOUBLE(size, 3);
	ACTION_PARAM_DOUBLE(angle, 4);

	zx::acsparity::ActorParticleArgs args;
	args.color = color;
	args.flags = flags;
	args.lifetime = lifetime;
	args.size = size;
	args.angle = angle;
	for (int k = 0; k < 3; k++)
	{
		args.off[k] = EvalExpressionF(ParameterIndex + 5 + k, self);
		args.vel[k] = EvalExpressionF(ParameterIndex + 8 + k, self);
		args.acc[k] = EvalExpressionF(ParameterIndex + 11 + k, self);
	}
	args.startalpha = EvalExpressionF(ParameterIndex + 14, self);
	args.fadestep = EvalExpressionF(ParameterIndex + 15, self);
	args.sizestep = EvalExpressionF(ParameterIndex + 16, self);

	if (NETWORK_GetState() == NETSTATE_SERVER)
		return;
	const zx::acsparity::ParticleSpawn spawn = zx::acsparity::ComputeActorParticle(args, ANGLE2DBL(self->angle));
	particle_t *particle = spawn.spawn ? P_SpawnAcsParticle(spawn) : NULL;
	if (particle == NULL)
		return;
	particle->x += self->x;
	particle->y += self->y;
	P_PortalOffset(self->x, self->y, particle->x, particle->y);
	particle->z += self->z + self->GetBobOffset();
}


//===========================================================================
//
// A_SetBlend
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetBlend)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_COLOR(color, 0);
	ACTION_PARAM_FLOAT(alpha, 1);
	ACTION_PARAM_INT(tics, 2);
	ACTION_PARAM_COLOR(color2, 3);
	ACTION_PARAM_FLOAT(alpha2, 4);

	if (color == MAKEARGB(255,255,255,255)) color=0;
	if (color2 == MAKEARGB(255,255,255,255)) color2=0;
	// [Doruk-Aksoy] Zandronum's fade out keeps its colour; UZDoom's fades to black, which only a fade to an alpha of its own does here.
	if (ComputeBlendKeepsFirstColor(color2.a, alpha2))
		color2 = color;

	// [Doruk-Aksoy] uzdoom@fa0082aef6fcb4aa84bb8bb2b8028ed47b1030e2: a second alpha fades in or between, and the fade ends clear.
	new DFlashFader(color.r/255.0f, color.g/255.0f, color.b/255.0f, alpha,
					color2.r/255.0f, color2.g/255.0f, color2.b/255.0f, alpha2,
					(float)tics/TICRATE, self, true);
}

//===========================================================================
//
// [Doruk-Aksoy] A_SetMugshotState(name), uzdoom@fb3d4bd42a7b46d0652c87a0cde7b0c641d095bd: the mugshot
// of whoever views from this actor, which the server sends them.
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetMugshotState)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STRING(name, 0);

	if ( zx::net::InClientMode() && ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
		return;

	zx::decorateuzdoom::SetMugShotState(self, name, true);
}


//===========================================================================
//
// A_JumpIf
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIf)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_BOOL(expression, 0);
	ACTION_PARAM_STATE(jump, 1);

	// [BC] Don't jump here in client mode.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (expression) ACTION_JUMP(jump, CLIENTUPDATE_FRAME);	// [BC] It's probably not good to do this client-side.
}

//===========================================================================
//
// A_Kill*(damagetype, int flags)
//
// [rc4l] uzdoom@0735cb955 + e025f4090: the five A_Kill* functions share one DoKill helper
// and take a flags word. Landed as the settled form rather than replaying the intermediate
// states, since the consolidation rewrites what the first commit adds.
//
// [rc4l] uzdoom@5a472e815 -> 2c7a3f2eb -> f2551dced, settled form. A_Damage/Kill/Remove may be
// narrowed by class OR by species, and either test may be inverted with the EX* flags.
static bool DoCheckSpecies(AActor *mo, FName filterSpecies, bool exclude)
{
	// [rc4l] uzdoom@19cea0f62 -- GetSpecies() resolves the inherited species; reading mo->Species
	// directly missed it. The old "mo->Species == NAME_None" early-true also made a speciesless
	// actor satisfy every filter, including an exclude one.
	FName actorSpecies = mo->GetSpecies();
	if (filterSpecies == NAME_None) return true;
	return exclude ? (actorSpecies != filterSpecies) : (actorSpecies == filterSpecies);
}

static bool DoCheckClass(AActor *mo, const PClass *filterClass, bool exclude)
{
	const PClass *actorClass = mo->GetClass();
	if (filterClass == NULL) return true;
	return exclude ? (actorClass != filterClass) : (actorClass == filterClass);
}

//===========================================================================
enum KILS
{
	KILS_FOILINVUL =	1 << 0,
	KILS_KILLMISSILES = 1 << 1,
	KILS_NOMONSTERS =	1 << 2,
	KILS_FOILBUDDHA =	1 << 3,	// [rc4l] uzdoom@a19620968
	KILS_EXFILTER	=	1 << 4,	// [rc4l] uzdoom@5a472e815
	KILS_EXSPECIES	=	1 << 5,
	KILS_EITHER		=	1 << 6,	// [rc4l] uzdoom@f2551dced
};

static void DoKill(AActor *killtarget, AActor *inflictor, AActor *source, FName damagetype, int flags, const PClass *filter, FName species)
{
	// [rc4l] uzdoom@5a472e815 / f2551dced
	bool filterpass = DoCheckClass(killtarget, filter, (flags & KILS_EXFILTER) ? true : false),
		speciespass = DoCheckSpecies(killtarget, species, (flags & KILS_EXSPECIES) ? true : false);
	if (!((flags & KILS_EITHER) ? (filterpass || speciespass) : (filterpass && speciespass)))
		return;

	// [rc4l] uzdoom@a19620968 folds the per-flag P_DamageMobj calls into one accumulated
	// dmgFlags. THREE DEFECTS in that commit are deliberately not reproduced here: it wrote
	// `if (KILS_FOILINVUL)` and `if (KILS_FOILBUDDHA)` without `flags &`, so both tested a
	// non-zero constant and A_Kill* ALWAYS foiled invulnerability and buddha regardless of
	// what the modder passed; and it checked `flags2 & MF7_BUDDHA`, the wrong flags word.
	int dmgFlags = DMG_NO_ARMOR | DMG_NO_FACTOR;

	if (flags & KILS_FOILINVUL)
		dmgFlags |= DMG_FOILINVUL;
	if (flags & KILS_FOILBUDDHA)
		dmgFlags |= DMG_FOILBUDDHA;

	if ((killtarget->flags & MF_MISSILE) && (flags & KILS_KILLMISSILES))
	{
		//[MC] Now that missiles can set masters, lets put in a check to properly destroy projectiles. BUT FIRST! New feature~!
		//Check to see if it's invulnerable. Disregarded if foilinvul is on, but never works on a missile with NODAMAGE
		//since that's the whole point of it.
		if ((!(killtarget->flags2 & MF2_INVULNERABLE) || (flags & KILS_FOILINVUL)) &&
			(!(killtarget->flags7 & MF7_BUDDHA) || (flags & KILS_FOILBUDDHA)) && !(killtarget->flags5 & MF5_NODAMAGE))
		{
			// [rc4l] uzdoom@47029a3ef: explode the actor being killed, not the caller's target.
			P_ExplodeMissile(killtarget, NULL, NULL);
		}
	}
	if (!(flags & KILS_NOMONSTERS))
	{
		P_DamageMobj(killtarget, inflictor, source, killtarget->health, damagetype, dmgFlags);
	}
}

//===========================================================================
//
// [Doruk-Aksoy] Who A_Damage* and A_Kill* act on, and each one walking its actors (features/decorate-uzdoom).
//
//===========================================================================

enum ERelatedActors
{
	RELATED_Self,
	RELATED_Target,
	RELATED_Tracer,
	RELATED_Master,
	RELATED_Children,
	RELATED_Siblings,
};

template <class F>
static void ForEachRelated(AActor *self, ERelatedActors related, F act)
{
	switch (related)
	{
	case RELATED_Self: act(self); break;
	case RELATED_Target: if (self->target != NULL) act(self->target); break;
	case RELATED_Tracer: if (self->tracer != NULL) act(self->tracer); break;
	case RELATED_Master: if (self->master != NULL) act(self->master); break;
	case RELATED_Children:
	case RELATED_Siblings:
	{
		if (related == RELATED_Siblings && self->master == NULL)
			break;
		zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
		AActor *mo;
		while ( (mo = it.Next()) )
		{
			if (related == RELATED_Children ? mo->master == self : (mo->master == self->master && mo != self))
				act(mo);
		}
		break;
	}
	}
}

//===========================================================================
//
// A_KillTarget, A_KillTracer, A_KillMaster, A_KillChildren, A_KillSiblings (damagetype, flags, filter, species, src, inflict)
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: src and inflict pick the damage's source and inflictor, self by default.
//
//===========================================================================

static void KillRelated(AActor *self, int ParameterIndex, ERelatedActors related)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_NAME(damagetype, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_CLASS(filter, 2);
	ACTION_PARAM_NAME(species, 3);
	ACTION_PARAM_INT(src, 4);
	ACTION_PARAM_INT(inflict, 5);

	// [BB] This is handled server-side.
	if ( related == RELATED_Siblings && zx::net::InClientMode() && (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ))
		return;

	AActor *source = COPY_AAPTR(self, src);
	AActor *inflictor = COPY_AAPTR(self, inflict);
	ForEachRelated(self, related, [&](AActor *mo) { DoKill(mo, inflictor, source, damagetype, flags, filter, species); });
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_KillTarget) { KillRelated(self, ParameterIndex, RELATED_Target); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_KillTracer) { KillRelated(self, ParameterIndex, RELATED_Tracer); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_KillMaster) { KillRelated(self, ParameterIndex, RELATED_Master); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_KillChildren) { KillRelated(self, ParameterIndex, RELATED_Children); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_KillSiblings) { KillRelated(self, ParameterIndex, RELATED_Siblings); }

//===========================================================================
//
// A_CountdownArg
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CountdownArg)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(cnt, 0);
	ACTION_PARAM_STATE(state, 1);

	if (cnt<0 || cnt>=5) return;
	if (!self->args[cnt]--)
	{
		if (self->flags&MF_MISSILE)
		{
			P_ExplodeMissile(self, NULL, NULL);
		}
		else if (self->flags&MF_SHOOTABLE)
		{
			P_DamageMobj (self, NULL, NULL, self->health, NAME_None, DMG_FORCED);
		}
		else
		{
			// can't use "Death" as default parameter with current DECORATE parser.
			if (state == NULL) state = self->FindState(NAME_Death);
			self->SetState(state);
		}
	}

}

//============================================================================
//
// A_Burst
//
//============================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Burst)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_CLASS(chunk, 0);

	int i, numChunks;
	AActor * mo;

	if (chunk == NULL) return;

	self->velx = self->vely = self->velz = 0;
	self->height = self->GetDefault()->height;

	// [RH] In Hexen, this creates a random number of shards (range [24,56])
	// with no relation to the size of the self shattering. I think it should
	// base the number of shards on the size of the dead thing, so bigger
	// things break up into more shards than smaller things.
	// An self with radius 20 and height 64 creates ~40 chunks.
	numChunks = MAX<int> (4, (int)(self->radius>>FRACBITS)*(int)(self->height>>FRACBITS)/32);
	i = (pr_burst.Random2()) % (numChunks/4);
	// [MGOOOOOO] features/net-snapshot: another player's pieces come here as the server's own, by their records.
	for (i = zx::netsnapshot::ServerPlaysPlayerStates(self) ? -1 : MAX (24, numChunks + i); i >= 0; i--)
	{
		mo = P_SpawnBeside(self, chunk,
			self->x + (((pr_burst()-128)*self->radius)>>7),
			self->y + (((pr_burst()-128)*self->radius)>>7),
			self->z + (pr_burst()*self->height/255 + self->GetBobOffset()), ALLOW_REPLACE);

		if (mo)
		{
			mo->velz = FixedDiv(mo->z - self->z, self->height)<<2;
			mo->velx = pr_burst.Random2 () << (FRACBITS-7);
			mo->vely = pr_burst.Random2 () << (FRACBITS-7);
			mo->RenderStyle = self->RenderStyle;
			mo->alpha = self->alpha;
			mo->CopyFriendliness(self, true);
			// [MGOOOOOO] features/net-snapshot: a player's own client bursts its own copy of the body.
			zx::netsnapshot::NoteOwnMade(mo, self->player);
		}
	}

	// [RH] Do some stuff to make this more useful outside Hexen
	if (self->flags4 & MF4_BOSSDEATH)
	{
		CALL_ACTION(A_BossDeath, self);
	}
	A_Unblock(self, true);

	self->Destroy ();
}

//===========================================================================
//
// A_CheckFloor
// [GRB] Jumps if actor is standing on floor
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckFloor)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (self->z <= self->floorz)
	{
		ACTION_JUMP(jump, 0);	// [BC] Clients have floor information.
	}

}

//===========================================================================
//
// A_CheckCeiling
// [GZ] Totally copied on A_CheckFloor, jumps if actor touches ceiling
//

//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckCeiling)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	ACTION_SET_RESULT(false);
	if (self->z+self->height >= self->ceilingz) // Height needs to be counted
	{
		ACTION_JUMP(jump, 0);	// [BB] Clients have ceiling information.
	}

}

//===========================================================================
//
// A_Stop
// resets all velocity of the actor to 0
//
//===========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_Stop)
{
	self->velx = self->vely = self->velz = 0;
	if (self->player && self->player->mo == self /*&& !(self->player->cheats & CF_PREDICTING)*/)
	{
		self->player->mo->PlayIdle();
		self->player->velx = self->player->vely = 0;
	}
}

static void CheckStopped(AActor *self)
{
	if (self->player != NULL &&
		self->player->mo == self &&
		// [BB] Zandronum handles prediction differently.
		//!(self->player->cheats & CF_PREDICTING) &&
		!(self->velx | self->vely | self->velz))
	{
		self->player->mo->PlayIdle();
		self->player->velx = self->player->vely = 0;
	}
}

//===========================================================================
//
// A_Respawn
//
//===========================================================================

extern void AF_A_RestoreSpecialPosition(DECLARE_PARAMINFO);

enum RS_Flags
{
	RSF_FOG=1,
	RSF_KEEPTARGET=2,
	RSF_TELEFRAG=4,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Respawn)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flags, 0);

	// [EP] Don't let the clients execute it.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	bool oktorespawn = false;

	self->flags |= MF_SOLID;
	self->height = self->GetDefault()->height;
	CALL_ACTION(A_RestoreSpecialPosition, self);

	if (flags & RSF_TELEFRAG)
	{
		// [KS] DIE DIE DIE DIE erm *ahem* =)
		oktorespawn = P_TeleportMove(self, self->x, self->y, self->z, true);
		if (oktorespawn)
		{ // Need to do this over again, since P_TeleportMove() will redo
		  // it with the proper point-on-side calculation.
			self->UnlinkFromWorld();
			self->LinkToWorld(true);
			sector_t *sec = self->Sector;
			self->dropoffz =
			self->floorz = sec->floorplane.ZatPoint(self->x, self->y);
			self->ceilingz = sec->ceilingplane.ZatPoint(self->x, self->y);
			P_FindFloorCeiling(self, FFCF_ONLYSPAWNPOS);
		}
	}
	else
	{
		oktorespawn = P_CheckPosition(self, self->x, self->y, true);
	}

	if (oktorespawn)
	{
		AActor *defs = self->GetDefault();
		self->health = defs->health;

		// [KS] Don't keep target, because it could be self if the monster committed suicide
		//      ...Actually it's better off an option, so you have better control over monster behavior.
		if (!(flags & RSF_KEEPTARGET))
		{
			self->target = NULL;
			self->LastHeard = NULL;
			self->lastenemy = NULL;
		}
		else
		{
			// Don't attack yourself (Re: "Marine targets itself after suicide")
			if (self->target == self) self->target = NULL;
			if (self->lastenemy == self) self->lastenemy = NULL;
		}

		self->flags  = (defs->flags & ~MF_FRIENDLY) | (self->flags & MF_FRIENDLY);
		self->flags2 = defs->flags2;
		self->flags3 = (defs->flags3 & ~(MF3_NOSIGHTCHECK | MF3_HUNTPLAYERS)) | (self->flags3 & (MF3_NOSIGHTCHECK | MF3_HUNTPLAYERS));
		self->flags4 = (defs->flags4 & ~MF4_NOHATEPLAYERS) | (self->flags4 & MF4_NOHATEPLAYERS);
		self->flags5 = defs->flags5;
		// [rc4l] uzdoom@1c500cead: flags6/flags7 were left holding whatever the actor died with.
		self->flags6 = defs->flags6;
		self->flags7 = defs->flags7;
		self->SetState (self->SpawnState);
		self->renderflags &= ~RF_INVISIBLE;

		// [BB] Clients destroy barrels in A_BarrelDestroy, so if we're the server
		// tell them to spawn the barrel. So far this is only tested for barrels and
		// perhaps needs to be rewritten to work for things not using A_BarrelDestroy.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_SpawnThing( self );
			SERVERCOMMANDS_SetThingAngle( self );
			// [BB] Since the clients just spawned this actor again, be sure to remove this flag.
			self ->NetworkFlags &= ~NETFL_DESTROYED_ON_CLIENT;
		}

		if (flags & RSF_FOG)
		{
			AActor *pFog = Spawn<ATeleportFog> (self->x, self->y, self->z + TELEFOGHEIGHT, ALLOW_REPLACE);

			// [BB] If we're the server, tell the clients to spawn the fog.
			if (( NETWORK_GetState( ) == NETSTATE_SERVER )
				&& ( zx::netsnapshot::ClientEffect( pFog, true ) == false ))
				SERVERCOMMANDS_SpawnThing( pFog );
		}
		if (self->CountsAsKill())
		{
			level.total_monsters++;
		}
	}
	else
	{
		self->flags &= ~MF_SOLID;
	}
}


//==========================================================================
//
// A_PlayerSkinCheck
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_PlayerSkinCheck)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_STATE(jump, 0);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (self->player != NULL &&
		skins[self->player->userinfo.GetSkin()].othergame)
	{
		ACTION_JUMP(jump, 0);	// [BC] Clients have skin information.
	}
}

//===========================================================================
//
// A_SetGravity
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetGravity)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_FIXED(val, 0);
	
	self->gravity = clamp<fixed_t> (val, 0, FRACUNIT*10); 
}


// [KS] *** Start of my modifications ***

//===========================================================================
//
// A_ClearTarget
//
//===========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_ClearTarget)
{
	self->target = NULL;
	self->LastHeard = NULL;
	self->lastenemy = NULL;
}

//==========================================================================
//
// A_CheckLOF (state jump, int flags = CRF_AIM_VERT|CRF_AIM_HOR,
//    fixed range = 0, angle angle = 0, angle pitch = 0, 
//    fixed offsetheight = 32, fixed offsetwidth = 0,
//	  int ptr_target = AAPTR_DEFAULT (target) )
//
//==========================================================================

enum CLOF_flags
{
	CLOFF_NOAIM_VERT =			0x1,
	CLOFF_NOAIM_HORZ =			0x2,

	CLOFF_JUMPENEMY =			0x4,
	CLOFF_JUMPFRIEND =			0x8,
	CLOFF_JUMPOBJECT =			0x10,
	CLOFF_JUMPNONHOSTILE =		0x20,

	CLOFF_SKIPENEMY =			0x40,
	CLOFF_SKIPFRIEND =			0x80,
	CLOFF_SKIPOBJECT =			0x100,
	CLOFF_SKIPNONHOSTILE =		0x200,

	CLOFF_MUSTBESHOOTABLE =		0x400,

	CLOFF_SKIPTARGET =			0x800,
	CLOFF_ALLOWNULL =			0x1000,
	CLOFF_CHECKPARTIAL =		0x2000,

	CLOFF_MUSTBEGHOST =			0x4000,
	CLOFF_IGNOREGHOST =			0x8000,
	
	CLOFF_MUSTBESOLID =			0x10000,
	CLOFF_BEYONDTARGET =		0x20000,

	CLOFF_FROMBASE =			0x40000,
	CLOFF_MUL_HEIGHT =			0x80000,
	CLOFF_MUL_WIDTH =			0x100000,

	CLOFF_JUMP_ON_MISS =		0x200000,
	CLOFF_AIM_VERT_NOOFFSET =	0x400000,

	// [rc4l] uzdoom@465d9ab89: point the caller at whatever the trace hit.
	CLOFF_SETTARGET =			0x800000,
	CLOFF_SETMASTER =			0x1000000,
	CLOFF_SETTRACER =			0x2000000,
};

struct LOFData
{
	AActor *Self;
	AActor *Target;
	int Flags;
	bool BadActor;
};

ETraceStatus CheckLOFTraceFunc(FTraceResults &trace, void *userdata)
{
	LOFData *data = (LOFData *)userdata;
	int flags = data->Flags;

	if (trace.HitType != TRACE_HitActor)
	{
		return TRACE_Stop;
	}
	if (trace.Actor == data->Target)
	{
		if (flags & CLOFF_SKIPTARGET)
		{
			if (flags & CLOFF_BEYONDTARGET)
			{
				return TRACE_Skip;
			}
			return TRACE_Abort;
		}
		return TRACE_Stop;
	}
	if (flags & CLOFF_MUSTBESHOOTABLE)
	{ // all shootability checks go here
		if (!(trace.Actor->flags & MF_SHOOTABLE))
		{
			return TRACE_Skip;
		}
		if (trace.Actor->flags2 & MF2_NONSHOOTABLE)
		{
			return TRACE_Skip;
		}
	}
	if ((flags & CLOFF_MUSTBESOLID) && !(trace.Actor->flags & MF_SOLID))
	{
		return TRACE_Skip;
	}
	if (flags & CLOFF_MUSTBEGHOST)
	{
		if (!(trace.Actor->flags3 & MF3_GHOST))
		{
			return TRACE_Skip;
		}
	}
	else if (flags & CLOFF_IGNOREGHOST)
	{
		if (trace.Actor->flags3 & MF3_GHOST)
		{
			return TRACE_Skip;
		}
	}
	if (
			((flags & CLOFF_JUMPENEMY) && data->Self->IsHostile(trace.Actor)) ||
			((flags & CLOFF_JUMPFRIEND) && data->Self->IsFriend(trace.Actor)) ||
			((flags & CLOFF_JUMPOBJECT) && !(trace.Actor->flags3 & MF3_ISMONSTER)) ||
			((flags & CLOFF_JUMPNONHOSTILE) && (trace.Actor->flags3 & MF3_ISMONSTER) && !data->Self->IsHostile(trace.Actor))
		)
	{
		return TRACE_Stop;
	}
	if (
			((flags & CLOFF_SKIPENEMY) && data->Self->IsHostile(trace.Actor)) ||
			((flags & CLOFF_SKIPFRIEND) && data->Self->IsFriend(trace.Actor)) ||
			((flags & CLOFF_SKIPOBJECT) && !(trace.Actor->flags3 & MF3_ISMONSTER)) ||
			((flags & CLOFF_SKIPNONHOSTILE) && (trace.Actor->flags3 & MF3_ISMONSTER) && !data->Self->IsHostile(trace.Actor))
		)
	{
		return TRACE_Skip;
	}
	data->BadActor = true;
	return TRACE_Abort;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckLOF)
{
	// Check line of fire

	/*
		Not accounted for / I don't know how it works: FLOORCLIP
	*/

	ACTION_PARAM_START(10);

	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_FIXED(range, 2);
	ACTION_PARAM_FIXED(minrange, 3);
	ACTION_PARAM_ANGLE(angle, 4);
	ACTION_PARAM_ANGLE(pitch, 5);
	ACTION_PARAM_FIXED(offsetheight, 6);
	ACTION_PARAM_FIXED(offsetwidth, 7);
	ACTION_PARAM_INT(ptr_target, 8);
	ACTION_PARAM_FIXED(offsetforward, 9);	// [Doruk-Aksoy] uzdoom@fb3769a730: like A_SpawnItemEx's x offset, as offsetwidth is its y

	// [EP/BB] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
	    return;

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckLOF(self, flags, range, minrange, angle, pitch, offsetheight, offsetwidth, ptr_target, offsetforward))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME );	// [EP] Since the actor's target is unknown on the client end, we need to send an update.
}

// [Doruk-Aksoy] UZDoom's CheckLOF: A_CheckLOF's jump, setting the pointers its flags name on the way.
bool zx::decorateuzdoom::CheckLOF(AActor *self, int flags, fixed_t range, fixed_t minrange, angle_t angle, angle_t pitch,
	fixed_t offsetheight, fixed_t offsetwidth, int ptr_target, fixed_t offsetforward)
{
	AActor *target;
	fixed_t
		x1, y1, z1,
		vx, vy, vz;
	{
		target = COPY_AAPTR(self, ptr_target == AAPTR_DEFAULT ? AAPTR_TARGET|AAPTR_PLAYER_GETTARGET|AAPTR_NULL : ptr_target); // no player-support by default

		if (flags & CLOFF_MUL_HEIGHT)
		{
			if (self->player != NULL)
			{
				// Synced with hitscan: self->player->mo->height is strangely conscientious about getting the right actor for player
				offsetheight = FixedMul(offsetheight, FixedMul (self->player->mo->height, self->player->crouchfactor));
			}
			else
			{
				offsetheight = FixedMul(offsetheight, self->height);
			}
		}
		if (flags & CLOFF_MUL_WIDTH)
		{
			offsetwidth = FixedMul(self->radius, offsetwidth);
			offsetforward = FixedMul(self->radius, offsetforward);
		}
		
		// [MGOOOOOO] features/reverse-gravity: a half-turned checker's side offset, turn and pitch turn over with it, and its height is measured from its top.
		angle = zx::reversegravity::BodyTurn (self, angle);
		pitch = zx::reversegravity::BodyTurn (self, pitch);
		offsetwidth = zx::reversegravity::BodyAxis (self, offsetwidth);

		x1 = self->x;
		y1 = self->y;
		// [MGOOOOOO] From the feet, or by default from where a hitscan fires.
		z1 = (flags & CLOFF_FROMBASE) ? zx::reversegravity::AttackZ (self, offsetheight) : zx::accurateaim::HitscanZ (self, offsetheight);

		if (target)
		{
			FVector2 xyvec((double)(target->x - x1),(double)( target->y - y1));
			fixed_t distance = P_AproxDistance((fixed_t)xyvec.Length(), target->z - z1);

			if (range && !(flags & CLOFF_CHECKPARTIAL))
			{
				if (distance > range) return false;
			}

			{
				angle_t ang;

				if (flags & CLOFF_NOAIM_HORZ)
				{
					ang = self->angle;
				}
				else ang = R_PointToAngle2 (x1, y1, target->x, target->y);
				
				angle += ang;
				
				ang >>= ANGLETOFINESHIFT;
				x1 += FixedMul(offsetforward, finecosine[ang]) + FixedMul(offsetwidth, finesine[ang]);
				y1 += FixedMul(offsetforward, finesine[ang]) - FixedMul(offsetwidth, finecosine[ang]);
			}

			if (flags & CLOFF_NOAIM_VERT)
			{
				pitch += (angle_t)(self->pitch);
			}
			else if (flags & CLOFF_AIM_VERT_NOOFFSET)
			{
				pitch += R_PointToAngle2 (0,0, (fixed_t)xyvec.Length(), target->z - z1 + zx::reversegravity::BodyAxis (self, offsetheight) + target->height / 2);
			}
			else
			{
				pitch += R_PointToAngle2 (0,0, (fixed_t)xyvec.Length(), target->z - z1 + target->height / 2);
			}
		}
		else if (flags & CLOFF_ALLOWNULL)
		{
			angle += self->angle;
			pitch += (angle_t)(self->pitch);

			angle_t ang = self->angle >> ANGLETOFINESHIFT;
			x1 += FixedMul(offsetforward, finecosine[ang]) + FixedMul(offsetwidth, finesine[ang]);
			y1 += FixedMul(offsetforward, finesine[ang]) - FixedMul(offsetwidth, finecosine[ang]);
		}
		else return false;

		angle >>= ANGLETOFINESHIFT;
		pitch = (0-pitch)>>ANGLETOFINESHIFT;

		vx = FixedMul (finecosine[pitch], finecosine[angle]);
		vy = FixedMul (finecosine[pitch], finesine[angle]);
		vz = -finesine[pitch];
	}

	/* Variable set:

		jump, flags, target
		x1,y1,z1 (trace point of origin)
		vx,vy,vz (trace unit vector)
		range
	*/

	sector_t *sec = P_PointInSector(x1, y1);

	if (range == 0)
	{
		range = (self->player != NULL) ? PLAYERMISSILERANGE : MISSILERANGE;
	}

	FTraceResults trace;
	LOFData lof_data;

	lof_data.Self = self;
	lof_data.Target = target;
	lof_data.Flags = flags;
	lof_data.BadActor = false;

	Trace(x1, y1, z1, sec, vx, vy, vz, range, 0xFFFFFFFF, ML_BLOCKEVERYTHING, self, trace, 0,
		CheckLOFTraceFunc, &lof_data);

	if (trace.HitType == TRACE_HitActor ||
		((flags & CLOFF_JUMP_ON_MISS) && !lof_data.BadActor && trace.HitType != TRACE_HitNone))
	{
		if (minrange > 0 && trace.Distance < minrange)
		{
			return false;
		}
		// [rc4l] uzdoom@465d9ab89: adopt the actor the line of fire found, before jumping.
		if ((trace.HitType == TRACE_HitActor) && (trace.Actor != NULL) && !lof_data.BadActor)
		{
			if (flags & CLOFF_SETTARGET)	self->target = trace.Actor;
			if (flags & CLOFF_SETMASTER)	self->master = trace.Actor;
			if (flags & CLOFF_SETTRACER)	self->tracer = trace.Actor;
		}
		return true;
	}
	return false;
}

//==========================================================================
//
// A_JumpIfTargetInLOS (state label, optional fixed fov, optional int flags,
// optional fixed dist_max, optional fixed dist_close)
//
// Jumps if the actor can see its target, or if the player has a linetarget.
// ProjectileTarget affects how projectiles are treated. If set, it will use
// the target of the projectile for seekers, and ignore the target for
// normal projectiles. If not set, it will use the missile's owner instead
// (the default). ProjectileTarget is now flag JLOSF_PROJECTILE. dist_max
// sets the maximum distance that actor can see, 0 means forever. dist_close
// uses special behavior if certain flags are set, 0 means no checks.
//
//==========================================================================

enum JLOS_flags
{
	JLOSF_PROJECTILE=1,
	JLOSF_NOSIGHT=2,
	JLOSF_CLOSENOFOV=4,
	JLOSF_CLOSENOSIGHT=8,
	JLOSF_CLOSENOJUMP=16,
	JLOSF_DEADNOJUMP=32,
	JLOSF_CHECKMASTER=64,
	JLOSF_TARGETLOS=128,
	JLOSF_FLIPFOV=256,
	JLOSF_ALLYNOJUMP=512,
	JLOSF_COMBATANTONLY=1024,
	JLOSF_NOAUTOAIM=2048,
	JLOSF_CHECKTRACER=4096,	// [rc4l] uzdoom@f54a59fdf
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTargetInLOS)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_ANGLE(fov, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_FIXED(dist_max, 3);
	ACTION_PARAM_FIXED(dist_close, 4);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	// [BB] Since monsters don't have targets on the client end, we need to send an update.
	// If it's not a player, also update the position. Since the client locally ignores the
	// jump, the position of the monster possibly was changed on the client by the monster
	// movement prediction.
	if (zx::decorateuzdoom::CheckIfTargetInLOS(self, fov, flags, dist_max, dist_close))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|( !self->player ? CLIENTUPDATE_POSITION : ClientJumpUpdateFlags::FromInt ( 0 ) ));
}

// [Doruk-Aksoy] UZDoom's CheckIfTargetInLOS: A_JumpIfTargetInLOS's jump.
bool zx::decorateuzdoom::CheckIfTargetInLOS(AActor *self, angle_t fov, int flags, fixed_t dist_max, fixed_t dist_close)
{
	angle_t an;
	AActor *target, *viewport;

	bool doCheckSight;

	if (!self->player)
	{
		if (flags & JLOSF_CHECKMASTER)
		{
			target = self->master;
		}
		// [rc4l] uzdoom@f54a59fdf: JLOSF_CHECKTRACER lets a non-missile follow its tracer too.
		else if ((self->flags & MF_MISSILE && (flags & JLOSF_PROJECTILE)) || (flags & JLOSF_CHECKTRACER))
		{
			if ((self->flags2 & MF2_SEEKERMISSILE) || (flags & JLOSF_CHECKTRACER))
				target = self->tracer;
			else
				target = NULL;
		}
		else
		{
			target = self->target;
		}

		if (!target) return false; // [KS] Let's not call P_CheckSight unnecessarily in this case.
		
		if ((flags & JLOSF_DEADNOJUMP) && (target->health <= 0)) return false;

		doCheckSight = !(flags & JLOSF_NOSIGHT);
	}
	else
	{
		// Does the player aim at something that can be shot?
		FTranslatedLineTarget aimed;
		P_AimLineAttack(self, self->angle, MISSILERANGE, &aimed, (flags & JLOSF_NOAUTOAIM) ? ANGLE_1/2 : 0, ALF_PORTALRESTRICT);
		target = aimed;
		
		if (!target) return false;

		switch (flags & (JLOSF_TARGETLOS|JLOSF_FLIPFOV))
		{
		case JLOSF_TARGETLOS|JLOSF_FLIPFOV:
			// target makes sight check, player makes fov check; player has verified fov
			fov = 0;
			// fall-through
		case JLOSF_TARGETLOS:
			doCheckSight = !(flags & JLOSF_NOSIGHT); // The target is responsible for sight check and fov
			break;
		default:
			// player has verified sight and fov
			fov = 0;
			// fall-through
		case JLOSF_FLIPFOV: // Player has verified sight, but target must verify fov
			doCheckSight = false;
			break;
		}
	}

	// [FDARI] If target is not a combatant, don't jump
	if ( (flags & JLOSF_COMBATANTONLY) && (!target->player) && !(target->flags3 & MF3_ISMONSTER)) return false;

	// [FDARI] If actors share team, don't jump
	if ((flags & JLOSF_ALLYNOJUMP) && self->IsFriend(target)) return false;

	fixed_t distance = self->AproxDistance3D(target);

	if (dist_max && (distance > dist_max)) return false;

	if (dist_close && (distance < dist_close))
	{
		if (flags & JLOSF_CLOSENOJUMP)
			return false;

		if (flags & JLOSF_CLOSENOFOV)
			fov = 0;

		if (flags & JLOSF_CLOSENOSIGHT)
			doCheckSight = false;
	}

	if (flags & JLOSF_TARGETLOS) { viewport = target; target = self; }
	else { viewport = self; }

	if (doCheckSight && !P_CheckSight (viewport, target, SF_IGNOREVISIBILITY))
		return false;

	if (flags & JLOSF_FLIPFOV)
	{
		if (viewport == self) { viewport = target; target = self; }
		else { target = viewport; viewport = self; }
	}

	if (fov && (fov < ANGLE_MAX))
	{
		an = viewport->AngleTo(target)
			- viewport->angle;

		if (an > (fov / 2) && an < (ANGLE_MAX - (fov / 2)))
		{
			return false; // [KS] Outside of FOV - return
		}

	}
	return true;
}


//==========================================================================
//
// A_JumpIfInTargetLOS (state label, optional fixed fov, optional int flags
// optional fixed dist_max, optional fixed dist_close)
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfInTargetLOS)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_ANGLE(fov, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_FIXED(dist_max, 3);
	ACTION_PARAM_FIXED(dist_close, 4);

	// [BB] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	if (zx::decorateuzdoom::CheckIfInTargetLOS(self, fov, flags, dist_max, dist_close))
		ACTION_JUMP(jump,CLIENTUPDATE_FRAME);	// [BB] Since monsters don't have targets on the client end, we need to send an update.
}

// [Doruk-Aksoy] UZDoom's CheckIfInTargetLOS: A_JumpIfInTargetLOS's jump.
bool zx::decorateuzdoom::CheckIfInTargetLOS(AActor *self, angle_t fov, int flags, fixed_t dist_max, fixed_t dist_close)
{
	angle_t an;
	AActor *target;

	if (flags & JLOSF_CHECKMASTER)
	{
		target = self->master;
	}
	else if (self->flags & MF_MISSILE && (flags & JLOSF_PROJECTILE))
	{
		if (self->flags2 & MF2_SEEKERMISSILE)
			target = self->tracer;
		else
			target = NULL;
	}
	else
	{
		target = self->target;
	}

	if (!target) return false; // [KS] Let's not call P_CheckSight unnecessarily in this case.

	if ((flags & JLOSF_DEADNOJUMP) && (target->health <= 0)) return false;

	fixed_t distance = self->AproxDistance3D(target);

	if (dist_max && (distance > dist_max)) return false;

	bool doCheckSight = !(flags & JLOSF_NOSIGHT);

	if (dist_close && (distance < dist_close))
	{
		if (flags & JLOSF_CLOSENOJUMP)
			return false;

		if (flags & JLOSF_CLOSENOFOV)
			fov = 0;

		if (flags & JLOSF_CLOSENOSIGHT)
			doCheckSight = false;
	}

	if (fov && (fov < ANGLE_MAX))
	{
		an = target->AngleTo(self)
			- target->angle;

		if (an > (fov / 2) && an < (ANGLE_MAX - (fov / 2)))
		{
			return false; // [KS] Outside of FOV - return
		}
	}

	if (doCheckSight && !P_CheckSight (target, self, SF_IGNOREVISIBILITY))
		return false;

	return true;
}


//===========================================================================
//
// A_Damage*(int amount, str damagetype, int flags)
//
// [rc4l] uzdoom@0735cb955 + afaa88a46: the six A_Damage* functions share one DoDamage
// helper and take a flags word. Landed as the settled form rather than replaying the
// intermediate states, since the consolidation rewrites what the first commit adds.
// No netcode gating here: P_DamageMobj and P_GiveBody are already server-authoritative.
//
//===========================================================================
enum DMSS
{
	DMSS_FOILINVUL			= 1,
	DMSS_AFFECTARMOR		= 2,
	DMSS_KILL				= 4,
	DMSS_NOFACTOR			= 8,	// [rc4l] uzdoom@5030832df
	DMSS_FOILBUDDHA			= 16,	// [rc4l] uzdoom@a19620968
	DMSS_NOPROTECT			= 32,	// [rc4l] uzdoom@c01d1a800
	DMSS_EXFILTER			= 64,	// [rc4l] uzdoom@5a472e815: invert the class test
	DMSS_EXSPECIES			= 128,	// [rc4l] uzdoom@5a472e815: invert the species test
	DMSS_EITHER				= 256,	// [rc4l] uzdoom@f2551dced: pass if EITHER test matches
	DMSS_INFLICTORDMGTYPE	= 512,	// [Doruk-Aksoy] uzdoom@62afe5f0a9: the inflictor's damage type
};

static void DoDamage(AActor *dmgtarget, AActor *inflictor, AActor *source, int amount, FName DamageType, int flags, const PClass *filter, FName species)
{
	// [rc4l] uzdoom@5a472e815 / f2551dced: narrow by class OR species, either test invertible.
	bool filterpass = DoCheckClass(dmgtarget, filter, (flags & DMSS_EXFILTER) ? true : false),
		speciespass = DoCheckSpecies(dmgtarget, species, (flags & DMSS_EXSPECIES) ? true : false);
	if (!((flags & DMSS_EITHER) ? (filterpass || speciespass) : (filterpass && speciespass)))
		return;

	// [rc4l] uzdoom@a19620968 replaces the nested per-flag P_DamageMobj calls with one
	// accumulated dmgFlags; the old MF2_INVULNERABLE guard goes with them, because
	// DMG_FOILINVUL is now conditional and P_DamageMobj already honours invulnerability.
	int dmgFlags = 0;
	if (flags & DMSS_FOILINVUL)
		dmgFlags |= DMG_FOILINVUL;
	if (flags & DMSS_FOILBUDDHA)
		dmgFlags |= DMG_FOILBUDDHA;
	if (flags & (DMSS_KILL | DMSS_NOFACTOR)) //Kill implies NoFactor
		dmgFlags |= DMG_NO_FACTOR;
	if (!(flags & DMSS_AFFECTARMOR) || (flags & DMSS_KILL)) //Kill overrides AffectArmor
		dmgFlags |= DMG_NO_ARMOR;
	if (flags & DMSS_KILL) //Kill adds the value of the damage done to it. Allows for more controlled extreme death types.
		amount += dmgtarget->health;
	if (flags & DMSS_NOPROTECT) //Ignore PowerProtection.
		dmgFlags |= DMG_NO_PROTECT;

	if (amount > 0)
	{
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: DMSS_INFLICTORDMGTYPE takes the inflictor's damage type.
		if (inflictor != NULL && (flags & DMSS_INFLICTORDMGTYPE))
			DamageType = inflictor->DamageType;
		P_DamageMobj(dmgtarget, inflictor, source, amount, DamageType, dmgFlags); //Should wind up passing them through just fine.
	}

	else if (amount < 0)
	{
		amount = -amount;
		P_GiveBody(dmgtarget, amount);
	}
}

//===========================================================================
//
// A_DamageSelf, A_DamageTarget, A_DamageTracer, A_DamageMaster, A_DamageChildren, A_DamageSiblings
// (amount, damagetype, flags, filter, species, src, inflict)
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: src and inflict pick the damage's source and inflictor, self by default.
//
//===========================================================================

static void DamageRelated(AActor *self, int ParameterIndex, ERelatedActors related)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_INT(amount, 0);
	ACTION_PARAM_NAME(DamageType, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_CLASS(filter, 3);
	ACTION_PARAM_NAME(species, 4);
	ACTION_PARAM_INT(src, 5);
	ACTION_PARAM_INT(inflict, 6);

	AActor *source = COPY_AAPTR(self, src);
	AActor *inflictor = COPY_AAPTR(self, inflict);
	ForEachRelated(self, related, [&](AActor *mo) { DoDamage(mo, inflictor, source, amount, DamageType, flags, filter, species); });
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageSelf) { DamageRelated(self, ParameterIndex, RELATED_Self); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageTarget) { DamageRelated(self, ParameterIndex, RELATED_Target); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageTracer) { DamageRelated(self, ParameterIndex, RELATED_Tracer); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageMaster) { DamageRelated(self, ParameterIndex, RELATED_Master); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageChildren) { DamageRelated(self, ParameterIndex, RELATED_Children); }
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DamageSiblings) { DamageRelated(self, ParameterIndex, RELATED_Siblings); }

//===========================================================================
//
// Modified code pointer from Skulltag
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckForReload)
{
	if ( self->player == NULL || self->player->ReadyWeapon == NULL )
		return;

	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(count, 0);
	ACTION_PARAM_STATE(jump, 1);
	ACTION_PARAM_BOOL(dontincrement, 2)

	if (count <= 0) return;

	AWeapon *weapon = self->player->ReadyWeapon;

	int ReloadCounter = weapon->ReloadCounter;
	if(!dontincrement || ReloadCounter != 0)
		ReloadCounter = (weapon->ReloadCounter+1) % count;
	else // 0 % 1 = 1?  So how do we check if the weapon was never fired?  We should only do this when we're not incrementing the counter though.
		ReloadCounter = 1;

	// If we have not made our last shot...
	if (ReloadCounter != 0)
	{
		// Go back to the refire frames, instead of continuing on to the reload frames.
		ACTION_JUMP(jump, 0);	// [BB] Clients should know the ReloadCounter value.
	}
	else
	{
		// We need to reload. However, don't reload if we're out of ammo.
		weapon->CheckAmmo( false, false );
	}

	if(!dontincrement)
		weapon->ReloadCounter = ReloadCounter;
}

//===========================================================================
//
// Resets the counter for the above function
//
//===========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_ResetReloadCounter)
{
	if ( self->player == NULL || self->player->ReadyWeapon == NULL )
		return;

	AWeapon *weapon = self->player->ReadyWeapon;
	weapon->ReloadCounter = 0;
}

//===========================================================================
//
// A_ChangeFlag
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ChangeFlag)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STRING(flagname, 0);
	ACTION_PARAM_BOOL(expression, 1);

	// [Doruk-Aksoy] features/actor-flags, which ACS's SetActorFlag shares.
	zx::actorflags::ChangeActorFlag(self, flagname, expression, true, false);
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_SetFriendly, A_ChangeCountFlags and A_ChangeLinkFlags, each a named flag change through
// features/actor-flags, which keeps the map's totals, relinks and tells clients as A_ChangeFlag does.
//
//===========================================================================

// [Doruk-Aksoy] UZDoom's FLAG_NO_CHANGE (-1) leaves the flag alone, and any other value sets it when not 0.
static void ChangeFlagUnlessNoChange(AActor *self, const char *flag, int value)
{
	if (value != -1)
		zx::actorflags::ChangeActorFlag(self, flag, value != 0, false, false);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetFriendly)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_BOOL(set, 0);

	zx::actorflags::ChangeActorFlag(self, "FRIENDLY", set, false, false);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ChangeCountFlags)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(kill, 0);
	ACTION_PARAM_INT(item, 1);
	ACTION_PARAM_INT(secret, 2);

	ChangeFlagUnlessNoChange(self, "COUNTKILL", kill);
	ChangeFlagUnlessNoChange(self, "COUNTITEM", item);
	ChangeFlagUnlessNoChange(self, "COUNTSECRET", secret);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ChangeLinkFlags)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(blockmap, 0);
	ACTION_PARAM_INT(sector, 1);

	ChangeFlagUnlessNoChange(self, "NOBLOCKMAP", blockmap);
	ChangeFlagUnlessNoChange(self, "NOSECTOR", sector);
}

//===========================================================================
//
// A_CheckFlag
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckFlag)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_STRING(flagname, 0);
	ACTION_PARAM_STATE(jumpto, 1);
	ACTION_PARAM_INT(checkpointer, 2);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

	AActor *owner;

	COPY_AAPTR_NOT_NULL(self, owner, checkpointer);
	
	if (CheckActorFlag(owner, flagname))
	{
		ACTION_JUMP(jumpto, 0); // [BB] Clients know the flags, so it's hopefully ok.
	}
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_CheckSpecies, A_CheckProximity, A_CheckBlock and A_JumpIfHigherOrLower (features/decorate-uzdoom).
//
// Each reads pointers and other actors that only the server holds, so only the server jumps and it tells the clients.
//
//===========================================================================

// [Doruk-Aksoy] Whether a jump that reads the server's world runs here: on the server, offline, or for an actor of this client's own.
static bool JumpReadsWorldHere(AActor *self)
{
	return !zx::net::InClientMode() || ( self->NetworkFlags & NETFL_CLIENTSIDEONLY );
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckSpecies)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_NAME(species, 1);
	ACTION_PARAM_INT(ptr, 2);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (!JumpReadsWorldHere(self))
		return;
	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj != NULL && mobj->GetSpecies() == species)
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckProximity)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_CLASS(classname, 1);
	ACTION_PARAM_DOUBLE(distance, 2);
	ACTION_PARAM_INT(count, 3);
	ACTION_PARAM_INT(flags, 4);
	ACTION_PARAM_INT(ptr, 5);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (!JumpReadsWorldHere(self))
		return;
	// [Doruk-Aksoy] With no label to jump to it still runs when it would set a pointer, as UZDoom's does.
	if (jump == NULL && !(flags & (zx::acsparity::kCpxSetTarget | zx::acsparity::kCpxSetMaster | zx::acsparity::kCpxSetTracer)))
		return;
	if (zx::acsparity::Proximity(self, classname, distance, count, flags, ptr, false))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_CheckBlock)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);
	ACTION_PARAM_DOUBLE(xofs, 3);
	ACTION_PARAM_DOUBLE(yofs, 4);
	ACTION_PARAM_DOUBLE(zofs, 5);
	ACTION_PARAM_DOUBLE(angle, 6);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (!JumpReadsWorldHere(self))
		return;
	if (zx::decorateuzdoom::CheckBlock(self, flags, ptr, xofs, yofs, zofs, angle))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
}

// [Doruk-Aksoy] UZDoom's CheckBlock: A_CheckBlock's jump, setting the pointers its flags name on the way.
bool zx::decorateuzdoom::CheckBlock(AActor *self, int flags, int ptr, double xofs, double yofs, double zofs, double angle)
{
	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj == NULL)
		return false;

	// [Doruk-Aksoy] The offset turns by self's yaw from mobj's spot, as UZDoom's does.
	using namespace zx::decorateuzdoom;
	const int pointFlags = ((flags & kCbfAbsolutePos) ? kGzfAbsolutePos : 0) | ((flags & kCbfAbsoluteAngle) ? kGzfAbsoluteAng : 0);
	double x, y;
	ComputeGetZAtPoint(FIXED2DBL(mobj->x), FIXED2DBL(mobj->y), ANGLE2DBL(self->angle), xofs, yofs, angle, pointFlags, &x, &y);
	fixed_t nx = FLOAT2FIXED(x), ny = FLOAT2FIXED(y);
	if (!(flags & kCbfAbsolutePos))
		P_PortalOffset(mobj->x, mobj->y, nx, ny);
	const fixed_t nz = (flags & kCbfAbsolutePos) ? FLOAT2FIXED(zofs) : mobj->z + FLOAT2FIXED(zofs);
	const fixed_t ox = mobj->x, oy = mobj->y, oz = mobj->z;

	// [Doruk-Aksoy] Our P_CheckMove takes no PCM_ flags, so a dropoff check still tests lines and actors.
	bool passed;
	mobj->BlockingMobj = NULL;
	mobj->BlockingLine = NULL;
	if (flags & kCbfDropoff)
	{
		mobj->z = nz;
		passed = P_CheckMove(mobj, nx, ny);
		mobj->z = oz;
	}
	else
	{
		mobj->SetOrigin(nx, ny, nz);
		passed = P_TestMobjLocation(mobj);
		mobj->SetOrigin(ox, oy, oz);
	}
	if (passed)
		return false;

	AActor *blocking = mobj->BlockingMobj;
	if (blocking != NULL && !(blocking->ObjectFlags & OF_EuthanizeMe))
	{
		AActor *setter = (flags & kCbfSetOnPtr) ? mobj : self;
		if (flags & kCbfSetTarget) setter->target = blocking;
		if (flags & kCbfSetMaster) setter->master = blocking;
		if (flags & kCbfSetTracer) setter->tracer = blocking;
	}
	return ComputeCheckBlockResult(false, blocking != NULL, mobj->BlockingLine != NULL, flags);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfHigherOrLower)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_STATE(high, 0);
	ACTION_PARAM_STATE(low, 1);
	ACTION_PARAM_DOUBLE(offsethigh, 2);
	ACTION_PARAM_DOUBLE(offsetlow, 3);
	ACTION_PARAM_BOOL(includeHeight, 4);
	ACTION_PARAM_INT(ptr, 5);

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	if (!JumpReadsWorldHere(self))
		return;
	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj == NULL || mobj == self)
		return;
	switch (zx::decorateuzdoom::ComputeHigherOrLower(FIXED2DBL(self->z), FIXED2DBL(self->height), FIXED2DBL(mobj->z), FIXED2DBL(mobj->height),
		offsethigh, offsetlow, includeHeight, high != NULL, low != NULL))
	{
	case zx::decorateuzdoom::kHigher: ACTION_JUMP(high, CLIENTUPDATE_FRAME); break;
	case zx::decorateuzdoom::kLower: ACTION_JUMP(low, CLIENTUPDATE_FRAME); break;
	default: break;
	}
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_SetSpecies, A_SetFloatSpeed and A_SetPainThreshold, which only the server's play reads.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSpecies)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_NAME(species, 0);
	ACTION_PARAM_INT(ptr, 1);

	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj != NULL)
		mobj->Species = species;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetFloatSpeed)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FIXED(speed, 0);
	ACTION_PARAM_INT(ptr, 1);

	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj != NULL)
		mobj->FloatSpeed = speed;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetPainThreshold)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(threshold, 0);
	ACTION_PARAM_INT(ptr, 1);

	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj != NULL)
		mobj->PainThreshold = threshold;
}


//===========================================================================
//
// DoRemove
//
// [rc4l] uzdoom@43b86288c with its follow-up 96c6e7d9b folded in: that one drops a stray
// MF3_ISMONSTER test which also dereferenced tracer while checking target, so the
// corrected form is written directly.
//
// No gating here: P_RemoveThing already broadcasts SERVERCOMMANDS_DestroyThing when we are
// the server (p_things.cpp:511).
//
// [MGOOOOOO] The three actions Zandronum 3.2.1 has default to RMVF_EVERYTHING (actor.txt), as called without flags they removed any actor there, and each target is removed once.
//
//===========================================================================
enum RMVF_flags
{
	RMVF_MISSILES = 1 << 0,
	RMVF_NOMONSTERS = 1 << 1,
	RMVF_MISC = 1 << 2,
	RMVF_EVERYTHING = 1 << 3,
	RMVF_EXFILTER		= 1 << 4,	// [rc4l] uzdoom@5a472e815
	RMVF_EXSPECIES		= 1 << 5,
	RMVF_EITHER			= 1 << 6,	// [rc4l] uzdoom@f2551dced
};

static void DoRemove(AActor *removetarget, int flags, const PClass *filter, FName species)
{
	// [rc4l] uzdoom@5a472e815 / f2551dced
	bool filterpass = DoCheckClass(removetarget, filter, (flags & RMVF_EXFILTER) ? true : false),
		speciespass = DoCheckSpecies(removetarget, species, (flags & RMVF_EXSPECIES) ? true : false);
	if (!((flags & RMVF_EITHER) ? (filterpass || speciespass) : (filterpass && speciespass)))
		return;

	if ((flags & RMVF_EVERYTHING))
	{
		P_RemoveThing(removetarget);
	}
	else if ((flags & RMVF_MISC) && !((removetarget->flags3 & MF3_ISMONSTER) && (removetarget->flags & MF_MISSILE)))
	{
		P_RemoveThing(removetarget);
	}
	else if ((removetarget->flags3 & MF3_ISMONSTER) && !(flags & RMVF_NOMONSTERS))
	{
		P_RemoveThing(removetarget);
	}
	else if ((removetarget->flags & MF_MISSILE) && (flags & RMVF_MISSILES))
	{
		P_RemoveThing(removetarget);
	}
}

//===========================================================================
//
// A_RemoveTarget
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveTarget)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_CLASS(filter, 1);
	ACTION_PARAM_NAME(species, 2);

	// [rc4l] uzdoom@3050ea9a6, with its copy-paste bug NOT reproduced: upstream tests
	// self->master here while removing self->target, which null-derefs whenever master is
	// set and target is not. Same class of slip as 96c6e7d9b, which they did fix.
	if (self->target != NULL)
	{
		DoRemove(self->target, flags, filter, species);
	}
}

//===========================================================================
//
// A_RemoveTracer
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveTracer)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_CLASS(filter, 1);
	ACTION_PARAM_NAME(species, 2);

	if (self->tracer != NULL)
	{
		DoRemove(self->tracer, flags, filter, species);
	}
}

//===========================================================================
//
// A_RemoveMaster
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveMaster)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_CLASS(filter, 1);
	ACTION_PARAM_NAME(species, 2);

	// [rc4l] uzdoom@a19620968 gave this the RMVF_ flags and routed it through DoRemove; that half
	// had never landed here, so it was still the old parameterless P_RemoveThing form.
	// uzdoom@e5a41a135 adds the optional class filter; NULL means no filtering.
	if (self->master != NULL)
	{
		DoRemove(self->master, flags, filter, species);
	}
}

//===========================================================================
//
// A_RemoveChildren
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveChildren)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor *mo;
	ACTION_PARAM_START(4);
	ACTION_PARAM_BOOL(removeall,0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_CLASS(filter, 2);
	ACTION_PARAM_NAME(species, 3);

	while ((mo = it.Next()) != NULL)
	{
		if (mo->master == self && (mo->health <= 0 || removeall))
		{
			DoRemove(mo, flags, filter, species);
		}
	}
}

//===========================================================================
// 
// A_RemoveSiblings
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveSiblings)
{
	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor *mo;
	ACTION_PARAM_START(4);
	ACTION_PARAM_BOOL(removeall,0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_CLASS(filter, 2);
	ACTION_PARAM_NAME(species, 3);

	if (self->master != NULL)
	{
		while ((mo = it.Next()) != NULL)
		{
			if (mo->master == self->master && mo != self && (mo->health <= 0 || removeall))
			{
				DoRemove(mo, flags, filter, species);
			}
		}
	}
}

//===========================================================================
//
// A_Remove(int pointer, int flags)
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Remove)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(removee, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_CLASS(filter, 2);
	ACTION_PARAM_NAME(species, 3);

	AActor *reference = COPY_AAPTR(self, removee);

	if (reference != NULL)
	{
		DoRemove(reference, flags, filter, species);
	}
}

//===========================================================================
//
// A_SetTeleFog
//
// Sets the teleport fog(s) for the calling actor.
// Takes a name of the classes for the source and destination.
//
// [rc4l] uzdoom@30acb7200, at the settled form of uzdoom@4d5919044 (class
// parameters rather than names) and uzdoom@d481ba7b5 (any Actor, not only a
// TeleportFog descendant). The ACS half of this pair came across with the
// original cluster; these two DECORATE actions did not, which left scripts able
// to set an actor's telefog while DECORATE could not.
//
// Deliberately NOT server-gated. P_Teleport spawns the fog on the client too --
// it guards only against a predicting client (p_teleport.cpp) -- and reads the
// type straight off these two fields, which no SERVERCOMMANDS carries. Both
// sides therefore have to reach the same value on their own, so this has to run
// wherever the state runs. Gating it to the server would leave a client holding
// the old type and spawning the wrong fog.
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetTeleFog)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_CLASS(oldpos, 0);
	ACTION_PARAM_CLASS(newpos, 1);

	self->SetExt(&ZxActorExt::TeleFogSourceType, oldpos);
	self->SetExt(&ZxActorExt::TeleFogDestType, newpos);
}

//===========================================================================
//
// A_SwapTeleFog
//
// Switches the source and dest telefogs around.
//
// [rc4l] Same cluster and the same reasoning about gating as A_SetTeleFog.
//===========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_SwapTeleFog)
{
	if ((self->Ext().TeleFogSourceType != self->Ext().TeleFogDestType)) //Does nothing if they're the same.
	{
		const PClass *temp = self->Ext().TeleFogSourceType;
		self->SetExt(&ZxActorExt::TeleFogSourceType, self->Ext().TeleFogDestType);
		self->SetExt(&ZxActorExt::TeleFogDestType, temp);
	}
}

//===========================================================================
//
// A_RaiseMaster
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RaiseMaster)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flags, 0);	// [Doruk-Aksoy] uzdoom@a8d4d45e89: RF_ flags, with self as the raiser

	// [EP] This is handled by the server.
	if ( NETWORK_InClientMode() )
		return;

	if (self->master != NULL)
	{
		P_Thing_Raise(self->master, false, self, flags);
	}
}

//===========================================================================
//
// A_RaiseChildren
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RaiseChildren)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flags, 0);	// [Doruk-Aksoy] uzdoom@a8d4d45e89: RF_ flags, with self as the raiser

	// [EP] This is handled by the server.
	if ( NETWORK_InClientMode() )
		return;

	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor *mo;

	while ((mo = it.Next()) != NULL)
	{
		if (mo->master == self)
		{
			P_Thing_Raise(mo, false, self, flags);
		}
	}
}

//===========================================================================
//
// A_RaiseSiblings
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RaiseSiblings)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flags, 0);	// [Doruk-Aksoy] uzdoom@a8d4d45e89: RF_ flags, with self as the raiser

	// [EP] This is handled by the server.
	if ( NETWORK_InClientMode() )
		return;

	zx::decorateuzdoom::TSideIterator<AActor> it(zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the caller's side of the world
	AActor *mo;

	if (self->master != NULL)
	{
		while ((mo = it.Next()) != NULL)
		{
			if (mo->master == self->master && mo != self)
			{
				P_Thing_Raise(mo, false, self, flags);
			}
		}
	}
}

//===========================================================================
//
// A_RaiseSelf
//
//===========================================================================
// [Doruk-Aksoy] uzdoom@c3894ee348: a corpse raising itself, as if a vile had.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RaiseSelf)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flags, 0);

	if ( zx::net::InClientMode() )
		return;

	P_Thing_Raise(self, false, self, flags);
}

//===========================================================================
// 
// [Dusk] A_FaceConsolePlayer
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS (AActor, A_FaceConsolePlayer) {
	ACTION_PARAM_START (1);
	ACTION_PARAM_ANGLE (MaxTurnAngle, 0);

	angle_t		Angle;
	angle_t		DeltaAngle;
	AActor		*pConsolePlayer;

	// Always watch the consoleplayer.
	pConsolePlayer = players[consoleplayer].mo;
	if (( playeringame[consoleplayer] == false ) || ( pConsolePlayer == NULL ))
		return;

	// Find the angle between the actor and the console player.
	const angle_t before = self->angle;
	Angle = self->AngleTo(pConsolePlayer);
	DeltaAngle = Angle - self->angle;

	if (( MaxTurnAngle == 0 ) || ( DeltaAngle < MaxTurnAngle ) || ( DeltaAngle > ( ANGLE_MAX - MaxTurnAngle + 1 )))
		self->angle = Angle;
	else if ( DeltaAngle < ANG180 )
		self->angle += MaxTurnAngle;
	else
		self->angle -= MaxTurnAngle;

	// [MGOOOOOO] features/net-snapshot: each client's mirror faces its own player, and a server's turn to the first one is told to nobody, as stock never sent it.
	zx::netsnapshot::NoteOwnPose( self, zx::netsnapshot::SNAP_OWN_ANGLE );
	zx::netsnapshot::NoteUntoldTurn( self, before );
}

//===========================================================================
//
// A_MonsterRefire
//
// Keep firing unless target got out of sight
//
//===========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_MonsterRefire)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(prob, 0);
	ACTION_PARAM_STATE(jump, 1);

	// [BB] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
	A_FaceTarget (self);

	if (pr_monsterrefire() < prob)
		return;

	if (!self->target
		|| P_HitFriend (self)
		|| self->target->health <= 0
		|| !P_CheckSight (self, self->target, SF_SEEPASTBLOCKEVERYTHING|SF_SEEPASTSHOOTABLELINES) )
	{
		ACTION_JUMP(jump,CLIENTUPDATE_FRAME);	// [BB] Since monsters don't have targets on the client end, we need to send an update.
	}
}

//===========================================================================
//
// A_SetAngle
//
// Set actor's angle (in degrees).
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetAngle)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_DOUBLE(degrees, 0);
	const angle_t angle = FLOAT2ANGLE(degrees);
	ACTION_PARAM_INT(flags, 1)
	ACTION_PARAM_INT(ptr, 2);	// [rc4l] uzdoom@19b43d475

	// [rc4l] uzdoom@19b43d475 -- `ref` is the actor actually acted on, so the Zandronum
	// gate and broadcast below follow it rather than self; COPY_AAPTR must therefore run
	// before the client guard, or a client could mutate an actor the server owns.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	ref->SetAngle(angle, !!(flags & kSpfInterpolate));
	zx::decorateuzdoom::KeepExactWrite(ref, zx::decorateblocks::kNativeFieldAngle, degrees);
}

//===========================================================================
//
// A_SetPitch
//
// Set actor's pitch (in degrees).
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetPitch)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_DOUBLE(degrees, 0);
	angle_t pitch = FLOAT2ANGLE(degrees);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);	// [rc4l] uzdoom@19b43d475

	// [rc4l] uzdoom@19b43d475 -- `ref` is the actor actually acted on, so the Zandronum
	// gate and broadcast below follow it rather than self; COPY_AAPTR must therefore run
	// before the client guard, or a client could mutate an actor the server owns.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [Doruk-Aksoy] uzdoom@eaba63e13b: a player's pitch within its limits, another's under SPF_FORCECLAMP within 89 degrees of level (ClampPitch).
	const int limit = (int)FLOAT2ANGLE(89.);
	// [MGOOOOOO] features/reverse-gravity: a half-turned player takes the pitch in its own frame, as DECORATE reads it.
	pitch = zx::reversegravity::BodyTurn(ref, pitch);
	// [MGOOOOOO] features/reverse-gravity: a reversed player's limits turn over, its own down keeping the down limit.
	const zx::reversegravity::PitchRange limits = zx::reversegravity::ComputePitchRange(zx::reversegravity::Reversed(ref),
		ref->player != NULL ? ref->player->MinPitch : -limit, ref->player != NULL ? ref->player->MaxPitch : limit);
	pitch = ComputeSetPitchClamp(pitch, ref->player != NULL, flags, (int)limits.least, (int)limits.most);
	ref->SetPitch(pitch, !!(flags & kSpfInterpolate));
	// [MGOOOOOO] features/reverse-gravity: kept as the world's pitch, so a flip before the read cannot leave it in the wrong frame.
	zx::decorateuzdoom::KeepExactWrite(ref, zx::decorateblocks::kNativeFieldPitch, zx::reversegravity::BodyPitch(ref, degrees));
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: A_FaceMovementDirection turns an actor to where it moves, each turn bounded by its limit, run where
// A_SetAngle and A_SetPitch run.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FaceMovementDirection)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_DOUBLE(offset, 0);
	ACTION_PARAM_DOUBLE(anglelimit, 1);
	ACTION_PARAM_DOUBLE(pitchlimit, 2);
	ACTION_PARAM_INT(flags, 3);
	ACTION_PARAM_INT(ptr, 4);

	AActor *mobj = COPY_AAPTR(self, ptr);
	if (mobj == NULL)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	// [Doruk-Aksoy] Pitch is a signed angle, so it is read as one before turning into degrees.
	const FaceMovementTurn turn = ComputeFaceMovementDirection(ANGLE2DBL(mobj->angle), ANGLE2DBL((int)(angle_t)mobj->pitch),
		FIXED2DBL(mobj->velx), FIXED2DBL(mobj->vely), FIXED2DBL(mobj->velz), offset, anglelimit, pitchlimit, flags);
	ACTION_SET_RESULT(turn.acts);
	const bool interpolate = (flags & kFmdfInterpolate) != 0;
	if (turn.setAngle)
		mobj->SetAngle(FLOAT2ANGLE(turn.angle), interpolate);
	if (turn.setPitch)
		mobj->SetPitch((int)FLOAT2ANGLE(turn.pitch), interpolate);
}

//===========================================================================
//
// [Nash] A_SetRoll
//
// Set actor's roll (in degrees).
//
//===========================================================================

static void SetActorRoll(AActor *ref, angle_t roll, bool interpolate);

// [rc4l] uzdoom@2b12db153
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetRoll)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_DOUBLE(degrees, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);	// [rc4l] uzdoom@301c061ec

	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	SetActorRoll(ref, FLOAT2ANGLE(degrees), !!(flags & kSpfInterpolate));
	zx::decorateuzdoom::KeepExactWrite(ref, zx::decorateblocks::kNativeFieldRoll, degrees);
}

// [Doruk-Aksoy] A_SetRoll's write of ref's roll, sent by the server.
static void SetActorRoll(AActor *ref, angle_t roll, bool interpolate)
{
	ref->SetRoll(roll, interpolate);

	// [rc4l] Tell the clients: roll is rendered (+ROLLSPRITE) so they cannot derive it.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SetThingSpriteOrientation( ref, SPRITEORIENT_ROLL );
}

// [Doruk-Aksoy] A block's write of a native field, each as its A_ setter writes it at its own flags' defaults, and alpha as A_SetRenderStyle sends it.
void zx::decorateblocks::WriteNativeField(AActor *self, int field, double value)
{
	switch (field)
	{
	case kNativeFieldAngle:
		self->SetAngle(FLOAT2ANGLE(value), false);
		break;
	case kNativeFieldPitch:
		// [MGOOOOOO] features/reverse-gravity: in a half-turned player's own frame, as A_SetPitch takes it, and kept as the world's.
		self->SetPitch((int)zx::reversegravity::BodyTurn(self, FLOAT2ANGLE(value)), false);
		value = zx::reversegravity::BodyPitch(self, value);
		break;
	case kNativeFieldRoll:
		SetActorRoll(self, FLOAT2ANGLE(value), false);
		break;
	case kNativeFieldScaleX:
		SetActorScale(self, FLOAT2FIXED(value), self->scaleY);
		break;
	case kNativeFieldScaleY:
		SetActorScale(self, self->scaleX, FLOAT2FIXED(value));
		break;
	case kNativeFieldAlpha:
		// [Leo] This is handled server-side.
		if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
			break;
		self->alpha = ::clamp<fixed_t>(FLOAT2FIXED(value), 0, FRACUNIT);
		if ( NETWORK_IsActorClientHandled( self ) == false )
			zx::netreplication::SendThingProperty(self, APROP_Alpha);
		break;
	}
	zx::decorateuzdoom::KeepExactWrite(self, NativeField(field), value);
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@eaba63e13b: A_SetViewAngle, A_SetViewPitch and A_SetViewRoll set one of ptr's view angles, which a camera's
// view adds to its own, or under +ABSVIEWANGLES takes.
//
//===========================================================================

// [Doruk-Aksoy] The three actions' one body: ptr's view angle in field set to value, a pitch kept as A_SetPitch keeps it (UZDoom's 89 degrees), and sent when changed.
static bool SetViewAngleAction(AActor *self, AActor *stateowner, int ZxActorExt::*field, int value, int flags, int ptr)
{
	AActor *ref = COPY_AAPTR(self, ptr);
	if (ref == NULL)
		return false;
	if (field == &ZxActorExt::ViewPitch)
	{
		const int limit = (int)FLOAT2ANGLE(89.);
		value = ComputeSetPitchClamp(value, ref->player != NULL, flags, ref->player != NULL ? ref->player->MinPitch : -limit, ref->player != NULL ? ref->player->MaxPitch : limit);
	}
	// [Doruk-Aksoy] A player's own client runs its weapon's states itself, so it alone is not sent what one of them set on it.
	const bool ownerRan = ref == self && stateowner != NULL && stateowner != self && stateowner->IsKindOf(RUNTIME_CLASS(AWeapon));
	if (ref->SetViewAngleOf(field, value, (flags & kSpfInterpolate) != 0))
		zx::netreplication::SendViewAngles(ref, ownerRan);
	return true;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetViewAngle)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_ANGLE(angle, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);
	if (!SetViewAngleAction(self, stateowner, &ZxActorExt::ViewYaw, int(angle), flags, ptr))
		ACTION_SET_RESULT(false);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetViewPitch)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_ANGLE(pitch, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);
	if (!SetViewAngleAction(self, stateowner, &ZxActorExt::ViewPitch, int(pitch), flags, ptr))
		ACTION_SET_RESULT(false);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetViewRoll)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_ANGLE(roll, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(ptr, 2);
	if (!SetViewAngleAction(self, stateowner, &ZxActorExt::ViewRoll, int(roll), flags, ptr))
		ACTION_SET_RESULT(false);
}

//===========================================================================
//
// [Doruk-Aksoy] uzdoom@85759e3bd0: A_SpriteOffset shifts the caller's sprite, +X right and +Y down as A_OverlayOffset's, sent when changed.
//
//===========================================================================

// [Doruk-Aksoy] uzdoom@dfed6ac1fb: A_SetSpriteAngle and A_SetSpriteRotation set one of the pointed actor's sprite angles, sent when changed, false with no actor.
static bool SetSpriteAngleAction(AActor *self, double ZxActorExt::*field, double value, int ptr)
{
	AActor *ref = COPY_AAPTR(self, ptr);
	if (ref == NULL)
		return false;
	if (ref->Ext().*field != value)
	{
		ref->SetExt(field, value);
		zx::netreplication::SendSpriteAngles(ref);
	}
	return true;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSpriteAngle)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_DOUBLE(angle, 0);
	ACTION_PARAM_INT(ptr, 1);
	if (!SetSpriteAngleAction(self, &ZxActorExt::SpriteAngle, angle, ptr))
		ACTION_SET_RESULT(false);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSpriteRotation)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_DOUBLE(angle, 0);
	ACTION_PARAM_INT(ptr, 1);
	if (!SetSpriteAngleAction(self, &ZxActorExt::SpriteRotation, angle, ptr))
		ACTION_SET_RESULT(false);
}

// [Doruk-Aksoy] uzdoom@dfa4f38c8f: the VisibleAngles and VisiblePitch a +MASKROTATION actor is drawn within, each bound kept where its VRF_ flag says.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetVisibleRotation)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_FLOAT(anglestart, 0);
	ACTION_PARAM_FLOAT(angleend, 1);
	ACTION_PARAM_FLOAT(pitchstart, 2);
	ACTION_PARAM_FLOAT(pitchend, 3);
	ACTION_PARAM_INT(flags, 4);
	ACTION_PARAM_INT(ptr, 5);
	AActor *ref = COPY_AAPTR(self, ptr);
	if (ref == NULL)
	{
		ACTION_SET_RESULT(false);
		return;
	}
	using zx::decorateuzdoom::VisibleRange;
	const ZxActorExt &ext = ref->Ext();
	const VisibleRange current = { ext.VisibleStartAngle, ext.VisibleEndAngle, ext.VisibleStartPitch, ext.VisibleEndPitch };
	const VisibleRange wanted = { anglestart, angleend, pitchstart, pitchend };
	const VisibleRange next = zx::decorateuzdoom::ComputeSetVisibleRange(current, wanted, flags);
	if (zx::decorateuzdoom::ComputeSameVisibleRange(current, next))
		return;
	ref->SetExt(&ZxActorExt::VisibleStartAngle, next.startAngle);
	ref->SetExt(&ZxActorExt::VisibleEndAngle, next.endAngle);
	ref->SetExt(&ZxActorExt::VisibleStartPitch, next.startPitch);
	ref->SetExt(&ZxActorExt::VisibleEndPitch, next.endPitch);
	zx::netreplication::SendVisibleRotation(ref);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpriteOffset)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FLOAT(ox, 0);
	ACTION_PARAM_FLOAT(oy, 1);
	if (self->Ext().SpriteOffsetX == ox && self->Ext().SpriteOffsetY == oy)
		return;
	self->SetExt(&ZxActorExt::SpriteOffsetX, ox);
	self->SetExt(&ZxActorExt::SpriteOffsetY, oy);
	zx::netreplication::SendSpriteOffset(self);
}

// [Doruk-Aksoy] uzdoom@1dcbe43d95: a GLDEFS light attached to the caller by id, false when GLDEFS has none of that name (features/attach-light).
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_AttachLightDef)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_NAME(lightid, 0);
	ACTION_PARAM_NAME(lightdef, 1);
	ACTION_SET_RESULT(zx::attachlight::AttachDef(self, lightid, lightdef));
}

// [Doruk-Aksoy] uzdoom@1dcbe43d95: a light of the caller's own type, colour, sizes and flags, the six arguments UZDoom's DECORATE can pass.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_AttachLight)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_NAME(lightid, 0);
	ACTION_PARAM_INT(type, 1);
	ACTION_PARAM_COLOR(color, 2);
	ACTION_PARAM_INT(radius1, 3);
	ACTION_PARAM_INT(radius2, 4);
	ACTION_PARAM_INT(flags, 5);
	ACTION_SET_RESULT(zx::attachlight::AttachDirect(self, lightid, type, color, radius1, radius2, flags));
}

// [Doruk-Aksoy] uzdoom@1dcbe43d95: the light attached by id taken off, false when the caller holds none of that id.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveLight)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_NAME(lightid, 0);
	ACTION_SET_RESULT(zx::attachlight::Remove(self, lightid));
}

// [Doruk-Aksoy] A name argument as features/change-model keeps it, None (and "") as no name.
static std::string ChangeModelName(FName name)
{
	return name == NAME_None ? std::string() : std::string(name.GetChars());
}

// [Doruk-Aksoy] A DECORATE "" is kept as the name None, which a string parameter reads as its text, so that is empty too.
static std::string ChangeModelPath(const char *path)
{
	return stricmp(path, FName(NAME_None).GetChars()) == 0 ? std::string() : std::string(path);
}

// [Doruk-Aksoy] uzdoom@b55ffdbfd3: the caller's models, skins and frames changed (features/change-model), on the item or weapon whose state runs it unless CMDL_WEAPONTOPLAYER moves a weapon's to its player; the animation arguments are IQM's and ignored.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ChangeModel)
{
	ACTION_PARAM_START(12);
	ACTION_PARAM_NAME(modeldef, 0);
	ACTION_PARAM_INT(modelindex, 1);
	ACTION_PARAM_STRING(modelpath, 2);
	ACTION_PARAM_NAME(model, 3);
	ACTION_PARAM_INT(skinindex, 4);
	ACTION_PARAM_STRING(skinpath, 5);
	ACTION_PARAM_NAME(skin, 6);
	ACTION_PARAM_INT(flags, 7);
	ACTION_PARAM_INT(generatorindex, 8);
	zx::changemodel::ChangeArgs args;
	args.modelDef = ChangeModelName(modeldef);
	args.modelIndex = modelindex;
	args.modelPath = ChangeModelPath(modelpath);
	args.model = ChangeModelName(model);
	args.skinIndex = skinindex;
	args.skinPath = ChangeModelPath(skinpath);
	args.skin = ChangeModelName(skin);
	args.flags = flags;
	args.generator = generatorindex;
	const bool toSelf = (ACTION_CALL_FROM_WEAPON() && (flags & zx::changemodel::kCmdlWeaponToPlayer)) || ACTION_CALL_FROM_INVENTORY();
	zx::changemodel::Change(toSelf ? self : stateowner, args);
}

// [Doruk-Aksoy] uzdoom@98e6330eaa: UZDoom's MDL_ bits set on, cleared from, or reset to the MODELDEF flags of the actor whose state runs it.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetModelFlag)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flag, 0);
	zx::changemodel::SetFlag(stateowner, unsigned(flag));
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ClearModelFlag)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(flag, 0);
	zx::changemodel::ClearFlag(stateowner, unsigned(flag));
}

DEFINE_ACTION_FUNCTION(AActor, A_ResetModelFlags)
{
	zx::changemodel::ResetFlags(stateowner);
}

//===========================================================================
//
// A_ScaleVelocity
//
// Scale actor's velocity.
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ScaleVelocity)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FIXED(scale, 0);
	ACTION_PARAM_INT(ptr, 1);	// [rc4l] uzdoom@19b43d475

	// [rc4l] uzdoom@19b43d475 -- `ref` is the actor actually acted on, so the Zandronum
	// gate and broadcast below follow it rather than self; COPY_AAPTR must therefore run
	// before the client guard, or a client could mutate an actor the server owns.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [TP] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( ref ) )
		return;

	INTBOOL was_moving = (INTBOOL)(ref->velx | ref->vely | ref->velz);

	ref->velx = FixedMul(ref->velx, scale);
	ref->vely = FixedMul(ref->vely, scale);
	ref->velz = FixedMul(ref->velz, scale);

	// If the actor was previously moving but now is not, and is a player,
	// update its player variables. (See A_Stop.)
	if (was_moving)
	{
		CheckStopped(ref);
	}

	// [TP] Inform the clients about the velocity change.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( ref ) == false ))
		SERVERCOMMANDS_MoveThingExact( ref, CM_VELX|CM_VELY|CM_VELZ );
}

//===========================================================================
//
// A_ChangeVelocity
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ChangeVelocity)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_FIXED(x, 0);
	ACTION_PARAM_FIXED(y, 1);
	ACTION_PARAM_FIXED(z, 2);
	ACTION_PARAM_INT(flags, 3);
	ACTION_PARAM_INT(ptr, 4);	// [rc4l] uzdoom@105a62cc2

	// [rc4l] uzdoom@105a62cc2 -- the velocity change can now be aimed at a pointer, so `ref` is
	// the actor actually mutated. Both Zandronum netcode sites follow `ref` rather than `self`:
	// the client guard, because a client must not simulate whichever actor the server owns, and
	// the broadcast, because it is ref's velocity the clients need. COPY_AAPTR therefore has to
	// run BEFORE the guard, unlike the original which could test self immediately.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [TP] This is handled by the server.
	if ( NETWORK_InClientModeAndActorNotClientHandled( ref ) )
		return;

	INTBOOL was_moving = (INTBOOL)(ref->velx | ref->vely | ref->velz);

	// [MGOOOOOO] features/reverse-gravity: speeds given relative to a half-turned player turn over in its side and up axes, as A_SpawnItemEx's do.
	const zx::reversegravity::BodyVelocity given = { y.Raw(), z.Raw() };
	const zx::reversegravity::BodyVelocity body = zx::reversegravity::ComputeChangeVelocityFrame(zx::reversegravity::Reversed(ref), (flags & 1) != 0, given);
	y = fixed_t::FromRaw(body.side);
	z = fixed_t::FromRaw(body.up);

	fixed_t vx = x, vy = y, vz = z;
	fixed_t sina = finesine[ref->angle >> ANGLETOFINESHIFT];
	fixed_t cosa = finecosine[ref->angle >> ANGLETOFINESHIFT];

	if (flags & 1)	// relative axes - make x, y relative to actor's current angle
	{
		vx = DMulScale16(x, cosa, -y, sina);
		vy = DMulScale16(x, sina,  y, cosa);
	}
	if (flags & 2)	// discard old velocity - replace old velocity with new velocity
	{
		ref->velx = vx;
		ref->vely = vy;
		ref->velz = vz;
	}
	else	// add new velocity to old velocity
	{
		ref->velx += vx;
		ref->vely += vy;
		ref->velz += vz;
	}

	if (was_moving)
	{
		CheckStopped(ref);
	}

	// [TP] Inform the clients about the velocity change.
	if (( NETWORK_GetState() == NETSTATE_SERVER ) && ( NETWORK_IsActorClientHandled( ref ) == false ))
		SERVERCOMMANDS_MoveThingExact( ref, CM_VELX|CM_VELY|CM_VELZ );
}

//===========================================================================
//
// A_SetArg
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetArg)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(pos, 0);
	ACTION_PARAM_INT(value, 1);	

	// Set the value of the specified arg
	if ((size_t)pos < countof(self->args))
	{
		self->args[pos] = value;
	}
}

//===========================================================================
//
// A_SetSpecial
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSpecial)
{
	ACTION_PARAM_START(6);
	ACTION_PARAM_INT(spec, 0);
	ACTION_PARAM_INT(arg0, 1);	
	ACTION_PARAM_INT(arg1, 2);	
	ACTION_PARAM_INT(arg2, 3);	
	ACTION_PARAM_INT(arg3, 4);	
	ACTION_PARAM_INT(arg4, 5);	
	
	self->special = spec;
	self->args[0] = arg0;
	self->args[1] = arg1;
	self->args[2] = arg2;
	self->args[3] = arg3;
	self->args[4] = arg4;
}

//===========================================================================
//
// A_SetUserVar, A_SetUserVarFloat, A_SetUserArray, A_SetUserArrayFloat
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: each takes an int or a float variable, the int truncating a float value (features/decorate-uzdoom).
//
//===========================================================================

// [Kaori-Chani] features/net-snapshot: the four setters, for a mirror's run again of one.
void AFP_A_SetUserVar(AActor *, AActor *, FState *, int, StateCallData *);
void AFP_A_SetUserVarFloat(AActor *, AActor *, FState *, int, StateCallData *);
void AFP_A_SetUserArray(AActor *, AActor *, FState *, int, StateCallData *);
void AFP_A_SetUserArrayFloat(AActor *, AActor *, FState *, int, StateCallData *);
static const actionf_p g_uvSetters[4] = { AFP_A_SetUserVar, AFP_A_SetUserVarFloat,
	AFP_A_SetUserArray, AFP_A_SetUserArrayFloat };

// [Kaori-Chani] One of them run again on a mirror, its parameters worked out over later words.
static void ReRunSetter(AActor *self, const void *what, int index)
{
	(*static_cast<const actionf_p *>(what))(self, self, NULL, index, NULL);
}

template <class T>
static void SetUserVarFrom(AActor *self, int paramIndex, int which, FName varname, bool array,
	int pos, T value)
{
	const zx::decorateuzdoom::UserVarSlot slot = zx::decorateuzdoom::FindUserVar(self, varname,
		array ? zx::decorateuzdoom::kUserVarArray : zx::decorateuzdoom::kUserVarScalar, pos);
	if (slot.miss != zx::decorateuzdoom::kUserVarFound)
	{
		FString what;
		if (slot.miss == zx::decorateuzdoom::kUserVarOutOfBounds)
			what.Format("%d is out of bounds in array %s", pos, varname.GetChars());
		else
			what.Format("%s is not a user %s", varname.GetChars(), array ? "array" : "variable");
		// [Doruk-Aksoy] The call's first argument carries the script line the call was written on.
		const FxExpression *call = StateParams.Get(paramIndex);
		Printf("%s\n", zx::decorateuzdoom::ComputeRuntimeFaultText(what.GetChars(), self->GetClass()->TypeName.GetChars(),
			call != NULL ? call->ScriptPosition.FileName.GetChars() : NULL, call != NULL ? call->ScriptPosition.ScriptLine : 0).c_str());
		return;
	}
	// [Kaori-Chani] features/net-snapshot: a mirror's write at or before its told words' tic is
	// theirs already.
	if (zx::netsnapshot::MirrorWritesUserVar(self) == false)
		return;
	zx::decorateuzdoom::StoreUserVar(slot, value);
	// [Kaori-Chani] A mirror's, logged to go again over a later told set.
	zx::netsnapshot::NoteMirrorUserWrite(self, slot.address, slot.isFloat ? 8u : 4u, ReRunSetter,
		&g_uvSetters[which], paramIndex);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetUserVar)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_NAME(varname, 0);
	ACTION_PARAM_INT(value, 1);
	SetUserVarFrom(self, ParameterIndex, 0, varname, false, 0, value);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetUserVarFloat)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_NAME(varname, 0);
	ACTION_PARAM_DOUBLE(value, 1);
	SetUserVarFrom(self, ParameterIndex, 1, varname, false, 0, value);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetUserArray)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_NAME(varname, 0);
	ACTION_PARAM_INT(pos, 1);
	ACTION_PARAM_INT(value, 2);
	SetUserVarFrom(self, ParameterIndex, 2, varname, true, pos, value);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetUserArrayFloat)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_NAME(varname, 0);
	ACTION_PARAM_INT(pos, 1);
	ACTION_PARAM_DOUBLE(value, 2);
	SetUserVarFrom(self, ParameterIndex, 3, varname, true, pos, value);
}

//===========================================================================
//
// A_Teleport(optional state teleportstate, optional class targettype,
// optional class fogtype, optional int flags, optional fixed mindist,
// optional fixed maxdist)
//
// Attempts to teleport to a targettype at least mindist away and at most
// maxdist away (0 means unlimited). If successful, spawn a fogtype at old
// location and place calling actor in teleportstate. 
//
//===========================================================================
enum T_Flags
{
	TF_TELEFRAG = 1, // Allow telefrag in order to teleport.
	TF_RANDOMDECIDE = 2, // Randomly fail based on health. (A_Srcr2Decide)
	TF_FORCED = 4, // [rc4l] uzdoom@938b54ccb: forget what is in the way. TF_TELEFRAG takes precedence.
	// [rc4l] uzdoom@86b0065c0
	TF_KEEPVELOCITY =	0x00000008, // Preserve velocity.
	TF_KEEPANGLE =		0x00000010, // Keep angle.
	TF_USESPOTZ =		0x00000020, // Set the z to the spot's z, instead of the floor.
	TF_NOSRCFOG =		0x00000040, // Don't leave any fog behind when teleporting.
	TF_NODESTFOG =		0x00000080, // Don't spawn any fog at the arrival position.
	TF_USEACTORFOG =	0x00000100, // Use the actor's TeleFogSourceType/TeleFogDestType.
	TF_NOJUMP =			0x00000200, // Don't jump after teleporting.
	TF_OVERRIDE =		0x00000400, // [Doruk-Aksoy] uzdoom@dc00d61f4d: ignore NOTELEPORT.
	TF_SENSITIVEZ =		0x00000800, // [Doruk-Aksoy] uzdoom@452c82cbe2: fail if the actor would not fit at the spot's height.
};
static_assert(TF_USESPOTZ == zx::decorateuzdoom::kTfUseSpotZ && TF_OVERRIDE == zx::decorateuzdoom::kTfOverride && TF_SENSITIVEZ == zx::decorateuzdoom::kTfSensitiveZ && TF_NOJUMP == zx::decorateuzdoom::kTfNoJump, "A_Teleport's flags must match the compute unit's");

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Teleport)
{
	ACTION_PARAM_START(7);
	ACTION_PARAM_STATE(TeleportState, 0);
	ACTION_PARAM_CLASS(TargetType, 1);
	ACTION_PARAM_CLASS(FogType, 2);
	ACTION_PARAM_INT(Flags, 3);
	ACTION_PARAM_FIXED(MinDist, 4);
	ACTION_PARAM_FIXED(MaxDist, 5);
	ACTION_PARAM_INT(ptr, 6);

	// [BB] This is handled by the server.
	if ( NETWORK_InClientMode() && ( ( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false ) )
		return;

	// [rc4l] uzdoom@1799ae91c: the actor that moves is now selectable; it defaults to the caller.
	// The state jump at the end still belongs to the caller either way.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [rc4l] uzdoom@1799ae91c: NOTELEPORT was being ignored here.
	// [Doruk-Aksoy] uzdoom@dc00d61f4d: TF_OVERRIDE teleports it anyway, and each early failure reports false.
	if (zx::decorateuzdoom::ComputeTeleportRefused(!!(ref->flags2 & MF2_NOTELEPORT), Flags))
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// Randomly choose not to teleport like A_Srcr2Decide.
	if (Flags & TF_RANDOMDECIDE)
	{
		static const int chance[] =
		{
			192, 120, 120, 120, 64, 64, 32, 16, 0
		};

		unsigned int chanceindex = ref->health / ((ref->SpawnHealth()/8 == 0) ? 1 : ref->SpawnHealth()/8);

		if (chanceindex >= countof(chance))
		{
			chanceindex = countof(chance) - 1;
		}

		if (pr_teleport() >= chance[chanceindex]) return;
	}

	DSpotState *state = DSpotState::GetSpotState();
	if (state == NULL)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	if (!TargetType) TargetType = PClass::FindClass("BossSpot");

	AActor * spot = state->GetSpotWithMinMaxDistance(TargetType, ref->x, ref->y, MinDist, MaxDist);
	if (spot == NULL)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [Doruk-Aksoy] uzdoom@452c82cbe2: TF_SENSITIVEZ fails rather than squeeze the actor into a spot it does not fit.
	if (zx::decorateuzdoom::ComputeTeleportMisfits(Flags, (int64_t)spot->z, (int64_t)spot->floorz, (int64_t)spot->ceilingz, (int64_t)ref->height))
	{
		ACTION_SET_RESULT(false);
		return;
	}

	fixed_t prevX = ref->x;
	fixed_t prevY = ref->y;
	fixed_t prevZ = ref->z;
	// [rc4l] uzdoom@c168761ed: land the actor at a height it actually fits at, rather than the
	// spot's raw z. Dropping it into a floor or ceiling left the engine to unstick it, which cost
	// the actor its velocity.
	fixed_t aboveFloor = spot->z - spot->floorz;
	fixed_t finalz = spot->floorz + aboveFloor;

	if (spot->z + ref->height > spot->ceilingz)
		finalz = spot->ceilingz - ref->height;
	else if (spot->z < spot->floorz)
		finalz = spot->floorz;

	// [rc4l] uzdoom@938b54ccb: telefrag is tried first; TF_FORCED then moves the actor anyway if
	// that did not work.
	bool teleResult = false;

	if (P_TeleportMove (ref, spot->x, spot->y, finalz, Flags & TF_TELEFRAG))
		teleResult = true;

	if (!teleResult && (Flags & TF_FORCED))
	{
		ref->SetOrigin(spot->x, spot->y, finalz);
		teleResult = true;
	}

	if (teleResult)
	{
		ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!

		// [Kaori-Chani] features/net-snapshot: a move a mirror draws as a jump.
		zx::netsnapshot::NoteTeleport( ref, false );

		// [rc4l] uzdoom@86b0065c0: fog is now controllable per call -- suppress either end, or
		// defer to the actor's own TeleFogSourceType/TeleFogDestType from the fog cluster.
		// [rc4l] uzdoom@1799ae91c: an explicit fog type now points back at the actor that
		// teleported, the same way P_SpawnTeleportFog's setTarget does, so a mod can react to who
		// came through. The destination fog spawns at the destination -- upstream's own commit
		// passed prevX/prevY/prevZ here, which put both fogs on the departure spot; the form
		// upstream settled on (and has at HEAD) is the actor's position, which is what this uses.
		AActor *fog1 = NULL, *fog2 = NULL;
		if (FogType || (Flags & TF_USEACTORFOG))
		{
			if (!(Flags & TF_NOSRCFOG))
			{
				if (Flags & TF_USEACTORFOG)
				{
					// [Kaori-Chani] features/net-snapshot: this branch never sent its fog, and a
					// gated client has no copy of ref to make one from.
					AActor *pFog = P_SpawnTeleportFog(ref, prevX, prevY, prevZ, true, true);
					zx::netsnapshot::ClientEffect( pFog, true );
				}
				else
				{
					fog1 = Spawn(FogType, prevX, prevY, prevZ, ALLOW_REPLACE);
					if (fog1 != NULL)
					{
						fog1->target = ref;

						// [rc4l] the server owns the spawn; clients only draw what they are told.
						if (( NETWORK_GetState( ) == NETSTATE_SERVER )
							&& ( zx::netsnapshot::ClientEffect( fog1, true ) == false ))
							SERVERCOMMANDS_SpawnThing( fog1 );
					}
				}
			}
			if (!(Flags & TF_NODESTFOG))
			{
				if (Flags & TF_USEACTORFOG)
				{
					AActor *pFog = P_SpawnTeleportFog(ref, ref->x, ref->y, ref->z, false, true);
					zx::netsnapshot::ClientEffect( pFog, true );
				}
				else
				{
					fog2 = Spawn(FogType, ref->x, ref->y, ref->z, ALLOW_REPLACE);
					if (fog2 != NULL)
					{
						fog2->target = ref;

						if (( NETWORK_GetState( ) == NETSTATE_SERVER )
							&& ( zx::netsnapshot::ClientEffect( fog2, true ) == false ))
							SERVERCOMMANDS_SpawnThing( fog2 );
					}
				}
			}
		}

		if (Flags & TF_USESPOTZ)
			ref->z = spot->z;
		else
			ref->z = ref->floorz;

		if (!(Flags & TF_KEEPANGLE))
			ref->angle = spot->angle;

		if (!(Flags & TF_KEEPVELOCITY))
			ref->velx = ref->vely = ref->velz = 0;

		// [Doruk-Aksoy] uzdoom@86b0065c0b: with no state given the caller's Teleport state is looked up after the move, and a caller without one still moves.
		if (TeleportState == NULL)
			TeleportState = self->FindState("Teleport");
		const bool jumps = zx::decorateuzdoom::ComputeTeleportJumps(Flags, TeleportState != NULL);

		// [rc4l] the state jump below carries the caller's own update to clients, so when the actor
		// that actually moved is a different one it would otherwise get no update at all until the
		// server's next routine position broadcast -- long enough to be visible. Tell clients where
		// it went.
		// [Doruk-Aksoy] The same goes for the caller itself when it moves without a jump.
		if ( zx::decorateuzdoom::ComputeTeleportSendsMove( ref == self, jumps ) && ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
			SERVERCOMMANDS_MoveThingExact( ref, CM_X|CM_Y|CM_Z|CM_ANGLE|CM_VELX|CM_VELY|CM_VELZ );

		// [rc4l] uzdoom@2a53ebb6b: the jump is last, and TF_NOJUMP skips it -- taking it earlier
		// meant the z/angle/velocity work above never ran.
		// [rc4l] uzdoom@1799ae91c: the jump only ever belongs to the calling actor, never to a
		// pointer-selected one.
		if (jumps)
			ACTION_JUMP(TeleportState, CLIENTUPDATE_FRAME);	// [BB] This may involve randomness.
	}
}

//===========================================================================
//
// A_Turn
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Turn)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_ANGLE(angle, 0);
	self->angle += angle;
}

//===========================================================================
//
// A_Quake
//
//===========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Quake)
{
	ACTION_PARAM_START(5);
	// [Doruk-Aksoy] UZDoom's double intensity and radii (features/quake).
	ACTION_PARAM_DOUBLE(intensity, 0);
	ACTION_PARAM_INT(duration, 1);
	ACTION_PARAM_DOUBLE(damrad, 2);
	ACTION_PARAM_DOUBLE(tremrad, 3);
	ACTION_PARAM_SOUND(sound, 4);
	P_StartQuake(self, 0, intensity, duration, damrad, tremrad, sound);
}

//===========================================================================
//
// A_Weave
//
//===========================================================================

void A_Weave(AActor *self, int xyspeed, int zspeed, fixed_t xydist, fixed_t zdist)
{
	fixed_t newX, newY;
	int weaveXY, weaveZ;
	int angle;
	fixed_t dist;

	weaveXY = self->WeaveIndexXY & 63;
	weaveZ = self->WeaveIndexZ & 63;
	angle = (self->angle + ANG90) >> ANGLETOFINESHIFT;

	if (xydist != 0 && xyspeed != 0)
	{
		dist = MulScale13(finesine[weaveXY << BOBTOFINESHIFT], xydist);
		newX = self->x - FixedMul (finecosine[angle], dist);
		newY = self->y - FixedMul (finesine[angle], dist);
		weaveXY = (weaveXY + xyspeed) & 63;
		dist = MulScale13(finesine[weaveXY << BOBTOFINESHIFT], xydist);
		newX += FixedMul (finecosine[angle], dist);
		newY += FixedMul (finesine[angle], dist);
		if (!(self->flags5 & MF5_NOINTERACTION))
		{
			P_TryMove (self, newX, newY, true);
		}
		else
		{
			self->UnlinkFromWorld ();
			self->flags |= MF_NOBLOCKMAP;
			P_PortalOffset (self->x, self->y, newX, newY);
			self->x = newX;
			self->y = newY;
			self->LinkToWorld ();
		}
		self->WeaveIndexXY = weaveXY;
	}
	if (zdist != 0 && zspeed != 0)
	{
		self->z -= MulScale13(finesine[weaveZ << BOBTOFINESHIFT], zdist);
		weaveZ = (weaveZ + zspeed) & 63;
		self->z += MulScale13(finesine[weaveZ << BOBTOFINESHIFT], zdist);
		self->WeaveIndexZ = weaveZ;
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Weave)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(xspeed, 0);
	ACTION_PARAM_INT(yspeed, 1);
	ACTION_PARAM_FIXED(xdist, 2);
	ACTION_PARAM_FIXED(ydist, 3);
	A_Weave(self, xspeed, yspeed, xdist, ydist);
}




//===========================================================================
//
// A_LineEffect
//
// This allows linedef effects to be activated inside deh frames.
//
//===========================================================================


DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_LineEffect)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(special, 0);
	ACTION_PARAM_INT(tag, 1);

	line_t junk; maplinedef_t oldjunk;
	bool res = false;
	if (!(self->flags6 & MF6_LINEDONE))						// Unless already used up
	{
		if ((oldjunk.special = special))					// Linedef type
		{
			oldjunk.tag = tag;								// Sector tag for linedef
			P_TranslateLineDef(&junk, &oldjunk);			// Turn into native type
			res = !!P_ExecuteSpecial(junk.special, NULL, self, false, junk.args[0], 
				junk.args[1], junk.args[2], junk.args[3], junk.args[4]); 
			if (res && !(junk.flags & ML_REPEAT_SPECIAL))	// If only once,
				self->flags6 |= MF6_LINEDONE;				// no more for this thing
		}
	}
	ACTION_SET_RESULT(res);
}

//==========================================================================
//
// A Wolf3D-style attack codepointer
//
//==========================================================================
enum WolfAttackFlags
{
	WAF_NORANDOM	= 1,
	WAF_USEPUFF		= 2,
};

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_WolfAttack)
{
	ACTION_PARAM_START(9);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_SOUND(sound, 1);
	ACTION_PARAM_FIXED(snipe, 2);
	ACTION_PARAM_INT(maxdamage, 3);
	ACTION_PARAM_INT(blocksize, 4);
	ACTION_PARAM_INT(pointblank, 5);
	ACTION_PARAM_INT(longrange, 6);
	ACTION_PARAM_FIXED(runspeed, 7);
	ACTION_PARAM_CLASS(pufftype, 8);

	if (!self->target)
		return;

	// Enemy can't see target
	if (!P_CheckSight(self, self->target))
		return;

	A_FaceTarget (self);


	// Target can dodge if it can see enemy
	angle_t angle = self->target->AngleTo(self) - self->target->angle;
	angle >>= 24;
	bool dodge = (P_CheckSight(self->target, self) && (angle>226 || angle<30));

	// Distance check is simplistic
	const fixedvec2 to = self->Vec2To(self->target);
	fixed_t dx = abs (to.x);
	fixed_t dy = abs (to.y);
	fixed_t dz;
	fixed_t dist = dx > dy ? dx : dy;

	// Some enemies are more precise
	dist = FixedMul(dist, snipe);

	// Convert distance into integer number of blocks
	dist >>= FRACBITS;
	dist /= blocksize;

	// Now for the speed accuracy thingie
	fixed_t speed = FixedMul(self->target->velx, self->target->velx)
				  + FixedMul(self->target->vely, self->target->vely)
				  + FixedMul(self->target->velz, self->target->velz);
	int hitchance = speed < runspeed ? 256 : 160;

	// Distance accuracy (factoring dodge)
	hitchance -= (int)(dist * (dodge ? 16 : 8));

	// While we're here, we may as well do something for this:
	// [Doruk-Aksoy] uzdoom@5b98eade's shadow check, which SEEINVISIBLE now passes as it does for every other attack.
	fixed_t shadowPenalty;
	if (zx::decorateuzdoom::PerformShadowChecks(self, self->target, self->x, self->y, self->z + self->height / 2, shadowPenalty))
	{
		hitchance >>= 2;
	}

	// The attack itself
	if (pr_cabullet() < hitchance)
	{
		// Compute position for spawning blood/puff
		dx = self->target->x;
		dy = self->target->y;
		dz = self->target->z + (self->target->height>>1);
		angle = R_PointToAngle2(dx, dy, self->x, self->y);
		
		dx += FixedMul(self->target->radius, finecosine[angle>>ANGLETOFINESHIFT]);
		dy += FixedMul(self->target->radius, finesine[angle>>ANGLETOFINESHIFT]);
		P_PortalOffset(self->target->x, self->target->y, dx, dy);

		int damage = flags & WAF_NORANDOM ? maxdamage : (1 + (pr_cabullet() % maxdamage));
		if (dist >= pointblank)
			damage >>= 1;
		if (dist >= longrange)
			damage >>= 1;
		FName mod = NAME_None;
		bool spawnblood = !((self->target->flags & MF_NOBLOOD) 
			|| (self->target->flags2 & (MF2_INVULNERABLE|MF2_DORMANT)));
		if (flags & WAF_USEPUFF && pufftype)
		{
			AActor * dpuff = GetDefaultByType(pufftype->GetReplacement());
			mod = dpuff->DamageType;

			if (dpuff->flags2 & MF2_THRUGHOST && self->target->flags3 & MF3_GHOST)
				damage = 0;
			
			if ((0 && dpuff->flags3 & MF3_PUFFONACTORS) || !spawnblood)
			{
				spawnblood = false;
				P_SpawnPuff(self, pufftype, dx, dy, dz, angle, 0);
			}
		}
		else if (self->target->flags3 & MF3_GHOST)
			damage >>= 2;
		if (damage)
		{
			int newdam = P_DamageMobj(self->target, self, self, damage, mod, DMG_THRUSTLESS);
			if (spawnblood)
			{
				P_SpawnBlood(dx, dy, dz, angle, newdam > 0 ? newdam : damage, self->target);
				P_TraceBleed(newdam > 0 ? newdam : damage, self->target, R_PointToAngle2(self->x, self->y, dx, dy), 0);
			}
		}
	}

	// And finally, let's play the sound
	S_Sound (self, CHAN_WEAPON, sound, 1, ATTN_NORM);
}


//==========================================================================
//
// A_Warp
//
//==========================================================================

// [Doruk-Aksoy] UZDoom's A_Warp on features/warp's ThingWarp, as ACS Warp: WARPF_USETID names the reference by TID (0 the caller), and the height, radius and pitch offsets follow the state (uzdoom@efce2a200c, uzdoom@ad14caa800, uzdoom@af9478f818).
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Warp)
{
	ACTION_PARAM_START(10);

	ACTION_PARAM_INT(destination_selector, 0);
	ACTION_PARAM_FIXED(xofs, 1);
	ACTION_PARAM_FIXED(yofs, 2);
	ACTION_PARAM_FIXED(zofs, 3);
	ACTION_PARAM_ANGLE(angle, 4);
	ACTION_PARAM_INT(flags, 5);
	ACTION_PARAM_STATE(success_state, 6);
	ACTION_PARAM_DOUBLE(heightoffset, 7);
	ACTION_PARAM_DOUBLE(radiusoffset, 8);
	ACTION_PARAM_ANGLE(pitch, 9);

	// [BB] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	AActor *reference;
	if (flags & zx::warp::kUsePtr)
	{
		FActorIterator iterator = FActorIterator::OnSide(destination_selector, zx::decorateuzdoom::IsClientSide(self));	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: a TID on the caller's side
		reference = (destination_selector == 0) ? self : iterator.Next();
	}
	else
		reference = COPY_AAPTR(self, destination_selector);

	//If there is no actor to warp to, fail.
	if (!reference || !zx::warp::ThingWarp(self, reference, xofs, yofs, zofs, angle, flags, heightoffset, radiusoffset, pitch))
	{
		ACTION_SET_RESULT(false);
		return;
	}
	zx::owneye::Placed((flags & zx::warp::kMovePtr) ? reference : self);	// [Doruk-Aksoy] features/own-eye
	// [Kaori-Chani] features/net-snapshot: a warp that clears the interpolation is a jump.
	zx::netsnapshot::NoteWarp(self, reference, flags);

	if (success_state)
	{
		ACTION_SET_RESULT(false);	// Jumps should never set the result for inventory state chains!
		// in this case, you have the statejump to help you handle all the success anyway.
		ACTION_JUMP(success_state, CLIENTUPDATE_FRAME);	// [BB] Client's don't go in here.
		return;
	}

	ACTION_SET_RESULT(true);
}

//==========================================================================
//
// ACS_Named* stuff

//
// These are exactly like their un-named line special equivalents, except
// they take strings instead of integers to indicate which script to run.
// Some of these probably aren't very useful, but they are included for
// the sake of completeness.
//
//==========================================================================

// [Kaori-Chani] A named script starts on a client only for an actor it handles, never a snapshot
// mirror, whose { } block runs every call while the server's actor runs the same state.
static bool codeptr_NamedScriptHeld( const AActor *self )
{
	return NETWORK_InClientModeAndActorNotClientHandled( self )
		|| (( self->NetworkFlags & NETFL_MIRROR ) != 0 );
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedExecuteWithResult)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(arg1, 1);
	ACTION_PARAM_INT(arg2, 2);
	ACTION_PARAM_INT(arg3, 3);
	ACTION_PARAM_INT(arg4, 4);

	// [BB] This is handled server-side.
	if ( codeptr_NamedScriptHeld( self ) )
		return;

	bool res = !!P_ExecuteSpecial(ACS_ExecuteWithResult, NULL, self, false, -scriptname, arg1, arg2, arg3, arg4);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedExecute)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);
	ACTION_PARAM_INT(arg1, 2);
	ACTION_PARAM_INT(arg2, 3);
	ACTION_PARAM_INT(arg3, 4);

	// [BB] This is handled server-side.
	if ( codeptr_NamedScriptHeld( self ) )
		return;

	bool res = !!P_ExecuteSpecial(ACS_Execute, NULL, self, false, -scriptname, mapnum, arg1, arg2, arg3);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedExecuteAlways)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);
	ACTION_PARAM_INT(arg1, 2);
	ACTION_PARAM_INT(arg2, 3);
	ACTION_PARAM_INT(arg3, 4);

	// [BB] This is handled server-side.
	if ( codeptr_NamedScriptHeld( self ) )
		return;

	bool res = !!P_ExecuteSpecial(ACS_ExecuteAlways, NULL, self, false, -scriptname, mapnum, arg1, arg2, arg3);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedLockedExecute)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);
	ACTION_PARAM_INT(arg1, 2);
	ACTION_PARAM_INT(arg2, 3);
	ACTION_PARAM_INT(lock, 4);

	// [BB] This is handled server-side.
	if ( codeptr_NamedScriptHeld( self ) )
		return;

	bool res = !!P_ExecuteSpecial(ACS_LockedExecute, NULL, self, false, -scriptname, mapnum, arg1, arg2, lock);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedLockedExecuteDoor)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);
	ACTION_PARAM_INT(arg1, 2);
	ACTION_PARAM_INT(arg2, 3);
	ACTION_PARAM_INT(lock, 4);

	// [BB] This is handled server-side.
	if ( codeptr_NamedScriptHeld( self ) )
		return;

	bool res = !!P_ExecuteSpecial(ACS_LockedExecuteDoor, NULL, self, false, -scriptname, mapnum, arg1, arg2, lock);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedSuspend)
{
	ACTION_PARAM_START(2);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);

	bool res = !!P_ExecuteSpecial(ACS_Suspend, NULL, self, false, -scriptname, mapnum, 0, 0, 0);

	ACTION_SET_RESULT(res);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, ACS_NamedTerminate)
{
	ACTION_PARAM_START(2);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(mapnum, 1);

	bool res = !!P_ExecuteSpecial(ACS_Terminate, NULL, self, false, -scriptname, mapnum, 0, 0, 0);

	ACTION_SET_RESULT(res);
}


//==========================================================================
//
// A_RadiusGive
//
// Uses code roughly similar to A_Explode (but without all the compatibility
// baggage and damage computation code to give an item to all eligible mobjs
// in range.
//
//==========================================================================
// [Doruk-Aksoy] uzdoom@b4f05ee89b, 28622cecaf, 1b1195df6a: filter, species, mindist and limit, and RGF_INCLUSIVE to RGF_EITHER (radiusgive_compute).
static bool DoRadiusGive(AActor *self, AActor *thing, const PClass *item, int amount, double distance, int flags, const PClass *filter, FName species, double mindist)
{
	RadiusGiveCandidate c = {};
	c.isSelf = thing == self;
	c.isSpectator = thing->player != NULL && thing->player->bSpectating;
	c.isMissile = !!(thing->flags & MF_MISSILE);
	c.isInventory = thing->IsKindOf(RUNTIME_CLASS(AInventory));
	c.isCorpse = !!(thing->flags & MF_CORPSE);
	c.isKilled = !!(thing->flags6 & MF6_KILLED);
	c.isAlive = thing->health > 0;
	c.isPlayer = thing->player != NULL;
	c.isPlayerPawn = c.isPlayer && thing->player->mo == thing;
	c.isMonster = !!(thing->flags3 & MF3_ISMONSTER);
	c.isShootable = (thing->flags & MF_SHOOTABLE) || (thing->flags6 & MF6_VULNERABLE);
	c.isTarget = thing == self->target;
	c.isTracer = thing == self->tracer;
	c.isMaster = thing == self->master;
	c.filterPass = DoCheckClass(thing, filter, !!(flags & kRgfExFilter));
	c.speciesPass = DoCheckSpecies(thing, species, !!(flags & kRgfExSpecies));
	if (!ComputeRadiusGiveCandidate(flags, c))
		return false;

	// [Doruk-Aksoy] Centre to centre, as ZDoom measured before uzdoom@21340c6eba's float port dropped self's half height.
	double dx = (double)thing->x - (double)self->x;
	double dy = (double)thing->y - (double)self->y;
	double dz = (double)(thing->z + thing->height/2) - (double)(self->z + self->height/2);
	if (!ComputeRadiusGiveInRange(flags, dx, dy, dz, distance, mindist))
		return false;

	if (!(flags & kRgfNoSight) && !P_CheckSight (thing, self, SF_IGNOREVISIBILITY|SF_IGNOREWATERBOUNDARY))
		return false;

	// OK to give; target is in direct path, or the monster doesn't care about it being in line of sight.
	AInventory *gift = static_cast<AInventory *>(Spawn (item, 0, 0, 0, NO_REPLACE));
	if (gift->IsKindOf(RUNTIME_CLASS(AHealth)))
	{
		gift->Amount *= amount;
	}
	else
	{
		gift->Amount = amount;
	}
	gift->flags |= MF_DROPPED;
	gift->ClearCounters();
	if (!gift->CallTryPickup (thing))
	{
		gift->Destroy ();
		return false;
	}
	// [BB] If a player got something, inform the clients.
	else if ( ( thing->player ) && ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
		SERVERCOMMANDS_GiveInventoryNotOverwritingAmount( thing, gift );
	return true;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RadiusGive)
{
	ACTION_PARAM_START(8);
	ACTION_PARAM_CLASS(item, 0);
	ACTION_PARAM_FIXED(distance, 1);
	ACTION_PARAM_INT(flags, 2);
	ACTION_PARAM_INT(amount, 3);
	ACTION_PARAM_CLASS(filter, 4);
	ACTION_PARAM_NAME(species, 5);
	ACTION_PARAM_FIXED(mindist, 6);
	ACTION_PARAM_INT(limit, 7);

	// [BB] This is handled server-side.
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	// We need a valid item, valid targets, and a valid range
	bool isInventory = item != NULL && item->IsDescendantOf(RUNTIME_CLASS(AInventory));
	if (!ComputeRadiusGiveArgsValid(isInventory, flags, (double)distance, (double)mindist))
	{
		return;
	}
	if (amount == 0)
	{
		amount = 1;
	}
	FBlockThingsIterator it(FBoundingBox(self->x, self->y, distance));

	zx::decorateuzdoom::TSideIterator<AActor> it_missiles(zx::decorateuzdoom::IsClientSide(self)); // [JM] Iterator for missiles. (Temporary, until Zandronum catches up with later ZDoom revisions.)

	AActor *thing;
	int given = 0;
	while (ComputeRadiusGiveMore(given, limit) && (thing = (flags & kRgfMissiles) ? it_missiles.Next() : it.Next())) // [JM] Use TThinkerIterator for RGF_MISSILES, like later ZDoom revisions.
	{
		if (DoRadiusGive(self, thing, item, amount, (double)distance, flags, filter, species, (double)mindist))
			given++;
	}
}


//==========================================================================
//
// A_SetSpeed
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetSpeed)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_FIXED(speed, 0);
	ACTION_PARAM_INT(ptr, 1);	// [rc4l] uzdoom@19b43d475

	// [rc4l] uzdoom@19b43d475 -- `ref` is the actor actually acted on, so the Zandronum
	// gate and broadcast below follow it rather than self; COPY_AAPTR must therefore run
	// before the client guard, or a client could mutate an actor the server owns.
	AActor *ref = COPY_AAPTR(self, ptr);

	if (!ref)
	{
		ACTION_SET_RESULT(false);
		return;
	}

	// [rc4l] uzdoom@44683657f, adapted: Speed drives movement, so a client that never heard about
	// the change predicts against the old value. Same shape APROP_Speed already uses in p_acs.cpp.
	fixed_t oldSpeed = ref->Speed;

	ref->Speed = speed;

	if ( ( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( oldSpeed != ref->Speed ) )
		SERVERCOMMANDS_SetThingProperty( ref, APROP_Speed );
}

//==========================================================================
//
// A_SetTics
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetTics)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(tics_to_set, 0);

	// [AK] Added a sanity check to make sure stateowner isn't NULL.
	if (stateowner != NULL && stateowner != self && self->player != NULL && stateowner->IsKindOf(RUNTIME_CLASS(AWeapon)))
	{ // Is this a weapon? Need to check psp states for a match, then. Blah.
		// [overlay] Search every layer (weapon, flash, overlays, targeter) for the state.
		for (unsigned int i = 0; i < self->player->psprites.Size(); ++i)
		{
			if (self->player->psprites.Element(i).state == CallingState)
			{
				self->player->psprites.Element(i).tics = tics_to_set;
				return;
			}
		}
	}
	// Just set tics for self.
	self->tics = tics_to_set;
}

//==========================================================================
//
// A_SetDamageType
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SetDamageType)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_NAME(damagetype, 0);

	self->DamageType = damagetype;
}

//==========================================================================
//
// A_DropItem
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_DropItem)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_CLASS(spawntype, 0);
	ACTION_PARAM_INT(amount, 1);
	ACTION_PARAM_INT(chance, 2);
	ACTION_PARAM_BOOL(nomodifydrop, 3);	// [Doruk-Aksoy] uzdoom: the item keeps its own amount

	P_DropItem(self, spawntype, amount, chance, nomodifydrop);
}

//==========================================================================
//
// [JM] A_ClientsideACSExecute
//
//==========================================================================

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_ClientsideACSExecute)
{
	ACTION_PARAM_START(5);

	ACTION_PARAM_NAME(scriptname, 0);
	ACTION_PARAM_INT(arg1, 1);
	ACTION_PARAM_INT(arg2, 2);
	ACTION_PARAM_INT(arg3, 3);
	ACTION_PARAM_INT(arg4, 4);

	// [Kaori-Chani] Strictly client-side: a server sends nothing, and a snapshot mirror runs it as
	// it runs a spawner (net-snapshot's IsClientScriptState).
	if (zx::net::IsServer() || !ACS_IsScriptClientSide(-scriptname))
		return;

	// [Doruk-Aksoy] A snapshot mirror's script takes the client's own copy behind it, as a server's ACSScriptExecute would, else the mirror.
	bool res = !!P_ExecuteSpecial(ACS_ExecuteWithResult, NULL, zx::netsnapshot::ScriptActivator(self), false, -scriptname, arg1, arg2, arg3, arg4);

	ACTION_SET_RESULT(res);
}

//==========================================================================
//
// [rc4l] MBF21 codepointers. Purpose-built DEHACKED actions from the MBF21
// spec (v1.4), ported from Zandronum lz/mbf21 and cross-checked against
// dsda-doom. All arguments are optional so they qualify as DEHACKED-
// compatible codepointers; the DEHACKED "Args1".."Args8" fields are mapped
// onto these parameters by SetMBF21Params in d_dehacked.cpp. The netcode-
// sensitive pitch->slope math lives in the tested zx::mbf21 helper.
//
//==========================================================================

static FRandom pr_mbf21 ("MBF21");

// MBF21 triangular hitscan spread (A_MonsterBulletAttack / A_WeaponBulletAttack). `spread` is a
// fixed-point-degree half-angle; converts it to BAM and applies the spec's triangular distribution
// via the tested zx::mbf21 helper. The two RNG rolls are pulled here (not as call arguments) so
// their order is defined -- a demo/netcode determinism requirement.
static angle_t MBF21_RandomHitscanAngle(fixed_t spread)
{
	// degrees(16.16) -> BAM: spread * ANGLE_1 (BAM per degree) / FRACUNIT, done on the raw int64.
	// [Doruk-Aksoy] Signed, as UZDoom's MBF21 attacks keep a negative spread's sign.
	const int64_t spreadBam = (spread.Raw() * (int64_t)ANGLE_1) / FRACUNIT.Raw();
	const int r1 = pr_mbf21();
	const int r2 = pr_mbf21();
	return (angle_t)zx::mbf21::ComputeHitscanAngleBAM(spreadBam, r1, r2);
}

//==========================================================================
// A_SpawnObject: generic actor spawn, position/velocity relative to angle.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SpawnObject)
{
	ACTION_PARAM_START(8);
	ACTION_PARAM_CLASS(type, 0);
	ACTION_PARAM_ANGLE(angle, 1);
	ACTION_PARAM_FIXED(xofs, 2);
	ACTION_PARAM_FIXED(yofs, 3);
	ACTION_PARAM_FIXED(zofs, 4);
	ACTION_PARAM_FIXED(xvel, 5);
	ACTION_PARAM_FIXED(yvel, 6);
	ACTION_PARAM_FIXED(zvel, 7);

	if (type == NULL)
		return;

	if ( NETWORK_ShouldActorNotBeSpawned ( self, type ) )
		return;

	// [Doruk-Aksoy] UZDoom's MBF21_SpawnObject: no monsters out of a massacred actor.
	if (self->DamageType == NAME_Massacre && GetDefaultByType(type)->flags3 & MF3_ISMONSTER)
		return;

	// [MGOOOOOO] features/reverse-gravity: what a half-turned caller gives in its own frame turns over with it.
	const zx::reversegravity::SpawnFrame turned = zx::reversegravity::ComputeSpawnItemExFrame (zx::reversegravity::Reversed (self),
		{ yofs.Raw(), yvel.Raw(), zvel.Raw(), angle }, false, false, false);
	yofs = fixed_t::FromRaw (turned.side);
	yvel = fixed_t::FromRaw (turned.sideVel);
	zvel = fixed_t::FromRaw (turned.upVel);
	angle = turned.turn;
	const angle_t an = self->angle + angle;
	const int fan = an >> ANGLETOFINESHIFT;
	const fixed_t dx = FixedMul(xofs, finecosine[fan]) - FixedMul(yofs, finesine[fan]);
	const fixed_t dy = FixedMul(xofs, finesine[fan]) + FixedMul(yofs, finecosine[fan]);

	// [Doruk-Aksoy] UZDoom's MBF21_SpawnObject: the offset is from the spawner's drawn feet, its floorclip and bob taken in.
	AActor *mo = P_SpawnBeside(self, type, self->x + dx, self->y + dy, zx::reversegravity::SpawnZ (self, self->GetBobOffset() + zofs, type), ALLOW_REPLACE);	// [MGOOOOOO] hung under a reversed caller's top
	if (mo == NULL)
		return;

	mo->angle = an;
	mo->velx = FixedMul(xvel, finecosine[fan]) - FixedMul(yvel, finesine[fan]);
	mo->vely = FixedMul(xvel, finesine[fan]) + FixedMul(yvel, finecosine[fan]);
	mo->velz = zvel;

	// If the spawnee is a missile, set up its owner pointers as the spec asks.
	// [Doruk-Aksoy] uzdoom@fbf5b9f2d: MBF bouncers alone count, and the spawner by its class, so a missile's death frames (MISSILE cleared) still pass on its shooter.
	const bool spawneeMissile = (mo->flags & MF_MISSILE) || (mo->BounceFlags & BOUNCE_MBF);
	if (spawneeMissile)
	{
		if ((self->GetDefault()->flags & MF_MISSILE) || (self->GetDefault()->BounceFlags & BOUNCE_MBF))
		{
			mo->target = self->target;
			mo->tracer = self->tracer;
		}
		else
		{
			mo->target = self;
			mo->tracer = self->target;
		}
	}

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		if (mo->flags & MF_MISSILE)
		{
			SERVERCOMMANDS_SpawnMissileExact( mo );
		}
		else
		{
			SERVERCOMMANDS_SpawnThing( mo );
			SERVER_SetThingNonZeroAngleAndVelocity( mo );
		}
		if ( spawneeMissile && mo->target != NULL )
			SERVERCOMMANDS_SetThingTarget ( mo );
	}

	if ( NETWORK_InClientMode() )
		mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;
}

//==========================================================================
// A_MonsterProjectile: generic monster projectile attack.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_MonsterProjectile)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_CLASS(type, 0);
	ACTION_PARAM_ANGLE(angle, 1);
	ACTION_PARAM_FIXED(pitch, 2);
	ACTION_PARAM_FIXED(hoffset, 3);
	ACTION_PARAM_FIXED(voffset, 4);

	if ( NETWORK_InClientMode() )
		return;

	if (type == NULL || self->target == NULL)
		return;

	A_FaceTarget(self);
	AActor *mo = P_SpawnMissile(self, self->target, type);
	if (mo == NULL)
		return;

	mo->angle += angle;
	// [Doruk-Aksoy] UZDoom's MBF21_MonsterProjectile: the pitch turns the aimed velocity about its own, speed kept, where adding Speed*tan to the spawn's climb missed targets above and below.
	const zx::mbf21::Vel3 v = zx::mbf21::ComputeMbf21PitchedVelocity(FIXED2DBL(mo->Speed), FIXED2DBL(mo->velx), FIXED2DBL(mo->vely), FIXED2DBL(mo->velz),
		ANGLE2RAD(mo->angle), FIXED2DBL(pitch));
	mo->velx = fixed_t::FromRaw((int64_t)std::llround(v.x * FRACUNIT.Raw()));
	mo->vely = fixed_t::FromRaw((int64_t)std::llround(v.y * FRACUNIT.Raw()));
	mo->velz = fixed_t::FromRaw((int64_t)std::llround(v.z * FRACUNIT.Raw()));

	// [Doruk-Aksoy] Sideways, as cf04ebb774 fixed the weapon version to, where UZDoom's monster one still offsets forward.
	const int oan = (self->angle - ANGLE_90) >> ANGLETOFINESHIFT;
	fixed_t besideX = mo->x + FixedMul(hoffset, finecosine[oan]), besideY = mo->y + FixedMul(hoffset, finesine[oan]);
	P_PortalOffset(mo->x, mo->y, besideX, besideY);
	mo->SetOrigin(besideX, besideY, mo->z + voffset);

	// Always set the tracer to the target so seeker missiles can home in later.
	mo->tracer = self->target;

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SpawnMissileExact( mo );
}

//==========================================================================
// A_MonsterMeleeAttack: generic monster melee attack.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_MonsterMeleeAttack)
{
	ACTION_PARAM_START(4);
	ACTION_PARAM_INT(damagebase, 0);
	ACTION_PARAM_INT(damagedice, 1);
	ACTION_PARAM_SOUND(hitsound, 2);
	ACTION_PARAM_FIXED(range, 3);

	if ( NETWORK_InClientMode() )
		return;

	AActor *target = self->target;
	if (target == NULL)
		return;

	// The dehacked range uses the vanilla MELEERANGE convention (includes the target radius); ZDoom's
	// meleerange does not, hence the -20.
	if (range == 0)
		range = self->meleerange;
	else
		range -= 20*FRACUNIT;

	A_FaceTarget(self);

	// [Doruk-Aksoy] UZDoom's MBF21_MonsterMeleeAttack: CheckMeleeRange(range), with its goal shortcut and its friend test.
	if (!self->CheckMeleeRange(range))
		return;

	if (hitsound != 0)
		S_Sound (self, CHAN_WEAPON, hitsound, 1, ATTN_NORM, true);	// [rc4l] Inform the clients.

	const int damage = damagedice > 0 ? (pr_mbf21() % damagedice + 1) * damagebase : 0;
	const int newdam = P_DamageMobj(target, self, self, damage, NAME_Melee);
	P_TraceBleed(newdam > 0 ? newdam : damage, target, self);
}

//==========================================================================
// A_JumpIfFlagsSet / A_AddFlags / A_RemoveFlags: MBF21 flag codepointers.
// The first flag word is the vanilla Doom bits; the second is the MBF21 word.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfFlagsSet)
{
	ACTION_PARAM_START(3);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(flags, 1);
	ACTION_PARAM_INT(flags2, 2);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (DEH_CheckVanillaFlags(self, (DWORD)flags) && DEH_CheckMBF21Flags(self, (DWORD)flags2))
	{
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
	}
}

static void MBF21_ChangeFlags(AActor *self, int flags, int flags2, bool set)
{
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	const bool kill_before = self->CountsAsKill();
	const bool item_before = !!(self->flags & MF_COUNTITEM);
	// [Doruk-Aksoy] Every word the two helpers change: flags8 (MBF21), the bounce flags, and the render flags SHADOW and TRANSLUCENT clear ZDOOMTRANS in.
	const DWORD oldflags[] = { self->flags, self->flags2, self->flags3, self->flags4, self->flags6, self->flags8, self->BounceFlags, self->renderflags };
	const fixed_t oldgravity = self->gravity;
	const DWORD oldstyle = self->RenderStyle.AsDWORD;
	const fixed_t oldalpha = self->alpha;
	const DWORD oldtranslation = self->Translation;

	// Changing these two requires relinking the actor into the world.
	const bool linkchange = (flags & (MF_NOBLOCKMAP | MF_NOSECTOR)) != 0;
	if (linkchange)
		self->UnlinkFromWorld();
	DEH_ChangeVanillaFlags(self, (DWORD)flags, set);
	DEH_ChangeMBF21Flags(self, (DWORD)flags2, set);
	if (linkchange)
		self->LinkToWorld();

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		static const FlagSet flagsets[] = { FLAGSET_FLAGS, FLAGSET_FLAGS2, FLAGSET_FLAGS3, FLAGSET_FLAGS4, FLAGSET_FLAGS6, FLAGSET_FLAGS8,
			FLAGSET_BOUNCEFLAGS, FLAGSET_RENDERFLAGS };
		const DWORD newflags[] = { self->flags, self->flags2, self->flags3, self->flags4, self->flags6, self->flags8, self->BounceFlags, self->renderflags };
		for (unsigned int i = 0; i < countof(oldflags); i++)
		{
			if (oldflags[i] != newflags[i])
				zx::netreplication::SendThingFlags( self, flagsets[i] );
		}
		if (oldgravity != self->gravity)
			SERVERCOMMANDS_SetThingGravity( self );
		// [Doruk-Aksoy] SHADOW and TRANSLUCENT change the style and alpha too, which the flag words do not carry.
		if (oldstyle != self->RenderStyle.AsDWORD)
			zx::netreplication::SendThingProperty( self, APROP_RenderStyle );
		if (oldalpha != self->alpha)
			zx::netreplication::SendThingProperty( self, APROP_Alpha );
		// [Doruk-Aksoy] uzdoom@9082ef7d: Boom's colour bits change the translation.
		if (oldtranslation != self->Translation)
			zx::netreplication::SendThingTranslation( self );
	}

	const bool kill_after = self->CountsAsKill();
	// [Doruk-Aksoy] uzdoom@6aa71184f: a dead monster's COUNTKILL leaves the total alone.
	if (kill_before != kill_after && self->health > 0)
	{
		if (kill_after)
			level.total_monsters++;
		else
			level.total_monsters--;

		INVASION_UpdateMonsterCount( self, !kill_after );

		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetMapNumTotalMonsters( );
	}
	// [Doruk-Aksoy] uzdoom@2b2e85005: COUNTITEM moves the map's item total as COUNTKILL moves its kills.
	const bool item_after = !!(self->flags & MF_COUNTITEM);
	if (item_before != item_after)
	{
		level.total_items += item_after ? 1 : -1;
		zx::netreplication::SendMapTotals( false, true, false );
	}
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_AddFlags)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_INT(flags2, 1);

	MBF21_ChangeFlags(self, flags, flags2, true);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_RemoveFlags)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_INT(flags, 0);
	ACTION_PARAM_INT(flags2, 1);

	MBF21_ChangeFlags(self, flags, flags2, false);
}

//==========================================================================
// A_MonsterBulletAttack: generic monster hitscan attack.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_MonsterBulletAttack)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_FIXED(hspread, 0);
	ACTION_PARAM_FIXED(vspread, 1);
	ACTION_PARAM_INT(numbullets, 2);
	ACTION_PARAM_INT(damagebase, 3);
	ACTION_PARAM_INT(damagedice, 4);

	// [rc4l] The server handles monster attacks; clients only play the sound.
	if ( NETWORK_InClientMode() )
	{
		S_Sound (self, CHAN_WEAPON, self->Ext().AttackSound, 1, ATTN_NORM);
		return;
	}

	if (self->target == NULL)
		return;

	A_FaceTarget(self);
	const int bangle = self->angle;
	const int bslope = (int)P_AimLineAttack(self, bangle, MISSILERANGE);

	S_Sound (self, CHAN_WEAPON, self->Ext().AttackSound, 1, ATTN_NORM);
	for (int i = 0; i < numbullets; i++)
	{
		const int damage = damagedice > 0 ? (pr_mbf21() % damagedice + 1) * damagebase : 0;
		const angle_t bulletangle = bangle + MBF21_RandomHitscanAngle(hspread);
		const int bulletpitch = bslope + (int)MBF21_RandomHitscanAngle(vspread);
		P_LineAttack(self, bulletangle, MISSILERANGE, bulletpitch, damage, NAME_Hitscan, NAME_BulletPuff);
	}
}

//==========================================================================
// A_HealChase: A_VileChase with a custom resurrection state and sound.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_HealChase)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(healstate, 0);
	ACTION_PARAM_SOUND(healsound, 1);

	if (!P_CheckForResurrection(self, false, healstate, healsound))
		A_Chase(self);
}

//==========================================================================
// A_SeekTracer: generic seeker-missile homing (MBF21 precise z-seeking).
//==========================================================================
// [Doruk-Aksoy] An angle as A_SeekerMissile takes UZDoom's int degrees: truncated and clamped to 0..90.
static angle_t Mbf21WholeDegrees(angle_t a)
{
	double deg = ANGLE2DBL(a);
	if (deg > 180.)
		deg -= 360.;
	return ANGLE_1 * clamp((int)deg, 0, 90);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_SeekTracer)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_ANGLE(thresh, 0);
	ACTION_PARAM_ANGLE(turnmax, 1);

	// [Doruk-Aksoy] UZDoom's A_SeekTracer passes A_SeekerMissile whole degrees, clamped to 0..90.
	P_SeekerMissile(self, Mbf21WholeDegrees(thresh), Mbf21WholeDegrees(turnmax), true, false);
}

//==========================================================================
// A_FindTracer: acquire a seek target within a FOV cone, up to rangeblocks.
//==========================================================================
// [Doruk-Aksoy] UZDoom's RoughBlockCheck: anything in the fov cone (half of MBF21's whole cone) that IsOkayToAttack passes, its friend, minion and coop rules included.
static AActor *MBF21_FindTracerCheck(AActor *mo, int index, void *param)
{
	const angle_t fov = *(angle_t *)param;
	for (FBlockNode *link = blocklinks[index]; link != NULL; link = link->NextActor)
	{
		AActor *other = link->Me;
		if (other == mo)
			continue;
		if (fov > 0)
		{
			angle_t an = mo->AngleTo(other) - mo->angle;
			if (an > ANGLE_180)
				an = 0 - an;
			if (an > fov / 2)
				continue;
		}
		if (mo->IsOkayToAttack(other))
			return other;
	}
	return NULL;
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_FindTracer)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_ANGLE(fov, 0);
	ACTION_PARAM_INT(rangeblocks, 1);

	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	// No-op if the actor already has a tracer.
	if (self->tracer != NULL)
		return;

	self->tracer = P_BlockmapSearch(self, rangeblocks, MBF21_FindTracerCheck, &fov);
}

//==========================================================================
// A_ClearTracer: drop the current seek target.
//==========================================================================
DEFINE_ACTION_FUNCTION(AActor, A_ClearTracer)
{
	if ( NETWORK_InClientModeAndActorNotClientHandled( self ) )
		return;

	self->tracer = NULL;
}

//==========================================================================
// A_JumpIfTracerInSight: jump if the tracer is within the FOV cone and visible.
//==========================================================================
// [Doruk-Aksoy] MBF21's in-sight jumps: within the whole fov cone (the spec's, which UZDoom's CheckFov reads as a half-angle) and seen without ignoring visibility, as UZDoom's CheckSight.
static bool Mbf21InSight(AActor *self, AActor *other, angle_t fov)
{
	if (other == NULL)
		return false;
	if (fov > 0)
	{
		angle_t an = self->AngleTo(other) - self->angle;
		if (an > ANGLE_180)
			an = 0 - an;
		if (an > fov / 2)
			return false;
	}
	return P_CheckSight(self, other, 0);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTracerInSight)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_ANGLE(fov, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (Mbf21InSight(self, self->tracer, fov))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION);	// [rc4l] Clients may not know the tracer.
}

// [Doruk-Aksoy] UZDoom's MBF21_JumpIfTargetInSight: the actor's target, seen without ignoring visibility, where aliasing A_JumpIfTargetInLOS ignored it.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_JumpIfTargetInSight)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_ANGLE(fov, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (Mbf21InSight(self, self->target, fov))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION);	// Clients do not know monsters' targets.
}

//==========================================================================
// [rc4l] MBF21 weapon codepointers (scoped to AInventory; `self` is the owning
// player pawn). Ported from Zandronum lz/mbf21; strong-Fixed idioms adapted.
//==========================================================================

//==========================================================================
// A_WeaponProjectile: fire a projectile without consuming ammo / flashing / sound.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_WeaponProjectile)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_CLASS(type, 0);
	ACTION_PARAM_ANGLE(angle, 1);
	ACTION_PARAM_FIXED(pitch, 2);
	ACTION_PARAM_FIXED(hoffset, 3);
	ACTION_PARAM_FIXED(voffset, 4);

	if (self->player == NULL || type == NULL)
		return;

	if ( NETWORK_ShouldActorNotBeSpawned ( self, type ) )
		return;

	// [Doruk-Aksoy] UZDoom's MBF21_WeaponProjectile: spawned at the sideways offset and autoaimed along the offset angle, then turned by the pitch about its own, speed kept.
	// [MGOOOOOO] features/reverse-gravity: a half-turned shooter's side offset, turn and pitch turn over with it (P_SpawnPlayerMissile hangs its height).
	hoffset = zx::reversegravity::BodyAxis (self, hoffset);
	angle = zx::reversegravity::BodyTurn (self, angle);
	pitch = zx::reversegravity::BodyAxis (self, pitch);
	const int oan = (self->angle - ANGLE_90) >> ANGLETOFINESHIFT;
	FTranslatedLineTarget linetarget;
	// Don't tell clients to spawn the missile yet; that happens after the adjustments below.
	AActor *mo = P_SpawnPlayerMissile(self, FixedMul(hoffset, finecosine[oan]), FixedMul(hoffset, finesine[oan]), voffset, type, self->angle + angle, &linetarget, NULL, false, true, false);
	if (mo == NULL)
		return;

	// [MGOOOOOO] features/sticky: one stuck where it spawned stays as the stick placed it.
	if (!zx::sticky::Stuck (mo))
	{
		const zx::mbf21::Vel3 v = zx::mbf21::ComputeMbf21PitchedVelocity(FIXED2DBL(mo->Speed), FIXED2DBL(mo->velx), FIXED2DBL(mo->vely), FIXED2DBL(mo->velz),
			ANGLE2RAD(mo->angle), FIXED2DBL(pitch));
		mo->velx = fixed_t::FromRaw((int64_t)std::llround(v.x * FRACUNIT.Raw()));
		mo->vely = fixed_t::FromRaw((int64_t)std::llround(v.y * FRACUNIT.Raw()));
		mo->velz = fixed_t::FromRaw((int64_t)std::llround(v.z * FRACUNIT.Raw()));
	}

	// tracer = the player's autoaim target, so the missile can seek later
	mo->tracer = linetarget.Seekable();

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SpawnMissileExact( mo );
}

//==========================================================================
// A_WeaponBulletAttack: hitscan without consuming ammo / flashing / sound.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_WeaponBulletAttack)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_FIXED(hspread, 0);
	ACTION_PARAM_FIXED(vspread, 1);
	ACTION_PARAM_INT(numbullets, 2);
	ACTION_PARAM_INT(damagebase, 3);
	ACTION_PARAM_INT(damagedice, 4);

	if (self->player == NULL)
		return;

	if ( NETWORK_InClientMode() )
		return;

	const int bangle = self->angle;
	const int bslope = P_BulletSlope(self);

	for (int i = 0; i < numbullets; i++)
	{
		const int damage = damagedice > 0 ? (pr_mbf21() % damagedice + 1) * damagebase : 0;
		const angle_t bulletangle = bangle + MBF21_RandomHitscanAngle(hspread);
		const int bulletpitch = bslope + (int)MBF21_RandomHitscanAngle(vspread);
		P_LineAttack(self, bulletangle, PLAYERMISSILERANGE, bulletpitch, damage, NAME_Hitscan, NAME_BulletPuff);	// [Doruk-Aksoy] UZDoom's MBF21_WeaponBulletAttack, as the pistol's
	}

	// [rc4l] If the player struck another player, maybe award a medal.
	PLAYER_CheckStruckPlayer( self );
}

//==========================================================================
// A_WeaponMeleeAttack: generic weapon melee attack.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_WeaponMeleeAttack)
{
	ACTION_PARAM_START(5);
	ACTION_PARAM_INT(damagebase, 0);
	ACTION_PARAM_INT(damagedice, 1);
	ACTION_PARAM_FIXED(zerkfactor, 2);
	ACTION_PARAM_SOUND(hitsound, 3);
	ACTION_PARAM_FIXED(range, 4);

	player_t *player = self->player;
	if (player == NULL)
		return;

	if ( NETWORK_InClientMode() )
		return;

	// [Doruk-Aksoy] Hits at meleerange plus 20 as UZDoom's own A_Punch does; UZDoom's MBF21 version hitting at 44 is a slip 08baad6e left.
	if (range == 0)
		range = self->meleerange + 20*FRACUNIT;	// back to the vanilla convention

	int damage = damagedice > 0 ? (pr_mbf21() % damagedice + 1) * damagebase : 0;
	if (self->FindInventory<APowerStrength>())
		damage = (int)(((SQWORD)damage * zerkfactor.Raw()) >> FRACBITS);

	// slight angle randomization; a vanillaism from the reference implementation
	angle_t attackangle = self->angle + (pr_mbf21.Random2() << 18);

	FTranslatedLineTarget linetarget;
	// [Doruk-Aksoy] UZDoom's MBF21_WeaponMeleeAttack: aimed 20 past the hit range (MELEEDELTA) and in 3D.
	const int slope = (int)P_AimLineAttack(self, attackangle, range + 20*FRACUNIT, &linetarget, 0, ALF_CHECK3D);
	P_LineAttack(self, attackangle, range, slope, damage, NAME_Melee, NAME_BulletPuff, LAF_ISMELEEATTACK, &linetarget);

	if (linetarget == NULL)
		return;

	if (hitsound != 0)
		S_Sound (self, CHAN_WEAPON, hitsound, 1, ATTN_NORM, true);	// [rc4l] Inform the clients.

	// turn to face the target
	self->angle = linetarget.AngleFrom(self);

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SetThingAngle( self );
}

//==========================================================================
// A_WeaponJump: random state jump for weapons.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_WeaponJump)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(chance, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if (self->player == NULL)
		return;

	// Random jumps must not desync: don't run on non-authoritative clients.
	if ( NETWORK_InClientMode() )
	{
		if (( self->NetworkFlags & NETFL_CLIENTSIDEONLY ) == false )
			return;
	}

	if (pr_mbf21() < chance)	// [Doruk-Aksoy] UZDoom's MBF21_WeaponJump rolls every time, 256 or not.
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);
}

//==========================================================================
// A_ConsumeAmmo: subtract (or, if negative, give) primary ammo. 0 = ammo-per-shot.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_ConsumeAmmo)
{
	ACTION_PARAM_START(1);
	ACTION_PARAM_INT(amount, 0);

	player_t *player = self->player;
	if (player == NULL || player->ReadyWeapon == NULL)
		return;

	AWeapon *weapon = player->ReadyWeapon;
	// [Doruk-Aksoy] UZDoom's MBF21_ConsumeAmmo: the weapon's own depletion for its fire mode, 0 or a negative count its ammo use, never a gift.
	weapon->DepleteAmmo(weapon->bAltFire, false, amount == 0 ? -1 : amount, true);

	zx::netreplication::SendWeaponAmmo(int(player - players), weapon);
}

//==========================================================================
// A_CheckAmmo: jump if primary ammo is below the threshold. 0 = ammo-per-shot.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_CheckAmmo)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(amount, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	player_t *player = self->player;
	if (player == NULL || player->ReadyWeapon == NULL)
		return;

	AWeapon *weapon = player->ReadyWeapon;
	// [Doruk-Aksoy] UZDoom's MBF21_CheckAmmo: the weapon's own check for its fire mode, so infinite ammo and AMMO_OPTIONAL never jump.
	if (!weapon->CheckAmmo(weapon->bAltFire ? AWeapon::AltFire : AWeapon::PrimaryFire, false, false, amount == 0 ? -1 : amount))
		ACTION_JUMP(jump, 0);	// [rc4l] Clients have ammo info.
}

//==========================================================================
// A_RefireTo: jump if fire is held and (unless noammocheck) there's enough ammo.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_RefireTo)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(noammocheck, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	player_t *player = self->player;
	if (player == NULL || player->ReadyWeapon == NULL)
		return;

	// [Doruk-Aksoy] UZDoom's MBF21_RefireTo: the fire mode's ammo, not required, checked before the buttons.
	AWeapon *weapon = player->ReadyWeapon;
	if (!noammocheck && !weapon->CheckAmmo(weapon->bAltFire ? AWeapon::AltFire : AWeapon::PrimaryFire, false, false))
		return;

	const bool pending = player->PendingWeapon != WP_NOCHANGE && (player->WeaponState & WF_REFIRESWITCHOK);
	if ((player->cmd.ucmd.buttons & BT_ATTACK) &&
		!player->ReadyWeapon->bAltFire && !pending && player->health > 0)
	{
		ACTION_JUMP(jump, 0);	// [rc4l] Clients know the fire buttons and ammo.
	}
}

//==========================================================================
// A_GunFlashTo: generic weapon muzzle flash to a given state.
//==========================================================================
DEFINE_ACTION_FUNCTION_PARAMS(AInventory, A_GunFlashTo)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(flash, 0);
	ACTION_PARAM_INT(nothirdperson, 1);

	if (self->player == NULL)
		return;

	A_GunFlash(self, flash, nothirdperson ? 1 /*GFF_NOEXTCHANGE*/ : 0);
	// [Doruk-Aksoy] uzdoom@d3f965e86: DeHackEd's flash ticks this same tic as vanilla's did, not one tic late.
	self->player->psprites[ps_flash].processPending = true;
}

//==========================================================================
// [Doruk-Aksoy] UZDoom's DECORATE names for the MBF21 codepointers, each the A_ function that takes its parameters in its order.
//==========================================================================
DEFINE_ACTION_ALIAS(AActor, MBF21_SpawnObject, A_SpawnObject)
DEFINE_ACTION_ALIAS(AActor, MBF21_MonsterProjectile, A_MonsterProjectile)
DEFINE_ACTION_ALIAS(AActor, MBF21_MonsterBulletAttack, A_MonsterBulletAttack)
DEFINE_ACTION_ALIAS(AActor, MBF21_MonsterMeleeAttack, A_MonsterMeleeAttack)
DEFINE_ACTION_ALIAS(AActor, MBF21_HealChase, A_HealChase)
DEFINE_ACTION_ALIAS(AActor, MBF21_JumpIfTargetInSight, A_JumpIfTargetInSight)
DEFINE_ACTION_ALIAS(AActor, MBF21_JumpIfTracerInSight, A_JumpIfTracerInSight)
DEFINE_ACTION_ALIAS(AActor, MBF21_JumpIfFlagsSet, A_JumpIfFlagsSet)
DEFINE_ACTION_ALIAS(AActor, MBF21_AddFlags, A_AddFlags)
DEFINE_ACTION_ALIAS(AActor, MBF21_RemoveFlags, A_RemoveFlags)
DEFINE_ACTION_ALIAS(AActor, MBF21_SeekTracer, A_SeekTracer)
DEFINE_ACTION_ALIAS(AInventory, MBF21_WeaponProjectile, A_WeaponProjectile)
DEFINE_ACTION_ALIAS(AInventory, MBF21_WeaponBulletAttack, A_WeaponBulletAttack)
DEFINE_ACTION_ALIAS(AInventory, MBF21_WeaponMeleeAttack, A_WeaponMeleeAttack)
DEFINE_ACTION_ALIAS(AInventory, MBF21_WeaponJump, A_WeaponJump)
DEFINE_ACTION_ALIAS(AInventory, MBF21_ConsumeAmmo, A_ConsumeAmmo)
DEFINE_ACTION_ALIAS(AInventory, MBF21_CheckAmmo, A_CheckAmmo)
DEFINE_ACTION_ALIAS(AInventory, MBF21_RefireTo, A_RefireTo)
DEFINE_ACTION_ALIAS(AInventory, MBF21_GunFlashTo, A_GunFlashTo)

// [Doruk-Aksoy] UZDoom's MBF21_JumpIfHealthBelow: the caller's own health, the state first.
DEFINE_ACTION_FUNCTION_PARAMS(AActor, MBF21_JumpIfHealthBelow)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_INT(health, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if (zx::net::InClientMode() && (self->NetworkFlags & NETFL_CLIENTSIDEONLY) == false)
		return;

	if (self->health < health)
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME);	// Clients do not know an actor's health.
}

// [Doruk-Aksoy] UZDoom's MBF21_JumpIfTargetCloser and MBF21_JumpIfTracerCloser: the state first, measured across the ground.
static void Mbf21JumpIfCloser(AActor *target, DECLARE_PARAMINFO)
{
	ACTION_PARAM_START(2);
	ACTION_PARAM_STATE(jump, 0);
	ACTION_PARAM_FIXED(dist, 1);

	ACTION_SET_RESULT(false);	// Jumps must not set the result for inventory state chains.

	if (zx::net::InClientMode() && (self->NetworkFlags & NETFL_CLIENTSIDEONLY) == false)
		return;

	if (IsCloser(self, target, dist, true))
		ACTION_JUMP(jump, CLIENTUPDATE_FRAME|CLIENTUPDATE_POSITION);	// Clients do not know monsters' targets or tracers.
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, MBF21_JumpIfTargetCloser)
{
	Mbf21JumpIfCloser(self->target, PUSH_PARAMINFO);
}

DEFINE_ACTION_FUNCTION_PARAMS(AActor, MBF21_JumpIfTracerCloser)
{
	Mbf21JumpIfCloser(self->tracer, PUSH_PARAMINFO);
}

// [Doruk-Aksoy] UZDoom's A_WeaponAlert: monsters that hear the caller come for the caller.
DEFINE_ACTION_FUNCTION(AInventory, A_WeaponAlert)
{
	if (zx::net::InClientMode())
		return;

	P_NoiseAlert(self, self);
}
