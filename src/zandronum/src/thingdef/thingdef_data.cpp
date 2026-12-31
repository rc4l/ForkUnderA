/*
** thingdef_data.cpp
**
** DECORATE data tables
**
**---------------------------------------------------------------------------
** Copyright 2002-2008 Christoph Oelckers
** Copyright 2004-2008 Randy Heit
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

#include "thingdef.h"
#include "actor.h"
#include "d_player.h"
#include "p_effect.h"
#include "autosegs.h"
#include "features/dynlights/dynlight.h"   // [Doruk-Aksoy] ADynamicLight's flags, for +DYNAMICLIGHT.ATTENUATE

static TArray<FPropertyInfo*> properties;
static TArray<AFuncDesc> AFTable;
static TArray<FVariableInfo*> variables;

//==========================================================================
//
// List of all flags
//
//==========================================================================

// [RH] Keep GCC quiet by not using offsetof on Actor types.
#define DEFINE_FLAG(prefix, name, type, variable) { (unsigned int)prefix##_##name, #name, (int)(size_t)&((type*)1)->variable - 1, sizeof(((type *)0)->variable) }
#define DEFINE_FLAG2(symbol, name, type, variable) { (unsigned int)symbol, #name, (int)(size_t)&((type*)1)->variable - 1, sizeof(((type *)0)->variable) }
#define DEFINE_DEPRECATED_FLAG(name) { DEPF_##name, #name, -1, 0 }
#define DEFINE_DUMMY_FLAG(name) { DEPF_UNUSED, #name, -1, 0 }

static FFlagDef ActorFlagDefs[]=
{
	DEFINE_FLAG(MF, PICKUP, APlayerPawn, flags),
	DEFINE_FLAG(MF, SPECIAL, APlayerPawn, flags),
	DEFINE_FLAG(MF, SOLID, AActor, flags),
	DEFINE_FLAG(MF, SHOOTABLE, AActor, flags),
	DEFINE_FLAG(MF, NOSECTOR, AActor, flags),
	DEFINE_FLAG(MF, NOBLOCKMAP, AActor, flags),
	DEFINE_FLAG(MF, AMBUSH, AActor, flags),
	DEFINE_FLAG(MF, JUSTHIT, AActor, flags),
	DEFINE_FLAG(MF, JUSTATTACKED, AActor, flags),
	DEFINE_FLAG(MF, SPAWNCEILING, AActor, flags),
	DEFINE_FLAG(MF, NOGRAVITY, AActor, flags),
	DEFINE_FLAG(MF, DROPOFF, AActor, flags),
	DEFINE_FLAG(MF, NOCLIP, AActor, flags),
	DEFINE_FLAG(MF, FLOAT, AActor, flags),
	DEFINE_FLAG(MF, TELEPORT, AActor, flags),
	DEFINE_FLAG(MF, MISSILE, AActor, flags),
	DEFINE_FLAG(MF, DROPPED, AActor, flags),
	DEFINE_FLAG(MF, SHADOW, AActor, flags),
	DEFINE_FLAG(MF, NOBLOOD, AActor, flags),
	DEFINE_FLAG(MF, CORPSE, AActor, flags),
	DEFINE_FLAG(MF, INFLOAT, AActor, flags),
	DEFINE_FLAG(MF, COUNTKILL, AActor, flags),
	DEFINE_FLAG(MF, COUNTITEM, AActor, flags),
	DEFINE_FLAG(MF, SKULLFLY, AActor, flags),
	DEFINE_FLAG(MF, NOTDMATCH, AActor, flags),
	DEFINE_FLAG(MF, SPAWNSOUNDSOURCE, AActor, flags),
	DEFINE_FLAG(MF, FRIENDLY, AActor, flags),
	DEFINE_FLAG(MF, NOLIFTDROP, AActor, flags),
	DEFINE_FLAG(MF, STEALTH, AActor, flags),
	DEFINE_FLAG(MF, ICECORPSE, AActor, flags),

	DEFINE_FLAG(MF2, DONTREFLECT, AActor, flags2),
	DEFINE_FLAG(MF2, WINDTHRUST, AActor, flags2),
	DEFINE_FLAG(MF2, DONTSEEKINVISIBLE, AActor, flags2),
	DEFINE_FLAG(MF2, BLASTED, AActor, flags2),
	DEFINE_FLAG(MF2, FLOORCLIP, AActor, flags2),
	DEFINE_FLAG(MF2, SPAWNFLOAT, AActor, flags2),
	DEFINE_FLAG(MF2, NOTELEPORT, AActor, flags2),
	DEFINE_FLAG2(MF2_RIP, RIPPER, AActor, flags2),
	DEFINE_FLAG(MF2, PUSHABLE, AActor, flags2),
	DEFINE_FLAG2(MF2_SLIDE, SLIDESONWALLS, AActor, flags2),
	DEFINE_FLAG2(MF2_PASSMOBJ, CANPASS, AActor, flags2),
	DEFINE_FLAG(MF2, CANNOTPUSH, AActor, flags2),
	DEFINE_FLAG(MF2, THRUGHOST, AActor, flags2),
	DEFINE_FLAG(MF2, BOSS, AActor, flags2),
	DEFINE_FLAG2(MF2_NODMGTHRUST, NODAMAGETHRUST, AActor, flags2),
	DEFINE_FLAG(MF2, DONTTRANSLATE, AActor, flags2),
	DEFINE_FLAG(MF2, TELESTOMP, AActor, flags2),
	DEFINE_FLAG(MF2, FLOATBOB, AActor, flags2),
	DEFINE_FLAG(MF2, THRUACTORS, AActor, flags2),
	DEFINE_FLAG2(MF2_IMPACT, ACTIVATEIMPACT, AActor, flags2),
	DEFINE_FLAG2(MF2_PUSHWALL, CANPUSHWALLS, AActor, flags2),
	DEFINE_FLAG2(MF2_MCROSS, ACTIVATEMCROSS, AActor, flags2),
	DEFINE_FLAG2(MF2_PCROSS, ACTIVATEPCROSS, AActor, flags2),
	DEFINE_FLAG(MF2, CANTLEAVEFLOORPIC, AActor, flags2),
	DEFINE_FLAG(MF2, NONSHOOTABLE, AActor, flags2),
	DEFINE_FLAG(MF2, INVULNERABLE, AActor, flags2),
	DEFINE_FLAG(MF2, DORMANT, AActor, flags2),
	DEFINE_FLAG(MF2, SEEKERMISSILE, AActor, flags2),
	DEFINE_FLAG(MF2, REFLECTIVE, AActor, flags2),

	DEFINE_FLAG(MF3, FLOORHUGGER, AActor, flags3),
	DEFINE_FLAG(MF3, CEILINGHUGGER, AActor, flags3),
	DEFINE_FLAG(MF3, NORADIUSDMG, AActor, flags3),
	DEFINE_FLAG(MF3, GHOST, AActor, flags3),
	DEFINE_FLAG(MF3, SPECIALFLOORCLIP, AActor, flags3),
	DEFINE_FLAG(MF3, ALWAYSPUFF, AActor, flags3),
	DEFINE_FLAG(MF3, DONTSPLASH, AActor, flags3),
	DEFINE_FLAG(MF3, DONTOVERLAP, AActor, flags3),
	DEFINE_FLAG(MF3, DONTMORPH, AActor, flags3),
	DEFINE_FLAG(MF3, DONTSQUASH, AActor, flags3),
	DEFINE_FLAG(MF3, EXPLOCOUNT, AActor, flags3),
	DEFINE_FLAG(MF3, FULLVOLACTIVE, AActor, flags3),
	DEFINE_FLAG(MF3, ISMONSTER, AActor, flags3),
	DEFINE_FLAG(MF3, SKYEXPLODE, AActor, flags3),
	DEFINE_FLAG(MF3, STAYMORPHED, AActor, flags3),
	DEFINE_FLAG(MF3, DONTBLAST, AActor, flags3),
	DEFINE_FLAG(MF3, CANBLAST, AActor, flags3),
	DEFINE_FLAG(MF3, NOTARGET, AActor, flags3),
	DEFINE_FLAG(MF3, DONTGIB, AActor, flags3),
	DEFINE_FLAG(MF3, NOBLOCKMONST, AActor, flags3),
	DEFINE_FLAG(MF3, FULLVOLDEATH, AActor, flags3),
	DEFINE_FLAG(MF3, AVOIDMELEE, AActor, flags3),
	DEFINE_FLAG(MF3, SCREENSEEKER, AActor, flags3),
	DEFINE_FLAG(MF3, FOILINVUL, AActor, flags3),
	DEFINE_FLAG(MF3, NOTELEOTHER, AActor, flags3),
	DEFINE_FLAG(MF3, BLOODLESSIMPACT, AActor, flags3),
	DEFINE_FLAG(MF3, NOEXPLODEFLOOR, AActor, flags3),
	DEFINE_FLAG(MF3, PUFFONACTORS, AActor, flags3),

	DEFINE_FLAG(MF4, QUICKTORETALIATE, AActor, flags4),
	DEFINE_FLAG(MF4, NOICEDEATH, AActor, flags4),
	DEFINE_FLAG(MF4, RANDOMIZE, AActor, flags4),
	DEFINE_FLAG(MF4, FIXMAPTHINGPOS , AActor, flags4),
	DEFINE_FLAG(MF4, ACTLIKEBRIDGE, AActor, flags4),
	DEFINE_FLAG(MF4, STRIFEDAMAGE, AActor, flags4),
	DEFINE_FLAG(MF4, CANUSEWALLS, AActor, flags4),
	DEFINE_FLAG(MF4, MISSILEMORE, AActor, flags4),
	DEFINE_FLAG(MF4, MISSILEEVENMORE, AActor, flags4),
	DEFINE_FLAG(MF4, FORCERADIUSDMG, AActor, flags4),
	DEFINE_FLAG(MF4, DONTFALL, AActor, flags4),
	DEFINE_FLAG(MF4, SEESDAGGERS, AActor, flags4),
	DEFINE_FLAG(MF4, INCOMBAT, AActor, flags4),
	DEFINE_FLAG(MF4, LOOKALLAROUND, AActor, flags4),
	DEFINE_FLAG(MF4, STANDSTILL, AActor, flags4),
	DEFINE_FLAG(MF4, SPECTRAL, AActor, flags4),
	DEFINE_FLAG(MF4, NOSPLASHALERT, AActor, flags4),
	DEFINE_FLAG(MF4, SYNCHRONIZED, AActor, flags4),
	DEFINE_FLAG(MF4, NOTARGETSWITCH, AActor, flags4),
	DEFINE_FLAG(MF4, DONTHARMCLASS, AActor, flags4),
	DEFINE_FLAG2(MF4_DONTHARMCLASS, DONTHURTSPECIES, AActor, flags4), // Deprecated name as an alias
	DEFINE_FLAG(MF4, SHIELDREFLECT, AActor, flags4),
	DEFINE_FLAG(MF4, DEFLECT, AActor, flags4),
	DEFINE_FLAG(MF4, ALLOWPARTICLES, AActor, flags4),
	DEFINE_FLAG(MF4, EXTREMEDEATH, AActor, flags4),
	DEFINE_FLAG(MF4, NOEXTREMEDEATH, AActor, flags4),
	DEFINE_FLAG(MF4, FRIGHTENED, AActor, flags4),
	DEFINE_FLAG(MF4, NOSKIN, AActor, flags4),
	DEFINE_FLAG(MF4, BOSSDEATH, AActor, flags4),

	DEFINE_FLAG(MF5, DONTDRAIN, AActor, flags5),
	DEFINE_FLAG(MF5, NODROPOFF, AActor, flags5),
	DEFINE_FLAG(MF5, NOFORWARDFALL, AActor, flags5),
	DEFINE_FLAG(MF5, COUNTSECRET, AActor, flags5),
	DEFINE_FLAG(MF5, NODAMAGE, AActor, flags5),
	DEFINE_FLAG(MF5, BLOODSPLATTER, AActor, flags5),
	DEFINE_FLAG(MF5, OLDRADIUSDMG, AActor, flags5),
	DEFINE_FLAG(MF5, DEHEXPLOSION, AActor, flags5),
	DEFINE_FLAG(MF5, PIERCEARMOR, AActor, flags5),
	DEFINE_FLAG(MF5, NOBLOODDECALS, AActor, flags5),
	DEFINE_FLAG(MF5, USESPECIAL, AActor, flags5),
	DEFINE_FLAG(MF5, NOPAIN, AActor, flags5),
	DEFINE_FLAG(MF5, ALWAYSFAST, AActor, flags5),
	DEFINE_FLAG(MF5, NEVERFAST, AActor, flags5),
	DEFINE_FLAG(MF5, ALWAYSRESPAWN, AActor, flags5),
	DEFINE_FLAG(MF5, NEVERRESPAWN, AActor, flags5),
	DEFINE_FLAG(MF5, DONTRIP, AActor, flags5),
	DEFINE_FLAG(MF5, NOINFIGHTING, AActor, flags5),
	DEFINE_FLAG(MF5, NOINTERACTION, AActor, flags5),
	DEFINE_FLAG(MF5, NOTIMEFREEZE, AActor, flags5),
	DEFINE_FLAG(MF5, PUFFGETSOWNER, AActor, flags5), // [BB] added PUFFGETSOWNER
	DEFINE_FLAG(MF5, SPECIALFIREDAMAGE, AActor, flags5),
	DEFINE_FLAG(MF5, SUMMONEDMONSTER, AActor, flags5),
	DEFINE_FLAG(MF5, NOVERTICALMELEERANGE, AActor, flags5),
	DEFINE_FLAG(MF5, BRIGHT, AActor, flags5),
	DEFINE_FLAG(MF5, CANTSEEK, AActor, flags5),
	DEFINE_FLAG(MF5, PAINLESS, AActor, flags5),
	DEFINE_FLAG(MF5, MOVEWITHSECTOR, AActor, flags5),

	DEFINE_FLAG(MF6, NOBOSSRIP, AActor, flags6),
	DEFINE_FLAG(MF6, THRUSPECIES, AActor, flags6),
	DEFINE_FLAG(MF6, MTHRUSPECIES, AActor, flags6),
	DEFINE_FLAG(MF6, FORCEPAIN, AActor, flags6),
	DEFINE_FLAG(MF6, NOFEAR, AActor, flags6),
	DEFINE_FLAG(MF6, BUMPSPECIAL, AActor, flags6),
	DEFINE_FLAG(MF6, DONTHARMSPECIES, AActor, flags6),
	DEFINE_FLAG(MF6, STEPMISSILE, AActor, flags6),
	DEFINE_FLAG(MF6, NOTELEFRAG, AActor, flags6),
	DEFINE_FLAG(MF6, TOUCHY, AActor, flags6),
	DEFINE_FLAG(MF6, CANJUMP, AActor, flags6),
	DEFINE_FLAG(MF6, JUMPDOWN, AActor, flags6),
	DEFINE_FLAG(MF6, VULNERABLE, AActor, flags6),
	DEFINE_FLAG(MF6, NOTRIGGER, AActor, flags6),
	DEFINE_FLAG(MF6, ADDITIVEPOISONDAMAGE, AActor, flags6),
	DEFINE_FLAG(MF6, ADDITIVEPOISONDURATION, AActor, flags6),
	DEFINE_FLAG(MF6, BLOCKEDBYSOLIDACTORS, AActor, flags6),
	DEFINE_FLAG(MF6, NOMENU, AActor, flags6),
	DEFINE_FLAG(MF6, SEEINVISIBLE, AActor, flags6),
	DEFINE_FLAG(MF6, DONTCORPSE, AActor, flags6),
	DEFINE_FLAG(MF6, DOHARMSPECIES, AActor, flags6),
	DEFINE_FLAG(MF6, POISONALWAYS, AActor, flags6),
	DEFINE_FLAG(MF6, NOTAUTOAIMED, AActor, flags6),
	DEFINE_FLAG(MF6, NOTONAUTOMAP, AActor, flags6),
	DEFINE_FLAG(MF6, RELATIVETOFLOOR, AActor, flags6),

	DEFINE_FLAG(MF7, NEVERTARGET, AActor, flags7),
	DEFINE_FLAG(MF7, NOTELESTOMP, AActor, flags7),
	DEFINE_FLAG(MF7, ALWAYSTELEFRAG, AActor, flags7),
	DEFINE_FLAG(MF7, WEAPONSPAWN, AActor, flags7),
	DEFINE_FLAG(MF7, DONTTHRUST, AActor, flags7),
	DEFINE_FLAG(MF7, ALLOWPAIN, AActor, flags7),
	DEFINE_FLAG(MF7, THRUREFLECT, AActor, flags7),	// [rc4l] uzdoom@e5340ad63
	DEFINE_FLAG(MF7, MIRRORREFLECT, AActor, flags7),	// [rc4l] uzdoom@533ae9593
	DEFINE_FLAG(MF7, AIMREFLECT, AActor, flags7),	// [rc4l] uzdoom@2e085b231
	DEFINE_FLAG(MF7, CAUSEPAIN, AActor, flags7),	// [rc4l] uzdoom@b54b18c8c
	DEFINE_FLAG(MF7, HARMFRIENDS, AActor, flags7),
	DEFINE_FLAG(MF7, BUDDHA, AActor, flags7),
	DEFINE_FLAG(MF7, FOILBUDDHA, AActor, flags7),

	DEFINE_FLAG(MF7, HITTARGET, AActor, flags7),
	DEFINE_FLAG(MF7, HITMASTER, AActor, flags7),
	DEFINE_FLAG(MF7, HITTRACER, AActor, flags7),
	
	// [ZK] Decal flags
	DEFINE_FLAG(MF7, NODECAL, AActor, flags7),
	DEFINE_FLAG(MF7, FORCEDECAL, AActor, flags7),

	// [BB] Out of order ZDoom backport.
	DEFINE_FLAG(MF7, USEKILLSCRIPTS, AActor, flags7),
	DEFINE_FLAG(MF7, NOKILLSCRIPTS, AActor, flags7),
	DEFINE_FLAG(MF7, SPRITEANGLE, AActor, flags7),	// [Doruk-Aksoy] uzdoom@dfed6ac1fb

	// [rc4l] MBF21 flags8, exposed to DECORATE. The flag and its behavior already exist from the
	// MBF21 port (actor.h MF8_FULLVOLSEE; p_enemy.cpp plays the see sound at ATTN_NONE when set) --
	// this row just lets DECORATE set it via +FULLVOLSEE, matching GZDoom's
	// DEFINE_FLAG(MF8, FULLVOLSEE, AActor, flags8). Needed by e.g. Eviternity II's DECORATE.
	DEFINE_FLAG(MF8, FULLVOLSEE, AActor, flags8),
	// [Doruk-Aksoy] UZDoom's BLOCKASPLAYER: player-blocking lines stop the actor too (P_IsBlockedByLine, traces).
	DEFINE_FLAG(MF8, BLOCKASPLAYER, AActor, flags8),
	// [rc4l] The MBF21 boss-action flags, exposed to DECORATE to match GZDoom
	// (thingdef_data.cpp DEFINE_FLAG(MF8, E1M8BOSS...)). The flags and their behavior already exist
	// from the MBF21 port (actor.h MF8_*; A_BossDeath in p_enemy.cpp consumes them) -- these rows just
	// let DECORATE set them by name so a wad can flag a custom actor as, e.g., a MAP07 boss.
	DEFINE_FLAG(MF8, E1M8BOSS, AActor, flags8),
	DEFINE_FLAG(MF8, E2M8BOSS, AActor, flags8),
	DEFINE_FLAG(MF8, E3M8BOSS, AActor, flags8),
	DEFINE_FLAG(MF8, E4M6BOSS, AActor, flags8),
	DEFINE_FLAG(MF8, E4M8BOSS, AActor, flags8),
	DEFINE_FLAG(MF8, MAP07BOSS1, AActor, flags8),
	DEFINE_FLAG(MF8, MAP07BOSS2, AActor, flags8),
	DEFINE_FLAG(MF8, AVOIDHAZARDS, AActor, flags8),	// [Doruk-Aksoy] uzdoom@d15f450fe
	DEFINE_FLAG(MF8, STAYONLIFT, AActor, flags8),	// [Doruk-Aksoy] uzdoom@c2a2e08f0

	// [Doruk-Aksoy] UZDoom's gameplay flags at its own bits (features/decorate-uzdoom).
	DEFINE_FLAG(MF5, GETOWNER, AActor, flags5),
	DEFINE_FLAG(MF7, LAXTELEFRAGDMG, AActor, flags7),
	DEFINE_FLAG(MF7, ICESHATTER, AActor, flags7),
	DEFINE_FLAG(MF7, SMASHABLE, AActor, flags7),
	DEFINE_FLAG(MF7, NOSHIELDREFLECT, AActor, flags7),
	DEFINE_FLAG(MF7, FORCEZERORADIUSDMG, AActor, flags7),
	DEFINE_FLAG(MF7, NOINFIGHTSPECIES, AActor, flags7),
	DEFINE_FLAG(MF7, FORCEINFIGHTING, AActor, flags7),
	DEFINE_FLAG(MF8, FRIGHTENING, AActor, flags8),
	DEFINE_FLAG(MF8, DONTFACETALKER, AActor, flags8),
	DEFINE_FLAG(MF8, HITOWNER, AActor, flags8),
	DEFINE_FLAG(MF8, RETARGETAFTERSLAM, AActor, flags8),
	DEFINE_FLAG(MF8, STOPRAILS, AActor, flags8),
	DEFINE_FLAG(MF8, ABSVIEWANGLES, AActor, flags8),	// [Doruk-Aksoy] uzdoom@eaba63e13b
	DEFINE_FLAG2(OF_Transient, NOSAVEGAME, AActor, ObjectFlags),	// [Doruk-Aksoy] uzdoom@e61ab4cbe2
	DEFINE_FLAG2(OF_ClientSide, CLIENTSIDE, AActor, ObjectFlags),	// [Doruk-Aksoy] uzdoom@69b0932f23
	DEFINE_FLAG(MF8, MINVISIBLE, AActor, flags8),
	DEFINE_FLAG(MF8, MVISBLOCKED, AActor, flags8),
	DEFINE_FLAG(MF8, DONTFOLLOWPLAYERS, AActor, flags8),
	DEFINE_FLAG(MF8, SEEFRIENDLYMONSTERS, AActor, flags8),
	DEFINE_FLAG(MF8, ONLYSLAMSOLID, AActor, flags8),
	DEFINE_FLAG(MF8, MASTERNOSEE, AActor, flags8),	// [Doruk-Aksoy] uzdoom@bb42e541e9
	// [Doruk-Aksoy] features/thru-bits: a hitscan puff's own THRU flags, and the ThruBits groups.
	DEFINE_FLAG(MF7, ALLOWTHRUFLAGS, AActor, flags7),
	DEFINE_FLAG(MF8, ALLOWTHRUBITS, AActor, flags8),
	DEFINE_FLAG(MF9, NOAUTOOFFSKULLFLY, AActor, flags9),
	DEFINE_FLAG(MF9, COMPATSOULCOUNT, AActor, flags9),	// [Doruk-Aksoy] uzdoom@4b3f20bdab
	DEFINE_FLAG(MF9, NOSECTORDAMAGE, AActor, flags9),	// [Doruk-Aksoy] uzdoom@34dc20451
	DEFINE_FLAG(MF9, FORCESECTORDAMAGE, AActor, flags9),
	DEFINE_FLAG(MF8, NOFRICTION, AActor, flags8),	// [Doruk-Aksoy] uzdoom@d2d684a3
	DEFINE_FLAG(MF8, NOFRICTIONBOUNCE, AActor, flags8),
	DEFINE_FLAG(MF8, FALLDAMAGE, AActor, flags8),	// [Doruk-Aksoy] uzdoom@e74b9f19
	DEFINE_FLAG(MF8, CROSSLINECHECK, AActor, flags8),	// [Doruk-Aksoy] uzdoom@748156c8: it turns on ZScript's CanCrossLine, which DECORATE cannot override.
	DEFINE_FLAG(MF8, ADDLIGHTLEVEL, AActor, flags8),	// [Doruk-Aksoy] uzdoom@3d14cec191
	DEFINE_FLAG(MF9, ISPUFF, AActor, flags9),	// [Doruk-Aksoy] uzdoom@f13bc098
	DEFINE_FLAG(MF9, SHADOWAIM, AActor, flags9),	// [Doruk-Aksoy] uzdoom@162dbf05, features/decorate-uzdoom/shadowaim
	DEFINE_FLAG(MF9, DOSHADOWBLOCK, AActor, flags9),	// [Doruk-Aksoy] uzdoom@c729b831
	DEFINE_FLAG(MF9, SHADOWBLOCK, AActor, flags9),
	DEFINE_FLAG(MF9, SHADOWAIMVERT, AActor, flags9),	// [Doruk-Aksoy] uzdoom@814c6f21

	// [MGOOOOOO] ZandroX's own fua_flags word. The ripper set -- see features/ripper/README.md.
	DEFINE_FLAG(FUAF, NORIPSOUND, AActor, fua_flags),
	DEFINE_FLAG(FUAF, RIPEXPLODEONLIMIT, AActor, fua_flags),
	DEFINE_FLAG(FUAF, RIPPERNOPAIN, AActor, fua_flags),
	DEFINE_FLAG(FUAF, RIPSOUNDNORESTART, AActor, fua_flags),
	DEFINE_FLAG(FUAF, USERIPSTATE, AActor, fua_flags),
	// [MGOOOOOO] The burrow set (features/burrow); CANBURROW sets and clears all four surfaces at once.
	DEFINE_FLAG(FUAF, CANBURROW, AActor, fua_flags),
	DEFINE_FLAG(FUAF, CANBURROWWALLS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, CANBURROWFLOORS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, CANBURROWCEILINGS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, CANBURROW3DFLOORS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, BURROWDEADENDS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, BURROWGRAVITY, AActor, fua_flags),
	DEFINE_FLAG(FUAF, BOUNCEBEFOREBURROW, AActor, fua_flags),
	// [MGOOOOOO] The sticky set (features/sticky); STICKY sets and clears all four surfaces at once.
	DEFINE_FLAG(FUAF, STICKY, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKTOWALLS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKTOFLOORS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKTOCEILINGS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKTOACTORS, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKENEMIESONLY, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKFOLLOWANGLE, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKPASTDEATH, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKFACESURFACE, AActor, fua_flags),
	DEFINE_FLAG(FUAF, STICKPROOF, AActor, fua_flags),
	// [Doruk-Aksoy] features/move-record: its moves are recorded for fua_InterruptActorMove.
	DEFINE_FLAG2(FUAF_RECORDSTATEBITS, FUA_RECORDSTATEBITS, AActor, fua_flags),
	// [MGOOOOOO] The reverse gravity set (features/reverse-gravity).
	DEFINE_FLAG(FUAF, REVERSEGRAVITY, AActor, fua_flags),
	DEFINE_FLAG(FUAF, REVERSEGRAVITYKEEPSPRITE, AActor, fua_flags),
	DEFINE_FLAG2(FUAF_SMARTCHASE, FUA_SMARTCHASE, AActor, fua_flags),	// [Doruk-Aksoy] features/smart-chase
	DEFINE_FLAG2(FUAF_NOSMARTCHASE, FUA_NOSMARTCHASE, AActor, fua_flags),
	DEFINE_FLAG2(FUAF_SMOOTHSTEPS, FUA_SMOOTHSTEPS, AActor, fua_flags),	// [Doruk-Aksoy] features/smooth-steps
	DEFINE_FLAG2(FUAF_NOSMOOTHSTEPS, FUA_NOSMOOTHSTEPS, AActor, fua_flags),
	DEFINE_FLAG2(FUAF_FLANKS, FUA_FLANKS, AActor, fua_flags),	// [Doruk-Aksoy] features/fine-chase

	// [rc4l] Ported from qzandronum@397272811e4f71b168f1949d21369d3e91a7146c: movement-model flags.
	// Inert unless the pawn sets Player.MvType 1 -- see features/quake-movement/README.md.
	DEFINE_FLAG(MV, CPMAIRCONTROL, AActor, mvFlags),
	DEFINE_FLAG(MV, CROUCHSLIDE, AActor, mvFlags),
	DEFINE_FLAG(MV, WALLJUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, WALLJUMPV2, AActor, mvFlags),
	DEFINE_FLAG(MV, DOUBLETAPJUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, WALLCLIMB, AActor, mvFlags),
	DEFINE_FLAG(MV, EDGEJUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, SILENT, AActor, mvFlags),
	DEFINE_FLAG(MV, ELEVATORJUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, AIRWALLRUN, AActor, mvFlags),
	DEFINE_FLAG(MV, USER4JUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, GROUNDSECONDJUMP, AActor, mvFlags),
	DEFINE_FLAG(MV, ABSOLUTESECONDJUMP, AActor, mvFlags),

	// [BC] New DECORATE flag defines here.
	DEFINE_FLAG(STFL, BLUETEAM, AActor, STFlags),
	DEFINE_FLAG(STFL, REDTEAM, AActor, STFlags),
	DEFINE_FLAG(STFL, BASEHEALTH, AActor, STFlags),
	DEFINE_FLAG(STFL, SUPERHEALTH, AActor, STFlags),
	DEFINE_FLAG(STFL, BASEARMOR, AActor, STFlags),
	DEFINE_FLAG(STFL, SUPERARMOR, AActor, STFlags),
	DEFINE_FLAG(STFL, SCOREPILLAR, AActor, STFlags),
	DEFINE_FLAG(STFL, NODE, AActor, STFlags),
	DEFINE_FLAG(STFL, USESTBOUNCESOUND, AActor, STFlags),
	DEFINE_FLAG(STFL, EXPLODEONDEATH, AActor, STFlags),
	DEFINE_FLAG(STFL, DONTIDENTIFYTARGET, AActor, STFlags), // [CK]
	DEFINE_FLAG(STFL, FORCEALLYCOLLISION, AActor, STFlags), // [AK]

	// [AK] Enables/disables GAMEEVENT_ACTOR_SPAWNED for the actor.
	DEFINE_FLAG(STFL, USESPAWNEVENTSCRIPT, AActor, STFlags),
	DEFINE_FLAG(STFL, NOSPAWNEVENTSCRIPT, AActor, STFlags),

	// [AK] Enables/disables GAMEEVENT_ACTOR_DAMAGED for the actor.
	DEFINE_FLAG(STFL, USEDAMAGEEVENTSCRIPT, AActor, STFlags),
	DEFINE_FLAG(STFL, NODAMAGEEVENTSCRIPT, AActor, STFlags),

	// [BB] New DECORATE network related flag defines here.
	DEFINE_FLAG(NETFL, NONETID, AActor, NetworkFlags),
	DEFINE_FLAG(NETFL, ALLOWCLIENTSPAWN, AActor, NetworkFlags),
	DEFINE_FLAG(NETFL, CLIENTSIDEONLY, AActor, NetworkFlags),
	DEFINE_FLAG(NETFL, SERVERSIDEONLY, AActor, NetworkFlags),

	// Effect flags
	DEFINE_FLAG(FX, VISIBILITYPULSE, AActor, effects),
	DEFINE_FLAG2(FX_ROCKET, ROCKETTRAIL, AActor, effects),
	DEFINE_FLAG2(FX_GRENADE, GRENADETRAIL, AActor, effects),
	DEFINE_FLAG(RF, INVISIBLE, AActor, renderflags),
	DEFINE_FLAG(RF, FORCEYBILLBOARD, AActor, renderflags),
	DEFINE_FLAG(RF, FORCEXYBILLBOARD, AActor, renderflags),
	DEFINE_FLAG(RF, ROLLSPRITE, AActor, renderflags),	// [rc4l] uzdoom
	DEFINE_FLAG(RF, ROLLCENTER, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@7ded355d, a roll about the sprite's middle (uzdoom@cc8d84cd turns it about the origin)
	DEFINE_FLAG2(RF_FLOORSPRITE, FLATSPRITE, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@a8248433e9, laid flat as uzdoom@66d20726c2 draws it
	DEFINE_FLAG(RF, WALLSPRITE, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@a8248433e9
	DEFINE_FLAG(RF, DONTFLIP, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@53837de1, read by no hardware renderer there either
	DEFINE_FLAG(RF, XFLIP, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@c880b26d
	DEFINE_FLAG(RF, YFLIP, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@c880b26d
	DEFINE_FLAG(RF, SPRITEFLIP, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@89b372cb
	DEFINE_FLAG(RF, ZDOOMTRANS, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@01f88cfb, a renderflag since uzdoom@89b372cb
	DEFINE_FLAG(RF, CASTSPRITESHADOW, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@5446a1a355
	DEFINE_FLAG(RF, NOSPRITESHADOW, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@5446a1a355
	DEFINE_FLAG(RF2, LIGHTMULTALPHA, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@c0d17bbd, in renderflags2 as UZDoom
	DEFINE_FLAG(RF2, INVISIBLEINMIRRORS, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@593627f0
	DEFINE_FLAG(RF2, ONLYVISIBLEINMIRRORS, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@593627f0
	DEFINE_FLAG(RF2, NODYNAMICLIGHTING, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@f4b1532f
	DEFINE_FLAG(RF2, SQUAREPIXELS, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@5895f9b1
	DEFINE_FLAG(RF2, STRETCHPIXELS, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@fa467073, exposed by uzdoom@9ca5bef4
	DEFINE_FLAG(RF2, BILLBOARDFACECAMERA, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@3caa6247
	DEFINE_FLAG(RF2, BILLBOARDNOFACECAMERA, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@b4d5c7d6
	DEFINE_FLAG(RF2, FLIPSPRITEOFFSETX, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@278ebf3202
	DEFINE_FLAG(RF2, FLIPSPRITEOFFSETY, AActor, renderflags2),
	DEFINE_FLAG(RF, INTERPOLATEANGLES, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@39fcea9176, named by uzdoom@6bfbff2a69
	DEFINE_FLAG(RF, DONTINTERPOLATE, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@7a1f36bfb0
	DEFINE_FLAG(RF2, INTERPOLATESCALE, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@7d1f2df404
	DEFINE_FLAG(RF2, INTERPOLATEALPHA, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@7d1f2df404
	DEFINE_FLAG(RF, MASKROTATION, AActor, renderflags),	// [Doruk-Aksoy] uzdoom@dfa4f38c8f, tested first by uzdoom@3532e50575
	DEFINE_FLAG(RF, ABSMASKANGLE, AActor, renderflags),
	DEFINE_FLAG(RF, ABSMASKPITCH, AActor, renderflags),
	DEFINE_FLAG(RF2, ANGLEDROLL, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@19291c5e5c
	DEFINE_FLAG(RF2, CAMFOLLOWSPLAYER, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@a1a916a823
	DEFINE_FLAG(RF2, ISOMETRICSPRITES, AActor, renderflags2),	// [Doruk-Aksoy] uzdoom@95b264bdb6, drawn nearer the viewer; we have no orthographic view

	// Bounce flags
	DEFINE_FLAG2(BOUNCE_Walls, BOUNCEONWALLS, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_Floors, BOUNCEONFLOORS, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_Ceilings, BOUNCEONCEILINGS, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_Actors, ALLOWBOUNCEONACTORS, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_AutoOff, BOUNCEAUTOOFF, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_HereticType, BOUNCELIKEHERETIC, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_CanBounceWater, CANBOUNCEWATER, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_NoWallSound, NOWALLBOUNCESND, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_Quiet, NOBOUNCESOUND, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_AllActors, BOUNCEONACTORS, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_ExplodeOnWater, EXPLODEONWATER, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_MBF, MBFBOUNCER, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_AutoOffFloorOnly, BOUNCEAUTOOFFFLOORONLY, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_UseBounceState, USEBOUNCESTATE, AActor, BounceFlags),
	// [Doruk-Aksoy] UZDoom's bounce flags (features/decorate-uzdoom).
	DEFINE_FLAG2(BOUNCE_NotOnShootables, DONTBOUNCEONSHOOTABLES, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_BounceOnUnrips, BOUNCEONUNRIPPABLES, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_NotOnSky, DONTBOUNCEONSKY, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_KeepAngle, KEEPBOUNCEANGLE, AActor, BounceFlags),
	DEFINE_FLAG2(BOUNCE_ModifyPitch, BOUNCEMODIFIESPITCH, AActor, BounceFlags),

	// Deprecated flags. Handling must be performed in HandleDeprecatedFlags
	DEFINE_DEPRECATED_FLAG(FIREDAMAGE),
	DEFINE_DEPRECATED_FLAG(ICEDAMAGE),
	DEFINE_DEPRECATED_FLAG(LOWGRAVITY),
	DEFINE_DEPRECATED_FLAG(SHORTMISSILERANGE),
	DEFINE_DEPRECATED_FLAG(LONGMELEERANGE),
	DEFINE_DEPRECATED_FLAG(QUARTERGRAVITY),
	DEFINE_DEPRECATED_FLAG(FIRERESIST),
	DEFINE_DEPRECATED_FLAG(HERETICBOUNCE),
	DEFINE_DEPRECATED_FLAG(HEXENBOUNCE),
	DEFINE_DEPRECATED_FLAG(DOOMBOUNCE),
	DEFINE_DEPRECATED_FLAG(HIGHERMPROB),	// [Doruk-Aksoy] UZDoom's, MinMissileChance 160

	// Deprecated flags with no more existing functionality.
	DEFINE_DUMMY_FLAG(FASTER),				// obsolete, replaced by 'Fast' state flag
	DEFINE_DUMMY_FLAG(FASTMELEE),			// obsolete, replaced by 'Fast' state flag

	// [BB] ST supports these flags.
	/*
	// Various Skulltag flags that are quite irrelevant to ZDoom
	DEFINE_DUMMY_FLAG(NONETID),				// netcode-based
	DEFINE_DUMMY_FLAG(ALLOWCLIENTSPAWN),	// netcode-based
	DEFINE_DUMMY_FLAG(CLIENTSIDEONLY),	    // netcode-based
	DEFINE_DUMMY_FLAG(SERVERSIDEONLY),		// netcode-based
	DEFINE_DUMMY_FLAG(EXPLODEONDEATH),	    // seems useless
	*/
};

static FFlagDef InventoryFlagDefs[] =
{
	// Inventory flags
	DEFINE_FLAG(IF, QUIET, AInventory, ItemFlags),
	DEFINE_DUMMY_FLAG(NEVERLOCAL),	// [Doruk-Aksoy] UZDoom's: never a local item, and we have no local items
	DEFINE_FLAG(IF, AUTOACTIVATE, AInventory, ItemFlags),
	DEFINE_FLAG(IF, UNDROPPABLE, AInventory, ItemFlags),
	DEFINE_FLAG(IF, INVBAR, AInventory, ItemFlags),
	DEFINE_FLAG(IF, HUBPOWER, AInventory, ItemFlags),
	DEFINE_FLAG(IF, UNTOSSABLE, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ADDITIVETIME, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ALWAYSPICKUP, AInventory, ItemFlags),
	DEFINE_FLAG(IF, FANCYPICKUPSOUND, AInventory, ItemFlags),
	DEFINE_FLAG(IF, BIGPOWERUP, AInventory, ItemFlags),
	DEFINE_FLAG(IF, KEEPDEPLETED, AInventory, ItemFlags),
	DEFINE_FLAG(IF, IGNORESKILL, AInventory, ItemFlags),
	DEFINE_FLAG(IF, NOATTENPICKUPSOUND, AInventory, ItemFlags),
	DEFINE_FLAG(IF, PERSISTENTPOWER, AInventory, ItemFlags),
	DEFINE_FLAG(IF, RESTRICTABSOLUTELY, AInventory, ItemFlags),
	DEFINE_FLAG(IF, NEVERRESPAWN, AInventory, ItemFlags),
	DEFINE_FLAG(IF, NOSCREENFLASH, AInventory, ItemFlags),
	DEFINE_FLAG(IF, TOSSED, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ALWAYSRESPAWN, AInventory, ItemFlags),
	DEFINE_FLAG(IF, TRANSFER, AInventory, ItemFlags),	// [rc4l] uzdoom@de4097cc7
	DEFINE_FLAG(IF, UNCLEARABLE, AInventory, ItemFlags),	// [Doruk-Aksoy] UZDoom's, for ClearInventory.
	DEFINE_FLAG(IF, NOTELEPORTFREEZE, AInventory, ItemFlags),	// [Doruk-Aksoy] UZDoom's item flags
	DEFINE_FLAG(IF, NOSCREENBLINK, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ISARMOR, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ISHEALTH, AInventory, ItemFlags),
	DEFINE_FLAG(IF, ISKEYITEM, AInventory, ItemFlags),
	// [BB] New ST flags.
	DEFINE_FLAG(IF, FORCERESPAWNINSURVIVAL, AInventory, ItemFlags),

	DEFINE_DEPRECATED_FLAG(PICKUPFLASH),
	DEFINE_DEPRECATED_FLAG(INTERHUBSTRIP),};

static FFlagDef WeaponFlagDefs[] =
{
	// Weapon flags
	DEFINE_FLAG(WIF, NOAUTOFIRE, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, READYSNDHALF, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, DONTBOB, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, AXEBLOOD, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, NOALERT, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, AMMO_OPTIONAL, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, ALT_AMMO_OPTIONAL, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, PRIMARY_USES_BOTH, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, WIMPY_WEAPON, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, POWERED_UP, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, STAFF2_KICKBACK, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF_BOT, EXPLOSIVE, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, MELEEWEAPON, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF_BOT, BFG, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, CHEATNOTWEAPON, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, NO_AUTO_SWITCH, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, NOAUTOSWITCHTO, AWeapon, WeaponFlags),	// [Doruk-Aksoy] uzdoom@1a0398ae5
	DEFINE_FLAG(WIF, NODEATHDESELECT, AWeapon, WeaponFlags),	// [Doruk-Aksoy] UZDoom's weapon flags
	DEFINE_FLAG(WIF, NODEATHINPUT, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, AMMO_CHECKBOTH, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, NOAUTOAIM, AWeapon, WeaponFlags),
	DEFINE_FLAG(WIF, ALLOW_WITH_RESPAWN_INVUL, AWeapon, WeaponFlags), // [BB] Marks weapons that can be used while respawn invulnerability is active.
	DEFINE_FLAG(WIF, NOLMS, AWeapon, WeaponFlags), // [BB] Marks weapons that are not given to the player in LMS.
	DEFINE_FLAG(WIF, ALT_USES_BOTH, AWeapon, WeaponFlags),
};

static FFlagDef PlayerPawnFlagDefs[] =
{
	// PlayerPawn flags
	DEFINE_FLAG(PPF, NOTHRUSTWHENINVUL, APlayerPawn, PlayerFlags),
	DEFINE_FLAG(PPF, CANSUPERMORPH, APlayerPawn, PlayerFlags),
	DEFINE_FLAG(PPF, CROUCHABLEMORPH, APlayerPawn, PlayerFlags),
	DEFINE_FLAG(PPF, NOMORPHLIMITATIONS, APlayerPawn, PlayerFlags), // [Binary] Define +NOMORPHLIMITATIONS flag.
	DEFINE_FLAG(PPF, MAKEFOOTSTEPS, APlayerPawn, PlayerFlags), // [Doruk-Aksoy] uzdoom@12d1afcc4e
	DEFINE_DUMMY_FLAG(WEAPONLEVEL2ENDED),	// [Doruk-Aksoy] UZDoom's tome-ending state, which APowerWeaponLevel2::EndEffect handles directly here
};

static FFlagDef PowerSpeedFlagDefs[] =
{
	// PowerSpeed flags
	DEFINE_FLAG(PSF, NOTRAIL, APowerSpeed, SpeedFlags),
};

// [Doruk-Aksoy] UZDoom's BasicArmor flags: ALTSEMANTICS asks for Zandronum's armor pickup rules, which ours always follows.
static FFlagDef BasicArmorFlagDefs[] =
{
	DEFINE_DUMMY_FLAG(ALTSEMANTICS),
};

// [Doruk-Aksoy] uzdoom@1e950d75bdb73ea6fcc6cd614c0deb73369393ca: a light class's own flags, as UZDoom's ZScript names them.
static FFlagDef DynamicLightFlagDefs[] =
{
	DEFINE_FLAG(LF, ATTENUATE, ADynamicLight, lightflags),
	DEFINE_FLAG(LF, SPOT, ADynamicLight, lightflags),
	// [Doruk-Aksoy] The rest of UZDoom's dynlights.zs flags, the first three on the MF4 bits GLDEFS sets.
	DEFINE_FLAG2(MF4_SUBTRACTIVE, SUBTRACTIVE, ADynamicLight, flags4),
	DEFINE_FLAG2(MF4_ADDITIVE, ADDITIVE, ADynamicLight, flags4),
	DEFINE_FLAG2(MF4_DONTLIGHTSELF, DONTLIGHTSELF, ADynamicLight, flags4),
	DEFINE_FLAG(LF, NOSHADOWMAP, ADynamicLight, lightflags),
	DEFINE_FLAG(LF, DONTLIGHTACTORS, ADynamicLight, lightflags),
	DEFINE_FLAG(LF, DONTLIGHTOTHERS, ADynamicLight, lightflags),
	DEFINE_FLAG(LF, DONTLIGHTMAP, ADynamicLight, lightflags),
};

static const struct FFlagList { const PClass *Type; FFlagDef *Defs; int NumDefs; } FlagLists[] =
{
	{ RUNTIME_CLASS(AActor), 		ActorFlagDefs,		countof(ActorFlagDefs) },
	{ RUNTIME_CLASS(AInventory), 	InventoryFlagDefs,	countof(InventoryFlagDefs) },
	{ RUNTIME_CLASS(AWeapon), 		WeaponFlagDefs,	countof(WeaponFlagDefs) },
	{ RUNTIME_CLASS(APlayerPawn),	PlayerPawnFlagDefs,countof(PlayerPawnFlagDefs) },
	{ RUNTIME_CLASS(APowerSpeed),	PowerSpeedFlagDefs,countof(PowerSpeedFlagDefs) },
	{ RUNTIME_CLASS(ADynamicLight),	DynamicLightFlagDefs,countof(DynamicLightFlagDefs) },
	{ RUNTIME_CLASS(ABasicArmor),	BasicArmorFlagDefs,countof(BasicArmorFlagDefs) },
};
#define NUM_FLAG_LISTS (countof(FlagLists))

//==========================================================================
//
// Find a flag by name using a binary search
//
//==========================================================================
static FFlagDef *FindFlag (FFlagDef *flags, int numflags, const char *flag)
{
	int min = 0, max = numflags - 1;

	while (min <= max)
	{
		int mid = (min + max) / 2;
		int lexval = stricmp (flag, flags[mid].name);
		if (lexval == 0)
		{
			return &flags[mid];
		}
		else if (lexval > 0)
		{
			min = mid + 1;
		}
		else
		{
			max = mid - 1;
		}
	}
	return NULL;
}

//==========================================================================
//
// Finds a flag that may have a qualified name
//
//==========================================================================

FFlagDef *FindFlag (const PClass *type, const char *part1, const char *part2)
{
	FFlagDef *def;
	size_t i;

	if (part2 == NULL)
	{ // Search all lists
		for (i = 0; i < NUM_FLAG_LISTS; ++i)
		{
			if (type->IsDescendantOf (FlagLists[i].Type))
			{
				def = FindFlag (FlagLists[i].Defs, FlagLists[i].NumDefs, part1);
				if (def != NULL)
				{
					return def;
				}
			}
		}
	}
	else
	{ // Search just the named list
		for (i = 0; i < NUM_FLAG_LISTS; ++i)
		{
			if (stricmp (FlagLists[i].Type->TypeName.GetChars(), part1) == 0)
			{
				if (type->IsDescendantOf (FlagLists[i].Type))
				{
					return FindFlag (FlagLists[i].Defs, FlagLists[i].NumDefs, part2);
				}
				else
				{
					return NULL;
				}
			}
		}
	}
	return NULL;
}


//==========================================================================
//
// Gets the name of an actor flag 
//
//==========================================================================

const char *GetFlagName(unsigned int flagnum, int flagoffset)
{
	for(unsigned i = 0; i < countof(ActorFlagDefs); i++)
	{
		if (ActorFlagDefs[i].flagbit == flagnum && ActorFlagDefs[i].structoffset == flagoffset)
		{
			return ActorFlagDefs[i].name;
		}
	}
	return "(unknown)";	// return something printable
}

//==========================================================================
//
// Find a property by name using a binary search
//
//==========================================================================

FPropertyInfo *FindProperty(const char * string)
{
	int min = 0, max = properties.Size()-1;

	while (min <= max)
	{
		int mid = (min + max) / 2;
		int lexval = stricmp (string, properties[mid]->name);
		if (lexval == 0)
		{
			return properties[mid];
		}
		else if (lexval > 0)
		{
			min = mid + 1;
		}
		else
		{
			max = mid - 1;
		}
	}
	return NULL;
}

//==========================================================================
//
// [Kaori-Chani] features/net-snapshot: a function's name from its address,
// for a record that names the action a ghost's state called.
//
//==========================================================================

const char *FindFunctionName(actionf_p func)
{
	for (unsigned int i = 0; i < AFTable.Size(); ++i)
	{
		if (AFTable[i].Function == func)
			return AFTable[i].Name;
	}
	return NULL;
}

//==========================================================================
//
// Find a function by name using a binary search
//
//==========================================================================

AFuncDesc *FindFunction(const char * string)
{
	int min = 0, max = AFTable.Size()-1;

	while (min <= max)
	{
		int mid = (min + max) / 2;
		int lexval = stricmp (string, AFTable[mid].Name);
		if (lexval == 0)
		{
			return &AFTable[mid];
		}
		else if (lexval > 0)
		{
			min = mid + 1;
		}
		else
		{
			max = mid - 1;
		}
	}
	return NULL;
}


//==========================================================================
//
// Find a variable by name using a binary search
//
//==========================================================================

FVariableInfo *FindVariable(const char * string, const PClass *cls)
{
	int min = 0, max = variables.Size()-1;

	while (min <= max)
	{
		int mid = (min + max) / 2;
		int lexval;
		
		if (cls < variables[mid]->owner) lexval = -1;
		else if (cls > variables[mid]->owner) lexval = 1;
		else lexval = stricmp (string, variables[mid]->name);

		if (lexval == 0)
		{
			return variables[mid];
		}
		else if (lexval > 0)
		{
			min = mid + 1;
		}
		else
		{
			max = mid - 1;
		}
	}
	return NULL;
}


//==========================================================================
//
// Find an action function in AActor's table
//
//==========================================================================

PSymbolActionFunction *FindGlobalActionFunction(const char *name)
{
	PSymbol *sym = RUNTIME_CLASS(AActor)->Symbols.FindSymbol(name, false);
	if (sym != NULL && sym->SymbolType == SYM_ActionFunction)
		return static_cast<PSymbolActionFunction*>(sym);
	else
		return NULL;
}


//==========================================================================
//
// Sorting helpers
//
//==========================================================================

static int STACK_ARGS flagcmp (const void * a, const void * b)
{
	return stricmp( ((FFlagDef*)a)->name, ((FFlagDef*)b)->name);
}

static int STACK_ARGS propcmp(const void * a, const void * b)
{
	return stricmp( (*(FPropertyInfo**)a)->name, (*(FPropertyInfo**)b)->name);
}

static int STACK_ARGS funccmp(const void * a, const void * b)
{
	return stricmp( ((AFuncDesc*)a)->Name, ((AFuncDesc*)b)->Name);
}

static int STACK_ARGS varcmp(const void * a, const void * b)
{
	FVariableInfo *A = *(FVariableInfo**)a;
	FVariableInfo *B = *(FVariableInfo**)b;
	if (A->owner < B->owner) return -1;
	if (A->owner > B->owner) return 1;
	return stricmp(A->name, B->name);
}

//==========================================================================
//
// Initialization
//
//==========================================================================

void InitThingdef()
{
	// Sort the flag lists
	for (size_t i = 0; i < NUM_FLAG_LISTS; ++i)
	{
		qsort (FlagLists[i].Defs, FlagLists[i].NumDefs, sizeof(FFlagDef), flagcmp);
	}

	// Create a sorted list of properties
	if (properties.Size() == 0)
	{
		FAutoSegIterator probe(GRegHead, GRegTail);

		while (*++probe != NULL)
		{
			properties.Push((FPropertyInfo *)*probe);
		}
		properties.ShrinkToFit();
		qsort(&properties[0], properties.Size(), sizeof(properties[0]), propcmp);
	}

	// Create a sorted list of native action functions
	if (AFTable.Size() == 0)
	{
		FAutoSegIterator probe(ARegHead, ARegTail);

		while (*++probe != NULL)
		{
			AFTable.Push(*(AFuncDesc *)*probe);
		}
		AFTable.ShrinkToFit();
		qsort(&AFTable[0], AFTable.Size(), sizeof(AFTable[0]), funccmp);
	}

	// Create a sorted list of native variables
	if (variables.Size() == 0)
	{
		FAutoSegIterator probe(MRegHead, MRegTail);

		while (*++probe != NULL)
		{
			variables.Push((FVariableInfo *)*probe);
		}
		variables.ShrinkToFit();
		qsort(&variables[0], variables.Size(), sizeof(variables[0]), varcmp);
	}
}

