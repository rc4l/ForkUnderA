//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2016 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//		Map Objects, MObj, definition and handling.
//
//-----------------------------------------------------------------------------


#ifndef __P_MOBJ_H__
#define __P_MOBJ_H__

// Basics.
#include "features/relink-in-place/computation/relink_compute.h"
#include "features/chase-trim/computation/chasetrim_compute.h"   // [Doruk-Aksoy] BlockMemo
#include "features/actor-layout/mapresetstate.h"   // [Doruk-Aksoy] ZxMapResetState
#include "features/actor-layout/netdelta.h"   // [Doruk-Aksoy] ZxNetDelta
#include "features/actor-layout/computation/ownedblock_compute.h"   // [Doruk-Aksoy] ComputeBlockRead, ComputeBlockWrite
#include "tables.h"

// We need the thinker_t stuff.
#include "dthinker.h"


// States are tied to finite states are tied to animation frames.
#include "info.h"

#include "doomdef.h"
#include "textures/textures.h"
#include "r_data/renderstyle.h"
#include "s_sound.h"
#include "memarena.h"
#include "g_level.h"
#include "tflags.h"
#include "p_attackextent.h"
#include "features/hitshape/computation/hitshape_compute.h"

// [AK] Needed for std::numeric_limits in the IDList class.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <limits>
#include "features/netids/computation/netidsearch_compute.h"   // [rc4l] IDList's bitmap of free ids
#include "features/tid-hash/computation/tidhash_compute.h"   // [Doruk-Aksoy] kZxTidHashSize, ComputeTidBucket
#include "features/acs-handles/computation/handles_compute.h"   // [Doruk-Aksoy] HandleTable, which FActorIterator resolves a reference through
#include "features/decorate-uzdoom/computation/physicsprops_compute.h"   // [Doruk-Aksoy] ComputeBobPosition, ComputeBobStrength
#include "features/decorate-uzdoom/computation/exactvalue_compute.h"   // [Doruk-Aksoy] ExactValue
#include "features/attach-light/computation/attachlight_compute.h"   // [Doruk-Aksoy] UserLight
#include "features/fine-chase/computation/fly_compute.h"
#include "features/fine-chase/computation/steer_compute.h"   // [Doruk-Aksoy] Course
#include "features/smooth-steps/computation/stepglide_compute.h"   // [Doruk-Aksoy] StepGlide
#include "features/burrow/computation/burrow_compute.h"   // [MGOOOOOO] zx::burrow::BurrowRun
#include "features/actor-hold/computation/hold_compute.h"   // [Doruk-Aksoy] HoldRun

struct subsector_t;
//
// NOTES: AActor
//
// Actors are used to tell the refresh where to draw an image,
// tell the world simulation when objects are contacted,
// and tell the sound driver how to position a sound.
//
// The refresh uses the next and prev links to follow
// lists of things in sectors as they are being drawn.
// The sprite, frame, and angle elements determine which patch_t
// is used to draw the sprite if it is visible.
// The sprite and frame values are almost always set
// from state_t structures.
// The statescr.exe utility generates the states.h and states.c
// files that contain the sprite/frame numbers from the
// statescr.txt source file.
// The xyz origin point represents a point at the bottom middle
// of the sprite (between the feet of a biped).
// This is the default origin position for patch_ts grabbed
// with lumpy.exe.
// A walking creature will have its z equal to the floor
// it is standing on.
//
// The sound code uses the x,y, and sometimes z fields
// to do stereo positioning of any sound emitted by the actor.
//
// The play simulation uses the blocklinks, x,y,z, radius, height
// to determine when AActors are touching each other,
// touching lines in the map, or hit by trace lines (gunshots,
// lines of sight, etc).
// The AActor->flags element has various bit flags
// used by the simulation.
//
// Every actor is linked into a single sector
// based on its origin coordinates.
// The subsector_t is found with R_PointInSubsector(x,y),
// and the sector_t can be found with subsector->sector.
// The sector links are only used by the rendering code,
// the play simulation does not care about them at all.
//
// Any actor that needs to be acted upon by something else
// in the play world (block movement, be shot, etc) will also
// need to be linked into the blockmap.
// If the thing has the MF_NOBLOCK flag set, it will not use
// the block links. It can still interact with other things,
// but only as the instigator (missiles will run into other
// things, but nothing can run into a missile).
// Each block in the grid is 128*128 units, and knows about
// every line_t that it contains a piece of, and every
// interactable actor that has its origin contained.  
//
// A valid actor is an actor that has the proper subsector_t
// filled in for its xy coordinates and is linked into the
// sector from which the subsector was made, or has the
// MF_NOSECTOR flag set (the subsector_t needs to be valid
// even if MF_NOSECTOR is set), and is linked into a blockmap
// block or has the MF_NOBLOCKMAP flag set.
// Links should only be modified by the P_[Un]SetThingPosition()
// functions.
// Do not change the MF_NO* flags while a thing is valid.
//
// Any questions?
//

// --- mobj.flags ---
enum ActorFlag
{

	MF_SPECIAL			= 0x00000001,	// call P_SpecialThing when touched
	MF_SOLID			= 0x00000002,
	MF_SHOOTABLE		= 0x00000004,
	MF_NOSECTOR			= 0x00000008,	// don't use the sector links
										// (invisible but touchable)
	MF_NOBLOCKMAP		= 0x00000010,	// don't use the blocklinks
										// (inert but displayable)
	MF_AMBUSH			= 0x00000020,	// not activated by sound; deaf monster
	MF_JUSTHIT			= 0x00000040,	// try to attack right back
	MF_JUSTATTACKED		= 0x00000080,	// take at least one step before attacking
	MF_SPAWNCEILING		= 0x00000100,	// hang from ceiling instead of floor
	MF_NOGRAVITY		= 0x00000200,	// don't apply gravity every tic

// movement flags
	MF_DROPOFF			= 0x00000400,	// allow jumps from high places
	MF_PICKUP			= 0x00000800,	// for players to pick up items
	MF_NOCLIP			= 0x00001000,	// player cheat
	MF_INCHASE			= 0x00002000,	// [RH] used by A_Chase and A_Look to avoid recursion
	MF_FLOAT			= 0x00004000,	// allow moves to any height, no gravity
	MF_TELEPORT			= 0x00008000,	// don't cross lines or look at heights
	MF_MISSILE			= 0x00010000,	// don't hit same species, explode on block

	MF_DROPPED			= 0x00020000,	// dropped by a demon, not level spawned
	MF_SHADOW			= 0x00040000,	// actor is hard for monsters to see
	MF_NOBLOOD			= 0x00080000,	// don't bleed when shot (use puff)
	MF_CORPSE			= 0x00100000,	// don't stop moving halfway off a step
	MF_INFLOAT			= 0x00200000,	// floating to a height for a move, don't
										// auto float to target's height
	MF_INBOUNCE			= 0x00200000,	// used by Heretic bouncing missiles 

	MF_COUNTKILL		= 0x00400000,	// count towards intermission kill total
	MF_COUNTITEM		= 0x00800000,	// count towards intermission item total

	MF_SKULLFLY			= 0x01000000,	// skull in flight
	MF_NOTDMATCH		= 0x02000000,	// don't spawn in death match (key cards)

	MF_SPAWNSOUNDSOURCE	= 0x04000000,	// Plays missile's see sound at spawning object.
	MF_FRIENDLY			= 0x08000000,	// [RH] Friendly monsters for Strife (and MBF)
	MF_UNMORPHED		= 0x10000000,	// [RH] Actor is the unmorphed version of something else
	MF_NOLIFTDROP		= 0x20000000,	// [RH] Used with MF_NOGRAVITY to avoid dropping with lifts
	MF_STEALTH			= 0x40000000,	// [RH] Andy Baker's stealth monsters
	MF_ICECORPSE		= 0x80000000,	// a frozen corpse (for blasting) [RH] was 0x800000

	// --- dummies for unknown/unimplemented Strife flags ---
	// [rc4l] uzdoom@ca012bc9b moved this into the flags word: it is or'd with MF_SHADOW, and once
	// the words are typed it cannot live in the renderflags enum.
	MF_STRIFEx8000000 = 0,		// seems related to MF_SHADOW

};

// --- mobj.flags2 ---
enum ActorFlag2
{

	MF2_DONTREFLECT		= 0x00000001,	// this projectile cannot be reflected
	MF2_WINDTHRUST		= 0x00000002,	// gets pushed around by the wind specials
	MF2_DONTSEEKINVISIBLE=0x00000004,	// For seeker missiles: Don't home in on invisible/shadow targets
	MF2_BLASTED			= 0x00000008,	// actor will temporarily take damage from impact
	MF2_FLY				= 0x00000010,	// fly mode is active
	MF2_FLOORCLIP		= 0x00000020,	// if feet are allowed to be clipped
	MF2_SPAWNFLOAT		= 0x00000040,	// spawn random float z
	MF2_NOTELEPORT		= 0x00000080,	// does not teleport
	MF2_RIP				= 0x00000100,	// missile rips through solid targets
	MF2_PUSHABLE		= 0x00000200,	// can be pushed by other moving actors
	MF2_SLIDE			= 0x00000400,	// slides against walls
	MF2_ONMOBJ			= 0x00000800,	// actor is resting on top of another actor
	MF2_PASSMOBJ		= 0x00001000,	// Enable z block checking. If on,
										// this flag will allow the actor to
										// pass over/under other actors.
	MF2_CANNOTPUSH		= 0x00002000,	// cannot push other pushable mobjs
	MF2_THRUGHOST		= 0x00004000,	// missile will pass through ghosts [RH] was 8
	MF2_BOSS			= 0x00008000,	// mobj is a major boss

	MF2_DONTTRANSLATE	= 0x00010000,	// Don't apply palette translations
	MF2_NODMGTHRUST		= 0x00020000,	// does not thrust target when damaging
	MF2_TELESTOMP		= 0x00040000,	// mobj can stomp another
	MF2_FLOATBOB		= 0x00080000,	// use float bobbing z movement
	MF2_THRUACTORS		= 0x00100000,	// performs no actor<->actor collision checks
	MF2_IMPACT			= 0x00200000, 	// an MF_MISSILE mobj can activate SPAC_IMPACT
	MF2_PUSHWALL		= 0x00400000, 	// mobj can push walls
	MF2_MCROSS			= 0x00800000,	// can activate monster cross lines
	MF2_PCROSS			= 0x01000000,	// can activate projectile cross lines
	MF2_CANTLEAVEFLOORPIC=0x02000000,	// stay within a certain floor type
	MF2_NONSHOOTABLE	= 0x04000000,	// mobj is totally non-shootable, 
										// but still considered solid
	MF2_INVULNERABLE	= 0x08000000,	// mobj is invulnerable
	MF2_DORMANT			= 0x10000000,	// thing is dormant
	MF2_ARGSDEFINED		= 0x20000000,	// Internal flag used by DECORATE to signal that the 
										// args should not be taken from the mapthing definition
	MF2_SEEKERMISSILE	= 0x40000000,	// is a seeker (for reflection)
	MF2_REFLECTIVE		= 0x80000000,	// reflects missiles

};

// --- mobj.flags3 ---
enum ActorFlag3
{

	MF3_FLOORHUGGER		= 0x00000001,	// Missile stays on floor
	MF3_CEILINGHUGGER	= 0x00000002,	// Missile stays on ceiling
	MF3_NORADIUSDMG		= 0x00000004,	// Actor does not take radius damage
	MF3_GHOST			= 0x00000008,	// Actor is a ghost
	MF3_ALWAYSPUFF		= 0x00000010,	// Puff always appears, even when hit nothing
	MF3_SPECIALFLOORCLIP= 0x00000020,	// Actor uses floorclip for special effect (e.g. Wraith)
	MF3_DONTSPLASH		= 0x00000040,	// Thing doesn't make a splash
	MF3_NOSIGHTCHECK	= 0x00000080,	// Go after first acceptable target without checking sight
	MF3_DONTOVERLAP		= 0x00000100,	// Don't pass over/under other things with this bit set
	MF3_DONTMORPH		= 0x00000200,	// Immune to arti_egg
	MF3_DONTSQUASH		= 0x00000400,	// Death ball can't squash this actor
	MF3_EXPLOCOUNT		= 0x00000800,	// Don't explode until special2 counts to special1
	MF3_FULLVOLACTIVE	= 0x00001000,	// Active sound is played at full volume
	MF3_ISMONSTER		= 0x00002000,	// Actor is a monster
	MF3_SKYEXPLODE		= 0x00004000,	// Explode missile when hitting sky
	MF3_STAYMORPHED		= 0x00008000,	// Monster cannot unmorph
	MF3_DONTBLAST		= 0x00010000,	// Actor cannot be pushed by blasting
	MF3_CANBLAST		= 0x00020000,	// Actor is not a monster but can be blasted
	MF3_NOTARGET		= 0x00040000,	// This actor not targetted when it hurts something else
	MF3_DONTGIB			= 0x00080000,	// Don't gib this corpse
	MF3_NOBLOCKMONST	= 0x00100000,	// Can cross ML_BLOCKMONSTERS lines
	MF3_CRASHED			= 0x00200000,	// Actor entered its crash state
	MF3_FULLVOLDEATH	= 0x00400000,	// DeathSound is played full volume (for missiles)
	MF3_AVOIDMELEE		= 0x00800000,	// Avoids melee attacks (same as MBF's monster_backing but must be explicitly set)
	MF3_SCREENSEEKER    = 0x01000000,	// Fails the IsOkayToAttack test if potential target is outside player FOV
	MF3_FOILINVUL		= 0x02000000,	// Actor can hurt MF2_INVULNERABLE things
	MF3_NOTELEOTHER		= 0x04000000,	// Monster is unaffected by teleport other artifact
	MF3_BLOODLESSIMPACT	= 0x08000000,	// Projectile does not leave blood
	MF3_NOEXPLODEFLOOR	= 0x10000000,	// Missile stops at floor instead of exploding
	MF3_WARNBOT			= 0x20000000,	// Missile warns bot
	MF3_PUFFONACTORS	= 0x40000000,	// Puff appears even when hit bleeding actors
	MF3_HUNTPLAYERS		= 0x80000000,	// Used with TIDtoHate, means to hate players too

};

// --- mobj.flags4 ---
enum ActorFlag4
{

	MF4_NOHATEPLAYERS	= 0x00000001,	// Ignore player attacks
	MF4_QUICKTORETALIATE= 0x00000002,	// Always switch targets when hurt
	MF4_NOICEDEATH		= 0x00000004,	// Actor never enters an ice death, not even the generic one
	MF4_BOSSDEATH		= 0x00000008,	// A_FreezeDeathChunks calls A_BossDeath
	MF4_RANDOMIZE		= 0x00000010,	// Missile has random initial tic count
	MF4_NOSKIN			= 0x00000020,	// Player cannot use skins
	MF4_FIXMAPTHINGPOS	= 0x00000040,	// Fix this actor's position when spawned as a map thing
	MF4_ACTLIKEBRIDGE	= 0x00000080,	// Pickups can "stand" on this actor / cannot be moved by any sector action.
	MF4_STRIFEDAMAGE	= 0x00000100,	// Strife projectiles only do up to 4x damage, not 8x

	MF4_CANUSEWALLS		= 0x00000200,	// Can activate 'use' specials
	MF4_MISSILEMORE		= 0x00000400,	// increases the chance of a missile attack
	MF4_MISSILEEVENMORE	= 0x00000800,	// significantly increases the chance of a missile attack
	MF4_FORCERADIUSDMG	= 0x00001000,	// if put on an object it will override MF3_NORADIUSDMG
	MF4_DONTFALL		= 0x00002000,	// Doesn't have NOGRAVITY disabled when dying.
	MF4_SEESDAGGERS		= 0x00004000,	// This actor can see you striking with a dagger
	MF4_INCOMBAT		= 0x00008000,	// Don't alert others when attacked by a dagger
	MF4_LOOKALLAROUND	= 0x00010000,	// Monster has eyes in the back of its head
	MF4_STANDSTILL		= 0x00020000,	// Monster should not chase targets unless attacked?
	MF4_SPECTRAL		= 0x00040000,
	MF4_SCROLLMOVE		= 0x00080000,	// velocity has been applied by a scroller
	MF4_NOSPLASHALERT	= 0x00100000,	// Splashes don't alert this monster
	MF4_SYNCHRONIZED	= 0x00200000,	// For actors spawned at load-time only: Do not randomize tics
	MF4_NOTARGETSWITCH	= 0x00400000,	// monster never switches target until current one is dead
	MF4_VFRICTION		= 0x00800000,	// Internal flag used by A_PainAttack to push a monster down
	MF4_DONTHARMCLASS	= 0x01000000,	// Don't hurt one's own kind with explosions (hitscans, too?)
	MF4_SHIELDREFLECT	= 0x02000000,
	MF4_DEFLECT			= 0x04000000,	// different projectile reflection styles
	MF4_ALLOWPARTICLES	= 0x08000000,	// this puff type can be replaced by particles
	MF4_NOEXTREMEDEATH	= 0x10000000,	// this projectile or weapon never gibs its victim
	MF4_EXTREMEDEATH	= 0x20000000,	// this projectile or weapon always gibs its victim
	MF4_FRIGHTENED		= 0x40000000,	// Monster runs away from player
	MF4_BOSSSPAWNED		= 0x80000000,	// Spawned by a boss spawn cube
	
};

// --- mobj.flags5 ---
enum ActorFlag5
{

	MF5_DONTDRAIN		= 0x00000001,	// cannot be drained health from.
	MF5_GETOWNER		= 0x00000002,	// [Doruk-Aksoy] uzdoom: a fast projectile's trail takes its shooter as target, not the projectile.
	MF5_NODROPOFF		= 0x00000004,	// cannot drop off under any circumstances.
	MF5_NOFORWARDFALL	= 0x00000008,	// Does not make any actor fall forward by being damaged by this, nor falls forward itself
	MF5_COUNTSECRET		= 0x00000010,	// From Doom 64: actor acts like a secret
	MF5_AVOIDINGDROPOFF = 0x00000020,	// Used to move monsters away from dropoffs
	MF5_NODAMAGE		= 0x00000040,	// Actor can be shot and reacts to being shot but takes no damage
	MF5_CHASEGOAL		= 0x00000080,	// Walks to goal instead of target if a valid goal is set.
	MF5_BLOODSPLATTER	= 0x00000100,	// Blood splatter like in Raven's games.
	MF5_OLDRADIUSDMG	= 0x00000200,	// Use old radius damage code (for barrels and boss brain)
	MF5_DEHEXPLOSION	= 0x00000400,	// Use the DEHACKED explosion options when this projectile explodes
	MF5_PIERCEARMOR		= 0x00000800,	// Armor doesn't protect against damage from this actor
	MF5_NOBLOODDECALS	= 0x00001000,	// Actor bleeds but doesn't spawn blood decals
	MF5_USESPECIAL		= 0x00002000,	// Actor executes its special when being 'used'.
	MF5_NOPAIN			= 0x00004000,	// If set the pain state won't be entered
	MF5_ALWAYSFAST		= 0x00008000,	// always uses 'fast' attacking logic
	MF5_NEVERFAST		= 0x00010000,	// never uses 'fast' attacking logic
	MF5_ALWAYSRESPAWN	= 0x00020000,	// always respawns, regardless of skill setting
	MF5_NEVERRESPAWN	= 0x00040000,	// never respawns, regardless of skill setting
	MF5_DONTRIP			= 0x00080000,	// Ripping projectiles explode when hitting this actor
	MF5_NOINFIGHTING	= 0x00100000,	// This actor doesn't switch target when it's hurt 
	MF5_NOINTERACTION	= 0x00200000,	// Thing is completely excluded from any gameplay related checks
	MF5_NOTIMEFREEZE	= 0x00400000,	// Actor is not affected by time freezer
	MF5_PUFFGETSOWNER	= 0x00800000,	// [BB] Sets the owner of the puff to the player who fired it
	MF5_SPECIALFIREDAMAGE=0x01000000,	// Special treatment of PhoenixFX1 turned into a flag to remove
										// dependence of main engine code of specific actor types.
	MF5_SUMMONEDMONSTER	= 0x02000000,	// To mark the friendly Minotaur. Hopefully to be generalized later.
	MF5_NOVERTICALMELEERANGE=0x04000000,// Does not check vertical distance for melee range
	MF5_BRIGHT			= 0x08000000,	// Actor is always rendered fullbright
	MF5_CANTSEEK		= 0x10000000,	// seeker missiles cannot home in on this actor
	MF5_INCONVERSATION	= 0x20000000,	// Actor is having a conversation
	MF5_PAINLESS		= 0x40000000,	// Actor always inflicts painless damage.
	MF5_MOVEWITHSECTOR	= 0x80000000,	// P_ChangeSector() will still process this actor if it has MF_NOBLOCKMAP

};

// --- mobj.flags6 ---
enum ActorFlag6
{

	MF6_NOBOSSRIP		= 0x00000001,	// For rippermissiles: Don't rip through bosses.
	MF6_THRUSPECIES		= 0x00000002,	// Actors passes through other of the same species.
	MF6_MTHRUSPECIES	= 0x00000004,	// Missile passes through actors of its shooter's species.
	MF6_FORCEPAIN		= 0x00000008,	// forces target into painstate (unless it has the NOPAIN flag)
	MF6_NOFEAR			= 0x00000010,	// Not scared of frightening players
	MF6_BUMPSPECIAL		= 0x00000020,	// Actor executes its special when being collided (as the ST flag)
	MF6_DONTHARMSPECIES = 0x00000040,	// Don't hurt one's own species with explosions (hitscans, too?)
	MF6_STEPMISSILE		= 0x00000080,	// Missile can "walk" up steps
	MF6_NOTELEFRAG		= 0x00000100,	// [HW] Actor can't be telefragged
	MF6_TOUCHY			= 0x00000200,	// From MBF: killough 11/98: dies when solids touch it
	MF6_CANJUMP			= 0x00000400,	// From MBF: a dedicated flag instead of the BOUNCES+FLOAT+sentient combo
	MF6_JUMPDOWN		= 0x00000800,	// From MBF: generalization of dog behavior wrt. dropoffs.
	MF6_VULNERABLE		= 0x00001000,	// Actor can be damaged (even if not shootable).
	MF6_ARMED			= 0x00002000,	// From MBF: Object is armed (for MF6_TOUCHY objects)
	MF6_FALLING			= 0x00004000,	// From MBF: Object is falling (for pseudotorque simulation)
	MF6_LINEDONE		= 0x00008000,	// From MBF: Object has already run a line effect
	MF6_NOTRIGGER		= 0x00010000,	// actor cannot trigger any line actions
	MF6_SHATTERING		= 0x00020000,	// marks an ice corpse for forced shattering
	MF6_KILLED			= 0x00040000,	// Something that was killed (but not necessarily a corpse)
	MF6_BLOCKEDBYSOLIDACTORS = 0x00080000, // Blocked by solid actors, even if not solid itself
	MF6_ADDITIVEPOISONDAMAGE	= 0x00100000,
	MF6_ADDITIVEPOISONDURATION	= 0x00200000,
	MF6_NOMENU			= 0x00400000,	// Player class should not appear in the class selection menu.
	MF6_BOSSCUBE		= 0x00800000,	// Actor spawned by A_BrainSpit, flagged for timefreeze reasons.
	MF6_SEEINVISIBLE	= 0x01000000,	// Monsters can see invisible player.
	MF6_DONTCORPSE		= 0x02000000,	// [RC] Don't autoset MF_CORPSE upon death and don't force Crash state change.
	MF6_POISONALWAYS	= 0x04000000,	// Always apply poison, even when target can't take the damage.
	MF6_DOHARMSPECIES	= 0x08000000,	// Do hurt one's own species with projectiles.
	MF6_INTRYMOVE		= 0x10000000,	// Executing P_TryMove
	MF6_NOTAUTOAIMED	= 0x20000000,	// Do not subject actor to player autoaim.
	MF6_NOTONAUTOMAP	= 0x40000000,	// will not be shown on automap with the 'scanner' powerup.
	MF6_RELATIVETOFLOOR	= 0x80000000,	// [RC] Make flying actors be affected by lifts.

};

// --- mobj.flags7 ---
enum ActorFlag7
{

	MF7_NEVERTARGET		= 0x00000001,	// can not be targetted at all, even if monster friendliness is considered.
	MF7_NOTELESTOMP		= 0x00000002,	// cannot telefrag under any circumstances (even when set by MAPINFO)
	MF7_ALWAYSTELEFRAG	= 0x00000004,	// will unconditionally be telefragged when in the way. Overrides all other settings.
	MF7_HANDLENODELAY	= 0x00000008,	// respect NoDelay state flag
	// [rc4l] uzdoom@d1dc6fd59
	MF7_BUDDHA			= 0x00000040,	// Behaves just like the buddha cheat.
	MF7_FOILBUDDHA		= 0x00000080,	// Similar to FOILINVUL, foils buddha mode.
	MF7_WEAPONSPAWN		= 0x00000010,	// subject to DF_NO_COOP_WEAPON_SPAWN dmflag
	MF7_HARMFRIENDS		= 0x00000020,	// [rc4l] uzdoom@5ac7e4fc3: is allowed to harm friendly monsters.
	// [rc4l] uzdoom@f802d7a44, renamed by 6073adbee and fixed by 774db445e -- landed as the
	// settled DONTTHRUST form rather than replaying FULLMASS and renaming it.
	MF7_DONTTHRUST		= 0x00000100,	// Thrusting functions do not take, and do not give thrust (damage) to actors with this flag.
	MF7_ALLOWPAIN		= 0x00000200,	// [rc4l] uzdoom@2e085b231
	MF7_THRUREFLECT		= 0x00000800,	// [rc4l] uzdoom@e5340ad63: reflective actors let missiles pass without slowing or turning.
	MF7_MIRRORREFLECT	= 0x00001000,	// [rc4l] uzdoom@533ae9593: reflected missile is turned a flat 180 degrees.
	MF7_AIMREFLECT		= 0x00002000,	// [rc4l] uzdoom@533ae9593: reflected missile is aimed straight back at whoever fired it.
	MF7_CAUSEPAIN		= 0x00000400,	// [rc4l] uzdoom@b54b18c8c: damage sources with this can cause the same effect as ALLOWPAIN.

	MF7_HITTARGET		= 0x00004000,	// The actor the projectile dies on is set to target, provided it's targetable anyway.
	MF7_HITMASTER		= 0x00008000,	// Same as HITTARGET, except it's master instead of target.
	MF7_HITTRACER		= 0x00010000,	// Same as HITTARGET, but for tracer.
	// [Doruk-Aksoy] MF7 to MF9 hold UZDoom's bits exactly, ours living in fua_flags, so upstream flag ports apply verbatim (old saves are moved by features/decorate-uzdoom/computation/flagrehome_compute.h).
	MF7_FLYCHEAT		= 0x00020000,	// must be part of the actor so that it can be tracked properly
	MF7_NODECAL			= 0x00040000,	// [ZK] Forces puff to have no impact decal
	MF7_FORCEDECAL		= 0x00080000,	// [ZK] Forces P_LineAttack to use the puff's decal, even if the player's weapon has a decal defined
	MF7_LAXTELEFRAGDMG	= 0x00100000,	// [MC] Telefrag damage can be reduced.
	MF7_ICESHATTER		= 0x00200000,	// [MC] Shatters ice corpses regardless of damagetype.
	MF7_ALLOWTHRUFLAGS	= 0x00400000,	// [MC] Allow THRUACTORS and the likes on puffs to prevent mod breakage.
	MF7_SPRITEANGLE		= 0x02000000,	// [MC] Utilize the SpriteAngle property and lock the rotation to the degrees specified.
	MF7_SMASHABLE		= 0x04000000,	// dies if hitting the floor.
	MF7_NOSHIELDREFLECT = 0x08000000,	// will not be reflected by shields.
	MF7_FORCEZERORADIUSDMG = 0x10000000,// passes zero radius damage on to P_DamageMobj.
	MF7_NOINFIGHTSPECIES = 0x20000000,	// don't start infights with one's own species.
	MF7_FORCEINFIGHTING	= 0x40000000,	// overrides a map setting of 'no infighting'.

	// [BB] Out of order ZDoom backport.
	MF7_USEKILLSCRIPTS	= 0x00800000,	// [JM] Use "KILL" Script on death if not forced by GameInfo.
	MF7_NOKILLSCRIPTS	= 0x01000000,	// [JM] No "KILL" Script on death whatsoever, even if forced by GameInfo.

	// [BC] More object flags for Skulltag.

	// Object can only be picked up by blue team members.
	STFL_BLUETEAM		= 0x00000001,

	// Object can only be picked up by red team members.
	STFL_REDTEAM		= 0x00000002,

	// Object can be pulled by players.
	//STFL_PULLABLE		= 0x00000004,

	// Execute this object's special when player hits the use key in front of it.
	//STFL_USESPECIAL		= 0x00000008,

	// Object impales players that fall on it.
	//STFL_IMPALE			= 0x00000010,

	// Execute this object's special when a players bumps into it.
	//STFL_BUMPSPECIAL	= 0x00000020,

	// *** THE FOLLOWING FLAGS ARE IDENTIFERS FOR BOTS ***
	// ... eh, there's probably a better way to do this.
	// Object is a health item (stimpack, medkit, etc.).
	STFL_BASEHEALTH		= 0x00000020,

	// Object is a health item that can heal beyond the normal amount (soulsphere, etc.).
	STFL_SUPERHEALTH	= 0x00000040,

	// Object is an armor item (green armor, etc.).
	STFL_BASEARMOR		= 0x00000080,

	// Object is an armor item that gives armor beyond the normal amount (blue armor, etc.).
	STFL_SUPERARMOR		= 0x00000100,

	// Object is some kind of enemy. Kill it!
	//STFL_ENEMY			= 0x00000200,

	// Object is a rune.
	//STFL_RUNE			= 0x00000400,

	// Object is a powerup.
	//STFL_POWERUP		= 0x00000800,

	// Object is ammo.
	//STFL_AMMO			= 0x00001000,

	// Object is a score pillar in Skulltag.
	STFL_SCOREPILLAR	= 0x00002000,

	// Object is a weapon.
	//STFL_WEAPON			= 0x00004000,

	// Object is a key.
	//STFL_KEY			= 0x00008000,

	// Object is a node.
	STFL_NODE			= 0x00010000,

	// *** END OF IDENTIFIERS ***
	// [BB] Object uses "weapons/grbnce" as bounce sound.
	STFL_USESTBOUNCESOUND		= 0x00020000,

	// Object explodes on death.
	STFL_EXPLODEONDEATH		= 0x00040000,

	// This object was spawned when the map loaded.
	STFL_LEVELSPAWNED		= 0x00080000,

	// Has the object moved from its original position on the map?
	STFL_POSITIONCHANGED	= 0x00100000,

	// [BB] The actor is an obsolete spectator body, that should be deleted once the player is reborn.
	STFL_OBSOLETE_SPECTATOR_BODY		= 0x00200000,

	// [CK] For making a player class not identifiable
	STFL_DONTIDENTIFYTARGET		= 0x00400000,

	// [BB] Hidden by HideOrDestroyIfSafe(), will be restored when the map is reset.
	STFL_HIDDEN_INSTEAD_OF_DESTROYED		= 0x00800000,

	// [AK] This actor may (not) trigger GAMEEVENT_ACTOR_SPAWNED upon spawning.
	STFL_USESPAWNEVENTSCRIPT	= 0x01000000,
	STFL_NOSPAWNEVENTSCRIPT		= 0x02000000,

	// [AK] This actor may (not) trigger the GAMEEVENT_ACTOR_DAMAGED event type.
	STFL_USEDAMAGEEVENTSCRIPT	= 0x04000000,
	STFL_NODAMAGEEVENTSCRIPT	= 0x08000000,

	// [AK] This projectile will always collide/push the shooter's allies, even if sv_shootthroughallies
	// or sv_dontpushallies are enabled.
	STFL_FORCEALLYCOLLISION		= 0x10000000,

	// [AK] This actor was spawned by a random spawner.
	STFL_RANDOMSPAWNED			= 0x20000000,

	// [Kaori-Chani] features/net-snapshot: a legacy actor whose snapshot mirror is drawn in its
	// place, so its own Tick and render are pure cost; nothing sets it yet.
	STFL_SNAPGHOSTHIDDEN		= 0x40000000,

	// [Doruk-Aksoy] features/mbf21: its class's items were dropped, until Revive takes the flag away.
	STFL_ITEMSDROPPED			= 0x80000000,

// More flags for Skulltag... these having to do with the network.

	// This object does not have a network ID.
	NETFL_NONETID			= 0x00000001,

	// If this object is placed on a map, allow clients to spawn it on their own without
	// the server having to tell them to spawn it.
	NETFL_ALLOWCLIENTSPAWN	= 0x00000002,

	// Tell clients what this thing's arguments are, because they are important.
	NETFL_UPDATEARGUMENTS	= 0x00000004,

	// Handle the pickup of this item in a "special" way.
	NETFL_SPECIALPICKUP		= 0x00000008,

	// [BB] This actor was only spawned by the clients or is supposed to be.
	// The server doesn't spawn it at all.
	// Only use it on actors that don't affect the game in any way (visuals aside).
	NETFL_CLIENTSIDEONLY		= 0x00000010,

	// [BB] This actor was only spawned by the server or is supposed to be.
	// The clients don't spawn it at all.
	// Only use it on actors that are always invisible and don't block the movement of players.
	NETFL_SERVERSIDEONLY		= 0x00000020,

	// [BB] This actor just bounced off another actor and needs special treatment.
	NETFL_BOUNCED_OFF_ACTOR		= 0x00000040,

	// [BB] The clients have already destroyed this actor and thus it needs special treatment
	// (used for respawning barrels).
	NETFL_DESTROYED_ON_CLIENT		= 0x00000080,

	// [Kaori-Chani] features/net-snapshot: a ghost mirror, a render stand-in never subject to
	// gameplay; nothing sets it yet.
	NETFL_MIRROR				= 0x00000100,

	// [BC] End of new ST flags.

};

// --- mobj.renderflags ---
enum ActorRenderFlag
{

	RF_XFLIP			= 0x0001,	// Flip sprite horizontally
	RF_YFLIP			= 0x0002,	// Flip sprite vertically
	RF_ONESIDED			= 0x0004,	// Wall/floor sprite is visible from front only
	RF_RANDOMPOWERUPHACK	= 0x0008,	// [BC] This actor uses the random powerup hack: offsets are centered.
	RF_FULLBRIGHT		= 0x0010,	// Sprite is drawn at full brightness

	RF_RELMASK			= 0x0300,	// ---Relative z-coord for bound actors (these obey texture pegging)
	RF_RELABSOLUTE		= 0x0000,	// Actor z is absolute
	RF_RELUPPER			= 0x0100,	// Actor z is relative to upper part of wall
	RF_RELLOWER			= 0x0200,	// Actor z is relative to lower part of wall
	RF_RELMID			= 0x0300,	// Actor z is relative to middle part of wall

	RF_CLIPMASK			= 0x0c00,	// ---Clipping for bound actors
	RF_CLIPFULL			= 0x0000,	// Clip sprite to full height of wall
	RF_CLIPUPPER		= 0x0400,	// Clip sprite to upper part of wall
	RF_CLIPMID			= 0x0800,	// Clip sprite to mid part of wall
	RF_CLIPLOWER		= 0x0c00,	// Clip sprite to lower part of wall

	RF_DECALMASK		= RF_RELMASK|RF_CLIPMASK,

	RF_SPRITETYPEMASK	= 0x7000,	// ---Different sprite types, not all implemented
	RF_FACESPRITE		= 0x0000,	// Face sprite
	RF_WALLSPRITE		= 0x1000,	// Wall sprite
	RF_FLOORSPRITE		= 0x2000,	// Floor sprite
	RF_VOXELSPRITE		= 0x3000,	// Voxel object
	RF_INVISIBLE		= 0x8000,	// Don't bother drawing this actor

	RF_FORCEYBILLBOARD		= 0x10000,	// [BB] OpenGL only: draw with y axis billboard, i.e. anchored to the floor (overrides r_billboard_mode setting)
	RF_FORCEXYBILLBOARD		= 0x20000,	// [BB] OpenGL only: draw with xy axis billboard, i.e. unanchored (overrides r_billboard_mode setting)
	RF_ROLLSPRITE			= 0x40000,	// [rc4l] uzdoom: [marrub] roll the sprite billboard around the sight vector
	// [Doruk-Aksoy] UZDoom's remaining bits, bit for bit, so its render flags port verbatim (older saves move by features/decorate-uzdoom/computation/flagrehome_compute.h).
	RF_DONTFLIP			= 0x00080000,	// Don't flip it when viewed from behind.
	RF_ROLLCENTER		= 0x00100000, // Rotate from the center of sprite instead of offsets
	RF_MASKROTATION		= 0x00200000, // [MC] Only draw the actor when viewed from a certain angle range.
	RF_ABSMASKANGLE		= 0x00400000, // [MC] The mask rotation does not offset by the actor's angle.
	RF_ABSMASKPITCH		= 0x00800000, // [MC] The mask rotation does not offset by the actor's pitch.
	RF_INTERPOLATEANGLES = 0x01000000, // [MC] Allow interpolation of the actor's angle, pitch and roll.
	RF_MAYBEINVISIBLE	= 0x02000000,
	RF_DONTINTERPOLATE	= 0x04000000,	// no render interpolation ever!
	RF_SPRITEFLIP		= 0x08000000,	// sprite flipped on x-axis
	RF_ZDOOMTRANS		= 0x10000000,	// is not normally transparent in Vanilla Doom
	RF_CASTSPRITESHADOW = 0x20000000,	// actor will cast a sprite shadow
	RF_NOINTERPOLATEVIEW = 0x40000000,	// don't interpolate the view next frame if this actor is a camera.
	RF_NOSPRITESHADOW	= 0x80000000,	// actor will not cast a sprite shadow
};

// [Doruk-Aksoy] UZDoom's renderflags2, bit for bit.
enum ActorRenderFlag2
{
	RF2_INVISIBLEINMIRRORS		= 0x0001,	// [Nash] won't render in mirrors
	RF2_ONLYVISIBLEINMIRRORS	= 0x0002,	// [Nash] only renders in mirrors
	RF2_BILLBOARDFACECAMERA		= 0x0004,	// Sprite billboard face camera (override gl_billboard_faces_camera)
	RF2_BILLBOARDNOFACECAMERA	= 0x0008,	// Sprite billboard face camera angle (override gl_billboard_faces_camera)
	RF2_FLIPSPRITEOFFSETX		= 0x0010,
	RF2_FLIPSPRITEOFFSETY		= 0x0020,
	RF2_CAMFOLLOWSPLAYER		= 0x0040,	// Matches the cam's base position and angles to the main viewpoint.
	RF2_ISOMETRICSPRITES		= 0x0080,
	RF2_SQUAREPIXELS			= 0x0100,	// apply +ROLLSPRITE scaling math so that non rolling sprites get the same scaling
	RF2_STRETCHPIXELS			= 0x0200,	// don't apply SQUAREPIXELS for ROLLSPRITES
	RF2_LIGHTMULTALPHA			= 0x0400,	// attached lights use alpha as intensity multiplier
	RF2_ANGLEDROLL				= 0x0800,	// Sprite roll amount depends on (actor.Angle - actor.AngledRollOffset)
	RF2_INTERPOLATESCALE		= 0x1000,
	RF2_INTERPOLATEALPHA		= 0x2000,
	RF2_NODYNAMICLIGHTING		= 0x4000,	// [MC] Disable dynamic lighting effects on sprites/models
};

// [Doruk-Aksoy] UZDoom's flags8, bit for bit; the MBF21 boss and full-volume flags are its own (MBF21 FULLVOLSOUNDS sets MF3_FULLVOLDEATH for the death sound, as UZDoom).
enum ActorFlag8
{
	MF8_FRIGHTENING		= 0x00000001,	// for those moments when halloween just won't do
	MF8_INSCROLLSEC		= 0x00000002,	// actor is partially inside a scrolling sector
	MF8_BLOCKASPLAYER	= 0x00000004,	// actor is blocked by player-blocking lines even if not a player
	MF8_DONTFACETALKER	= 0x00000008,	// don't alter the angle to face the player in conversations
	MF8_HITOWNER		= 0x00000010,	// projectile can hit the actor that fired it
	MF8_NOFRICTION		= 0x00000020,	// friction doesn't apply to the actor at all
	MF8_NOFRICTIONBOUNCE	= 0x00000040,	// don't bounce off walls when on icy floors
	MF8_RETARGETAFTERSLAM	= 0x00000080,	// Forces jumping to the idle state after slamming into something
	MF8_RECREATELIGHTS	= 0x00000100,	// Internal flag that signifies that the light attachments need to be recreated
	MF8_STOPRAILS		= 0x00000200,	// [MC] Prevent rails from going further if an actor has this flag.
	MF8_ABSVIEWANGLES	= 0x00000400,	// [MC] By default view angle/pitch/roll is an offset. This will make it absolute instead.
	MF8_FALLDAMAGE		= 0x00000800,	// Monster will take fall damage regardless of map settings.
	MF8_MINVISIBLE		= 0x00001000,	// Actor not visible to monsters
	MF8_MVISBLOCKED		= 0x00002000,	// Monster(only) sight checks to actor always fail
	MF8_ALLOWTHRUBITS	= 0x00008000,	// [MC] Enable ThruBits property
	MF8_FULLVOLSEE		= 0x00010000,	// [MBF21] see sound plays at full volume
	MF8_E1M8BOSS		= 0x00020000,	// [MBF21] E1M8 boss (Baron-like: lower floor tag 666 on death)
	MF8_E2M8BOSS		= 0x00040000,	// [MBF21] E2M8 boss (Cyberdemon-like: exit on death)
	MF8_E3M8BOSS		= 0x00080000,	// [MBF21] E3M8 boss (Mastermind-like: exit on death)
	MF8_E4M8BOSS		= 0x00100000,	// [MBF21] E4M8 boss (Mastermind-like: lower floor tag 666)
	MF8_E4M6BOSS		= 0x00200000,	// [MBF21] E4M6 boss (Cyberdemon-like: open tag 666 on death)
	MF8_MAP07BOSS1		= 0x00400000,	// [MBF21] MAP07 tag 666 boss (Mancubus-like)
	MF8_MAP07BOSS2		= 0x00800000,	// [MBF21] MAP07 tag 667 boss (Arachnotron-like)
	MF8_AVOIDHAZARDS	= 0x01000000,	// MBF AI enhancement.
	MF8_STAYONLIFT		= 0x02000000,	// MBF AI enhancement.
	MF8_DONTFOLLOWPLAYERS	= 0x04000000,	// [inkoalawetrust] Friendly monster will not follow players.
	MF8_SEEFRIENDLYMONSTERS	= 0x08000000,	// [inkoalawetrust] Hostile monster can see friendly monsters.
	MF8_CROSSLINECHECK	= 0x10000000,	// [MC] Enables CanCrossLine virtual
	MF8_MASTERNOSEE		= 0x20000000,	// Don't show object in first person if their master is the current camera.
	MF8_ADDLIGHTLEVEL	= 0x40000000,	// [MC] Actor light level is additive with sector.
	MF8_ONLYSLAMSOLID	= 0x80000000,	// [B] Things with skullfly will ignore non-solid Actors.
};

// [Doruk-Aksoy] UZDoom's flags9, bit for bit.
enum ActorFlag9
{
	MF9_SHADOWAIM			= 0x00000001,	// [inkoalawetrust] Monster still gets aim penalty from aiming at shadow actors even with MF6_SEEINVISIBLE on.
	MF9_DOSHADOWBLOCK		= 0x00000002,	// [inkoalawetrust] Should the monster look for SHADOWBLOCK actors ?
	MF9_SHADOWBLOCK			= 0x00000004,	// [inkoalawetrust] Actors in the line of fire with this flag trigger the MF_SHADOW aiming penalty.
	MF9_SHADOWAIMVERT		= 0x00000008,	// [inkoalawetrust] Monster aim is also offset vertically when aiming at shadow actors.
	MF9_DECOUPLEDANIMATIONS	= 0x00000010,	// [Jay] Decouple model animations from states
	MF9_NOSECTORDAMAGE		= 0x00000020,	// [inkoalawetrust] Actor ignores any sector-based damage (i.e damaging floors, NOT crushers)
	MF9_ISPUFF				= 0x00000040,	// [AA] Set on actors by P_SpawnPuff
	MF9_FORCESECTORDAMAGE	= 0x00000080,	// [inkoalawetrust] Actor ALWAYS takes hurt floor damage if there's any.
	MF9_NOAUTOOFFSKULLFLY	= 0x00000100,	// Don't automatically disable MF_SKULLFLY if velocity is 0.
	MF9_COMPATSOULCOUNT		= 0x00000200,	// [Doruk-Aksoy] uzdoom@4b3f20bdab: compat_nocountlost leaves it out of the kill count
};

// [MGOOOOOO] ZandroX-owned actor flags, in fua_flags since upstream took flags9. See features/ripper/README.md for the ripper set.
enum
{
	FUAF_NORIPSOUND		= 0x00000001,	// ripper makes no sound at all when it rips
	FUAF_RIPEXPLODEONLIMIT = 0x00000002,	// spent rip budget detonates the ripper instead of ghosting
	FUAF_RIPPERNOPAIN	= 0x00000004,	// rips never induce pain; the terminal explosion still can
	FUAF_RIPSOUNDNORESTART = 0x00000008,	// let the rip sound finish instead of restarting it every tic
	FUAF_USERIPSTATE		= 0x00000010,	// enter the Rip state after ripping, like +USEBOUNCESTATE
	// [MGOOOOOO] The burrow set (features/burrow): four surfaces in zx::burrow::Surface's order, then how it ends and the path it takes.
	FUAF_CANBURROWWALLS	= 0x00000020,	// burrows through walls, a line's face
	FUAF_CANBURROWFLOORS	= 0x00000040,	// burrows down through floors
	FUAF_CANBURROWCEILINGS = 0x00000080,	// burrows up through ceilings
	FUAF_CANBURROW3DFLOORS = 0x00000100,	// burrows through solid 3D floors, their sides, tops and bottoms
	FUAF_CANBURROW		= 0x000001E0,	// all four surfaces
	FUAF_BURROWDEADENDS	= 0x00000200,	// with no way out in reach, digs in and dies there instead of exploding at the face
	FUAF_BURROWGRAVITY	= 0x00000400,	// keeps its gravity arc inside the solid instead of a straight line
	FUAF_BOUNCEBEFOREBURROW = 0x00000800,	// bounces where it can, burrowing only where it would not bounce or its last bounce would end it
	// [MGOOOOOO] The sticky set (features/sticky): four surfaces in zx::sticky::Surface's order, then whom it spares, how it rides, and the victim's refusal.
	FUAF_STICKTOWALLS	= 0x00001000,	// sticks to a wall it strikes
	FUAF_STICKTOFLOORS	= 0x00002000,	// sticks to a floor it falls onto
	FUAF_STICKTOCEILINGS	= 0x00004000,	// sticks to a ceiling it rises into
	FUAF_STICKTOACTORS	= 0x00008000,	// sticks to an actor it strikes
	FUAF_STICKY			= 0x0000F000,	// all four surfaces
	FUAF_STICKENEMIESONLY = 0x00010000,	// explodes on the shooter's allies, sticking to enemies alone
	FUAF_STICKFOLLOWANGLE = 0x00020000,	// its offset and facing turn with its host
	FUAF_STICKPASTDEATH	= 0x00040000,	// stays on a host that died, until the body is gone
	FUAF_STICKFACESURFACE = 0x00080000,	// turns to face out of what it stuck to
	FUAF_STICKPROOF		= 0x00100000,	// on the victim: nothing sticks to it
	FUAF_EFFECT			= 0x00200000,	// [Doruk-Aksoy] FUA_EFFECT: cosmetic, kept as a record in features/effects' pool instead of a thinker
	FUAF_RECORDSTATEBITS	= 0x00400000,	// [Doruk-Aksoy] FUA_RECORDSTATEBITS: its melee and missile moves are recorded, so ACS can interrupt one and put back what it changed
	// [MGOOOOOO] The reverse gravity set (features/reverse-gravity): falling up onto its ceiling, and the sprite left as drawn.
	FUAF_REVERSEGRAVITY	= 0x00800000,	// gravity pulls it to its ceiling, where it stands, walks and jumps as on a floor
	FUAF_REVERSEGRAVITYKEEPSPRITE = 0x01000000,	// reversed, its sprite is drawn as it is, for frames already drawn upside down
	FUAF_SMARTCHASE		= 0x02000000,	// [Doruk-Aksoy] FUA_SMARTCHASE: finds its way to players round walls, with features/smart-chase's maps
	FUAF_NOSMARTCHASE	= 0x04000000,	// [Doruk-Aksoy] FUA_NOSMARTCHASE: keeps the plain chase even where sv_fua_smartchase 2 gives every monster the maps
	FUAF_HELD			= 0x08000000,	// [Doruk-Aksoy] features/actor-hold: its state clock stands still, set by fua_HoldActor alone and by no flag name
	FUAF_SMOOTHSTEPS	= 0x10000000,	// [Doruk-Aksoy] FUA_SMOOTHSTEPS: its steps are drawn as one even motion, with features/smooth-steps
	FUAF_NOSMOOTHSTEPS	= 0x20000000,	// [Doruk-Aksoy] FUA_NOSMOOTHSTEPS: drawn step by step even where cl_fua_smoothsteps 2 smooths every monster
	FUAF_FLANKS			= 0x40000000,	// [Doruk-Aksoy] FUA_FLANKS: a group of them spreads over ways of about the same length and comes at its target from more sides (features/fine-chase)
};

// [rc4l] Ported from qzandronum@397272811e4f71b168f1949d21369d3e91a7146c: the movement-model flag
// word. These get their own word rather than a spare bit in flags8/flags9 because Q-Zandronum keeps
// them separate too, so a mod's +CROUCHSLIDE means the same thing in both engines. Every one of them
// is inert unless the pawn also sets Player.MvType 1 -- see features/quake-movement/README.md.
enum
{
	MV_CPMAIRCONTROL	= 0x00000001,	// Challenge ProMode air control instead of VQ3-style
	MV_CROUCHSLIDE		= 0x00000002,	// crouching at speed slides instead of braking
	MV_WALLJUMP			= 0x00000004,	// the second jump may be spent against a wall
	MV_WALLJUMPV2		= 0x00000008,	// wall jump pushes along the wall normal
	MV_DOUBLETAPJUMP	= 0x00000010,	// double-tapping a direction spends the second jump as a dash
	MV_WALLCLIMB		= 0x00000020,	// hold jump against a wall to climb it
	MV_EDGEJUMP			= 0x00000040,	// jumping off an edge is not penalised (was +RAMPJUMP)
	MV_SILENT			= 0x00000080,	// suppress this pawn's movement sounds
	MV_ELEVATORJUMP		= 0x00000100,	// inherit a rising floor's speed instead of being eaten by it
	MV_AIRWALLRUN		= 0x00000200,	// crouched and fast enough, run along a wall in mid-air
	MV_USER4JUMP		= 0x00000400,	// the user4 button also spends the second jump
	MV_GROUNDSECONDJUMP	= 0x00000800,	// the second jump is available from the ground too
	MV_ABSOLUTESECONDJUMP = 0x00001000,	// the second jump sets velocity rather than adding to it
};

#define TRANSLUC25			(FRACUNIT/4)
#define TRANSLUC33			(FRACUNIT/3)
#define TRANSLUC50			(FRACUNIT/2)
#define TRANSLUC66			((FRACUNIT*2)/3)
#define TRANSLUC75			((FRACUNIT*3)/4)

// <wingdi.h> also #defines OPAQUE
#ifndef OPAQUE
#define OPAQUE				(FRACUNIT)
#endif

// This translucency value produces the closest match to Heretic's TINTTAB.
// ~40% of the value of the overlaid image shows through.
#define HR_SHADOW			(0x6800)

// Hexen's TINTTAB is the same as Heretic's, just reversed.
#define HX_SHADOW			(0x9800)
#define HX_ALTSHADOW		(0x6800)

// This could easily be a bool but then it'd be much harder to find later. ;)
enum replace_t
{
	NO_REPLACE = 0,
	ALLOW_REPLACE = 1
};

enum ActorBounceFlag
{
	BOUNCE_Walls = 1<<0,		// bounces off of walls
	BOUNCE_Floors = 1<<1,		// bounces off of floors
	BOUNCE_Ceilings = 1<<2,		// bounces off of ceilings
	BOUNCE_Actors = 1<<3,		// bounces off of some actors
	BOUNCE_AllActors = 1<<4,	// bounces off of all actors (requires BOUNCE_Actors to be set, too)
	BOUNCE_AutoOff = 1<<5,		// when bouncing off a sector plane, if the new Z velocity is below 3.0, disable further bouncing
	BOUNCE_HereticType = 1<<6,	// goes into Death state when bouncing on floors or ceilings

	BOUNCE_UseSeeSound = 1<<7,	// compatibility fallback. This will only be set by
								// the compatibility handlers for the old bounce flags.
	BOUNCE_NoWallSound = 1<<8,	// don't make noise when bouncing off a wall
	BOUNCE_Quiet = 1<<9,		// Strife's grenades don't make a bouncing sound
	BOUNCE_ExplodeOnWater = 1<<10,	// explodes when hitting a water surface
	BOUNCE_CanBounceWater = 1<<11,	// can bounce on water
	// MBF bouncing is a bit different from other modes as Killough coded many special behavioral cases
	// for them that are not present in ZDoom, so it is necessary to identify it properly.
	BOUNCE_MBF = 1<<12,			// This in itself is not a valid mode, but replaces MBF's MF_BOUNCE flag.
	BOUNCE_AutoOffFloorOnly = 1<<13,		// like BOUNCE_AutoOff, but only on floors
	BOUNCE_UseBounceState = 1<<14,	// Use Bounce[.*] states
	// [Doruk-Aksoy] UZDoom's, at its bits (features/decorate-uzdoom).
	BOUNCE_NotOnShootables = 1<<15,	// do not bounce off shootable actors if we are a projectile. Explode instead.
	BOUNCE_BounceOnUnrips = 1<<16,	// projectile bounces on actors with DONTRIP
	BOUNCE_NotOnSky = 1<<17,		// Don't bounce on sky floors / ceilings / walls
	BOUNCE_DEH = 1<<18,				// Flag was set through Dehacked.
	BOUNCE_KeepAngle = 1<<19,		// Don't change yaw when bouncing off a surface.
	BOUNCE_ModifyPitch = 1<<20,		// Change pitch when bouncing off a surface.

	BOUNCE_TypeMask = BOUNCE_Walls | BOUNCE_Floors | BOUNCE_Ceilings | BOUNCE_Actors | BOUNCE_AutoOff | BOUNCE_HereticType | BOUNCE_MBF,

	// The three "standard" types of bounciness are:
	// HERETIC - Missile will only bounce off the floor once and then enter
	//			 its death state. It does not bounce off walls at all.
	// HEXEN -	 Missile bounces off of walls and floors indefinitely.
	// DOOM -	 Like Hexen, but the bounce turns off if its vertical velocity
	//			 is too low.
	BOUNCE_None = 0,
	BOUNCE_Heretic = BOUNCE_Floors | BOUNCE_Ceilings | BOUNCE_HereticType,
	BOUNCE_Doom = BOUNCE_Walls | BOUNCE_Floors | BOUNCE_Ceilings | BOUNCE_Actors | BOUNCE_AutoOff,
	BOUNCE_Hexen = BOUNCE_Walls | BOUNCE_Floors | BOUNCE_Ceilings | BOUNCE_Actors,
	BOUNCE_Grenade = BOUNCE_MBF | BOUNCE_Doom,		// Bounces on walls and flats like ZDoom bounce.
	BOUNCE_Classic = BOUNCE_MBF | BOUNCE_Floors | BOUNCE_Ceilings,	// Bounces on flats only, but 
																	// does not die when bouncing.

	// combined types
	BOUNCE_DoomCompat = BOUNCE_Doom | BOUNCE_UseSeeSound,
	BOUNCE_HereticCompat = BOUNCE_Heretic | BOUNCE_UseSeeSound,
	BOUNCE_HexenCompat = BOUNCE_Hexen | BOUNCE_UseSeeSound

	// The distinction between BOUNCE_Actors and BOUNCE_AllActors: A missile with
	// BOUNCE_Actors set will bounce off of reflective and "non-sentient" actors.
	// A missile that also has BOUNCE_AllActors set will bounce off of any actor.
	// For compatibility reasons when BOUNCE_Actors was implied by the bounce type
	// being "Doom" or "Hexen" and BOUNCE_AllActors was the separate
	// MF5_BOUNCEONACTORS, you must set BOUNCE_Actors for BOUNCE_AllActors to have
	// an effect.


};

// [TP] Flagset definitions -- [rc4l] uzdoom@ca012bc9b. ActorFlags8 is MBF21's word and
// ActorFlags9 is ZandroX's own; upstream has neither, so those two typedefs are ours.
typedef TFlags<ActorFlag> ActorFlags;
typedef TFlags<ActorFlag2> ActorFlags2;
typedef TFlags<ActorFlag3> ActorFlags3;
typedef TFlags<ActorFlag4> ActorFlags4;
typedef TFlags<ActorFlag5> ActorFlags5;
typedef TFlags<ActorFlag6> ActorFlags6;
typedef TFlags<ActorFlag7> ActorFlags7;
typedef TFlags<ActorFlag8> ActorFlags8;
typedef TFlags<ActorFlag9> ActorFlags9;
typedef TFlags<ActorRenderFlag> ActorRenderFlags;
typedef TFlags<ActorRenderFlag2> ActorRenderFlags2;
typedef TFlags<ActorBounceFlag, DWORD> ActorBounceFlags;
DEFINE_TFLAGS_OPERATORS (ActorFlags)
DEFINE_TFLAGS_OPERATORS (ActorFlags2)
DEFINE_TFLAGS_OPERATORS (ActorFlags3)
DEFINE_TFLAGS_OPERATORS (ActorFlags4)
DEFINE_TFLAGS_OPERATORS (ActorFlags5)
DEFINE_TFLAGS_OPERATORS (ActorFlags6)
DEFINE_TFLAGS_OPERATORS (ActorFlags7)
DEFINE_TFLAGS_OPERATORS (ActorFlags8)
DEFINE_TFLAGS_OPERATORS (ActorFlags9)
DEFINE_TFLAGS_OPERATORS (ActorRenderFlags)
DEFINE_TFLAGS_OPERATORS (ActorRenderFlags2)
DEFINE_TFLAGS_OPERATORS (ActorBounceFlags)

// Used to affect the logic for thing activation through death, USESPECIAL and BUMPSPECIAL
// "thing" refers to what has the flag and the special, "trigger" refers to what used or bumped it
enum EThingSpecialActivationType
{
	THINGSPEC_Default			= 0,		// Normal behavior: a player must be the trigger, and is the activator
	THINGSPEC_ThingActs			= 1,		// The thing itself is the activator of the special
	THINGSPEC_ThingTargets		= 1<<1,		// The thing changes its target to the trigger
	THINGSPEC_TriggerTargets	= 1<<2,		// The trigger changes its target to the thing
	THINGSPEC_MonsterTrigger	= 1<<3,		// The thing can be triggered by a monster
	THINGSPEC_MissileTrigger	= 1<<4,		// The thing can be triggered by a projectile
	THINGSPEC_ClearSpecial		= 1<<5,		// Clears special after successful activation
	THINGSPEC_NoDeathSpecial	= 1<<6,		// Don't activate special on death
	THINGSPEC_TriggerActs		= 1<<7,		// The trigger is the activator of the special
											// (overrides LEVEL_ACTOWNSPECIAL Hexen hack)
	THINGSPEC_Activate			= 1<<8,		// The thing is activated when triggered
	THINGSPEC_Deactivate		= 1<<9,		// The thing is deactivated when triggered
	THINGSPEC_Switch			= 1<<10,	// The thing is alternatively activated and deactivated when triggered
};

// [RH] Like msecnode_t, but for the blockmap
struct FBlockNode
{
	AActor *Me;						// actor this node references
	int BlockIndex;					// index into blocklinks for the block this node is in
	int Group;						// [Doruk-Aksoy] features/portals: the portal group that block is in for a thing reaching into it from another, -1 for its own
	FBlockNode **PrevActor;			// previous actor in this block
	FBlockNode *NextActor;			// next actor in this block
	FBlockNode **PrevBlock;			// previous block this actor is in
	FBlockNode *NextBlock;			// next block this actor is in

	static FBlockNode *Create (AActor *who, int x, int y, int group);
	void Release ();

	static FBlockNode *FreeBlocks;
};

class FDecalBase;
class AInventory;

inline AActor *GetDefaultByName (const char *name)
{
	return (AActor *)(PClass::FindClass(name)->Defaults);
}

inline AActor *GetDefaultByType (const PClass *type)
{
	return (AActor *)(type->Defaults);
}

template<class T>
inline T *GetDefault ()
{
	return (T *)(RUNTIME_CLASS(T)->Defaults);
}

struct line_t;
struct secplane_t;

// [BC] Prototype these classes here so they can be included in the actor structure.
class ABaseMonsterInvasionSpot;
class ABasePickupInvasionSpot;

struct FStrifeDialogueNode;

enum
{
	AMETA_BASE = 0x12000,

	AMETA_Obituary,			// string (player was killed by this actor)
	AMETA_HitObituary,		// string (player was killed by this actor in melee)
	AMETA_DeathHeight,		// fixed (height on normal death)
	AMETA_BurnHeight,		// fixed (height on burning death)
	AMETA_StrifeName,		// string (for named Strife objects)
	AMETA_BloodColor,		// colorized blood
	AMETA_GibHealth,		// negative health below which this monster dies an extreme death
	AMETA_WoundHealth,		// health needed to enter wound state
	AMETA_FastSpeed,		// Speed in fast mode
	AMETA_RDFactor,			// Radius damage factor
	AMETA_CameraHeight,		// Height of camera when used as such
	AMETA_HowlSound,		// Sound being played when electrocuted or poisoned
	AMETA_BloodType,		// Blood replacement type
	AMETA_BloodType2,		// Bloodsplatter replacement type
	AMETA_BloodType3,		// AxeBlood replacement type
	AMETA_SelfObituary,		// [SB] Used when a player kills themselves with this actor
	// [Doruk-Aksoy] uzdoom@62afe5f0a9 properties DECORATE sets per class (features/decorate-uzdoom).
	AMETA_MissileChanceMult,	// fixed, 1.0 by default
	AMETA_SelfDamageFactor,		// fixed, 1.0 by default
	AMETA_StealthAlpha,			// fixed, 0 by default
	AMETA_FriendlySeeBlocks,	// int, 10 by default
	AMETA_MinRespawnTics,		// int, 0 by default
	AMETA_RespawnDice,			// int, 4 by default
	AMETA_PushSound,			// sound, none by default
	AMETA_MaxSlopeSteepness,	// fixed, STEEPSLOPE by default
	AMETA_LandingSpeed,			// fixed, -8 by default
	AMETA_FloatBobStrength,		// fixed, 1.0 by default
	AMETA_FloatBobFactor,		// fixed, 1.0 by default
	AMETA_DropAmmoFactorMultiplier,	// fixed, 1.0 by default
	AMETA_PuzzFailSound,		// sound, *puzzfail by default
	AMETA_ReflectType,			// int, 0 by default
	AMETA_MorphMonsterClass,	// name, none by default
	AMETA_CameraFOV,			// fixed, 90 by default
	AMETA_WeaponScaleX,			// fixed, 1.0 by default
	AMETA_WeaponScaleY,			// fixed, 1.2 by default
	AMETA_LookScale,			// fixed, 0 (no adjustment) by default
	AMETA_ShadowAimFactor,		// fixed, 1.0 by default
	AMETA_ShadowPenaltyFactor,	// fixed, 1.0 by default
	AMETA_FuaTrackingError,		// [Doruk-Aksoy] int, 0 by default, and the other end of its range (features/fine-chase)
	AMETA_FuaTrackingErrorMost,
	AMETA_FuaDodgeChance,		// [Doruk-Aksoy] the same
	AMETA_FuaDodgeChanceMost,
	AMETA_FuaLookAroundTics,	// [Doruk-Aksoy] int, -1 by default for by its tracking error, and the other end of its range
	AMETA_FuaLookAroundTicsMost,
	AMETA_FuaCruiseHeight,		// [Doruk-Aksoy] int, map units, 0 by default
};

struct FDropItem 
{
	FName Name;
	int probability;
	int amount;
	FDropItem * Next;
};

class FDropItemPtrArray : public TArray<FDropItem *>
{
public:
	~FDropItemPtrArray()
	{
		Clear();
	}

	void Clear();
};

extern FDropItemPtrArray DropItemList;

void FreeDropItemChain(FDropItem *chain);
int StoreDropItemChain(FDropItem *chain);

// [MGOOOOOO] One entry in a ripping missile's per-victim ledger: how many times this projectile
// has already ripped that actor. Only projectiles that actually need it (RipperCount, or a
// RipperDamageFactor other than 1.0) ever grow the array -- see features/ripper/README.md.
struct FRipVictim
{
	TObjPtr<AActor>	victim;
	int				hits;
};

FArchive &operator<< (FArchive &arc, FRipVictim &rv);

namespace zx { namespace changemodel { struct ModelOverride; } }

// [Doruk-Aksoy] features/actor-layout: the fields few actors ever move off their class's values (Strife dialogue and stats, game-mode spots and teams,
// poison, ripper runtime, rare state, lights and materials), kept off the actor. An actor without a block of its own reads its class defaults' block,
// so a class whose DECORATE sets any of them shares that one; the first write gives the actor its own copy (AActor::ExtW).
struct ZxActorExt
{
	const AActor *owner = nullptr;	// [Doruk-Aksoy] The actor or class defaults this block belongs to; anyone else reading it shares it, and its object pointers are mutable for TObjPtr's read barrier.

	int ConversationRoot = -1;				// THe root of the current dialogue; -1, as every spawn sets for a class with none.
	FStrifeDialogueNode *Conversation = nullptr;	// [RH] The dialogue to show when this actor is "used."
	int accuracy = 0, stamina = 0;		// [RH] Strife stats -- [XA] moved here for DECORATE/ACS access.
	FString *Tag = nullptr;			// Strife's tag name.

	// [BB] If 0, everybody can see the actor, if > 0, only members of team (VisibleToTeam-1) can see it.
	DWORD VisibleToTeam = 0;
	// [BB] If 0, not limited to any team, if > 0, limited to the team with number (LimitedToTeam-1).
	unsigned int LimitedToTeam = 0;
	int DesignatedTeam = 0;	// Allow for friendly fire cacluations to be done on non-players.
	int Score = 0;			// manipulated by score items, ACS or DECORATE. The engine doesn't use this itself for anything.
	// Pointer to the pickup spot this item was spawned from.
	ABaseMonsterInvasionSpot *pMonsterSpot = nullptr;
	ABasePickupInvasionSpot *pPickupSpot = nullptr;
	// What wave does this monster belong to in invasion mode?
	unsigned int InvasionWave = 0;
	// [TP] Rune that is currently in effect
	mutable TObjPtr<class APowerup> Rune = nullptr;

	int PoisonDamage = 0; // Damage received per tic from poison.
	FNameNoInit PoisonDamageType; // Damage type dealt by poison.
	int PoisonDuration = 0; // Duration left for receiving poison damage.
	int PoisonPeriod = 0; // How often poison damage is applied. (Every X tics.)
	int PoisonDamageReceived = 0; // Damage received per tic from poison.
	FNameNoInit PoisonDamageTypeReceived; // Damage type received by poison.
	int PoisonPeriodReceived = 0; // How often poison damage is applied. (Every X tics.)
	mutable TObjPtr<AActor> Poisoner = nullptr; // Last source of received poison damage.

	// [MGOOOOOO] RipperLevel is the projectile's rip tier; RipLevelMin/Max are the victim's resistance window (0 disables a bound).
	int RipperLevel = 0;
	int RipLevelMin = 0;
	int RipLevelMax = 0;
	int RipperDamageDone = 0;	// runtime: rip damage actually dealt so far (server-authoritative)
	int RipperHitsDone = 0;		// runtime: rip damage events so far
	TArray<FRipVictim> RipVictims;		// runtime: per-victim ledger; empty unless a budget needs it

	mutable TObjPtr<AActor> LastLookActor = nullptr;	// Actor last looked for (if TIDtoHate != 0)
	FDecalBase *DecalGenerator = nullptr;	// [RH] Decal(s) this weapon/projectile generates on impact.
	int StartHealth = 0;
	int skillrespawncount = 0;
	DWORD fillcolor = 0;			// Color to draw when STYLE_Shaded
	int weaponspecial = 0;	// [rc4l] uzdoom@ee6e87d94: weapon state, split out of special1.
	int FixedColormap = -1;		// [BC] Should this actor be drawn with a different colormap? NOFIXEDCOLORMAP, as every spawn sets.
	// [Doruk-Aksoy] Read only when it deals or takes damage, at the base Actor's values (actor.txt) for a class that sets none.
	int fua_seeBlocks = 0;		// [Doruk-Aksoy] features/acs-parity: APROP_FriendlySeeBlocks a script or the map set, its top bit flipped, or 0 to use its class's
	int DefThreshold = 100;		// [Doruk-Aksoy] uzdoom@75100d76fb: what a new target resets threshold to, its class's until A_SetChaseThreshold sets its own
	fixed_t DamageFactor = 65536;
	fixed_t DamageMultiply = 65536;	// [rc4l] uzdoom@99b2cfa14: scales damage this actor DEALS.
	fixed_t bouncefactor = 45875, wallbouncefactor = 49152;	// [Doruk-Aksoy] Its bounce factors, the base Actor's 0.7 and 0.75 until its class or a { } block sets its own.

	mutable TArray<TObjPtr<AActor> > dynamiclights;	// begin of GZDoom specific additions
	FNameNoInit fua_MaterialName;		// [Doruk-Aksoy] DECORATE's fua_Material, the GLDEFS fua_Material its actors start with (features/actormaterials)
	int TorqueGear = 0;		// [Doruk-Aksoy] MBF's gear for a corpse sliding off a ledge (features/corpse-slide), unsaved, as a load only restarts its slide at full strength
	float SpriteOffsetX = 0.f, SpriteOffsetY = 0.f;	// [Doruk-Aksoy] uzdoom@85759e3bd0: A_SpriteOffset's shift of its sprite, +X right and +Y down
	int ViewYaw = 0, ViewPitch = 0, ViewRoll = 0;	// [Doruk-Aksoy] uzdoom@eaba63e13b: the view angles (BAM) a camera's view adds, or under +ABSVIEWANGLES takes
	int HitSides = 0;		// [MGOOOOOO] features/hitshape: fua_HitSides, its attack hitbox's side count, 0 for the box
	int FastChaseStrafeCount = 0;	// [Doruk-Aksoy] The tics an A_FastChase monster keeps strafing, here since no other actor writes it.
	double SpriteAngle = 0, SpriteRotation = 0;	// [Doruk-Aksoy] uzdoom@dfed6ac1fb: the rotation drawn under +SPRITEANGLE, and the turn added to its angle otherwise, in degrees as UZDoom keeps them
	float VisibleStartAngle = 0.f, VisibleEndAngle = 0.f, VisibleStartPitch = 0.f, VisibleEndPitch = 0.f;	// [Doruk-Aksoy] UZDoom's VisibleAngles and VisiblePitch, the degrees +MASKROTATION draws it within
	int LightLevel = -1;	// [Doruk-Aksoy] uzdoom@3d14cec191: its sprite's own light, -1 for its sector's, added to the sector's under +ADDLIGHTLEVEL
	double AngledRollOffset = 0;	// [Doruk-Aksoy] uzdoom@19291c5e5c: the turn from its angle that +ANGLEDROLL rolls about, in degrees
	fixed_t PrevPitch = 0, PrevScaleX = 65536, PrevScaleY = 65536, PrevAlpha = 65536;	// [Doruk-Aksoy] Its pitch, scale and alpha at the start of tic ShownStartTic, kept unsaved only while a flag interpolates them (features/decorate-uzdoom/spritelook)
	int ShownStartTic = -2;
	const zx::changemodel::ModelOverride *ChangedModels = nullptr;	// [Doruk-Aksoy] uzdoom@5abadd3aab: what A_ChangeModel and the model flag actions changed, interned and never freed (features/change-model)
	TArray<zx::decorateuzdoom::ExactValue> FuaExact;	// [Doruk-Aksoy] What DECORATE last wrote to each block-assignable NativeField, empty until it writes one (features/decorate-uzdoom/exactvalues)
	TArray<zx::attachlight::UserLight> UserLights;	// [Doruk-Aksoy] uzdoom@1dcbe43d95: the lights A_AttachLightDef and A_AttachLight gave it by id, in the order they were first attached (features/attach-light)

	// [MGOOOOOO] features/burrow: the four properties (BurrowDistance's base default of 128 as raw 16.16), what DECORATE and ACS read of a running burrow, and the run itself.
	fixed_t BurrowDistance = 128 * 65536;
	int BurrowEnterTime = 0, BurrowExitTime = 0, BurrowCount = 0;
	int BurrowPhase = 0, BurrowSurface = 0, BurrowsDone = 0;
	fixed_t BurrowDepth = 0, BurrowExitX = 0, BurrowExitY = 0, BurrowExitZ = 0;
	FTextureID BurrowEntryTexture, BurrowExitTexture;
	zx::burrow::BurrowRun BurrowRun;

	// [MGOOOOOO] features/sticky: what DECORATE and ACS read of a stick, how many are stuck to this actor, its StickHostAlpha, and the stick itself (its host, anchor, flags, sector or polyobject, line and kept angle).
	int StuckTo = 0, StuckTics = 0, StuckCount = 0;
	fixed_t StuckOffsetX = 0, StuckOffsetY = 0, StuckOffsetZ = 0;
	fixed_t StickHostAlpha = 65536;
	mutable TObjPtr<AActor> StickHost = nullptr;
	int StickAnchor = 0, StickFlags = 0, StickRef = -1, StickLine = -1;
	angle_t StickAngle = 0;
	fixed_t StickHostHeight = 0;	// [MGOOOOOO] The host's height StuckOffsetZ goes with, unsaved, so what rides a reversed player keeps to its feet as it changes size.
	int StickPass = 0;	// [MGOOOOOO] The last end-of-tic pass that placed it, unsaved, so a chain places each host once and first.

	// [Doruk-Aksoy] Read a few times a second at most (features/actor-layout/README.md), so kept here off the actor.
	int lastpush = 0;
	int lastbump = 0;		// Last time the actor was bumped, used to control BUMPSPECIAL
	// [RH] Stuff that used to be part of an Actor Info
	FSoundID SeeSound, AttackSound, PainSound, DeathSound, ActiveSound;
	fixed_t meleethreshold = 0;	// Distance below which a monster doesn't try to shoot missiles anynore
								// but instead tries to come closer for a melee attack.
								// This is not the same as meleerange
	fixed_t maxtargetrange = 0;	// any target farther away cannot be attacked
	// [rc4l] uzdoom@30acb7200: per-actor teleport fog, NULL spawning nothing.
	const PClass *TeleFogSourceType = nullptr;
	const PClass *TeleFogDestType = nullptr;
	zx::actorhold::HoldRun FuaHold;	// [Doruk-Aksoy] features/actor-hold: a held actor's tics left and what it owes once released.

	ZxActorExt() { PoisonDamageType = NAME_None; PoisonDamageTypeReceived = NAME_None; fua_MaterialName = NAME_None; BurrowEntryTexture.SetNull(); BurrowExitTexture.SetNull(); }

	// [Doruk-Aksoy] The block an actor without one reads when its class has none either.
	static const ZxActorExt &None() { static const ZxActorExt none; return none; }
};

// [Doruk-Aksoy] Declared here for AActor's relative-position members, as p_local.h and r_utility.h cannot be included here.
fixed_t P_AproxDistance (fixed_t dx, fixed_t dy);
angle_t R_PointToAngle2 (fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2);

// [Doruk-Aksoy] uzdoom@1e2ce9a622: a position or an offset between two, as AActor's relative-position members give them.
struct fixedvec2 { fixed_t x, y; };
struct fixedvec3 { fixed_t x, y, z; };

// [Doruk-Aksoy] features/portals: whether linked portals join parts of this level, the one thing a relative position reads on a level without any.
extern bool portalGroupsActive, g_linkedPlanes;
fixedvec3 portals_PosInGroup (const AActor *actor, int group);
fixedvec3 portals_PosRelative (const AActor *actor, const AActor *other);
fixedvec3 portals_PosRelative (const AActor *actor, const sector_t *sec);
fixedvec3 portals_PosRelative (const AActor *actor, const line_t *line);
bool portals_Intersects (const AActor *actor, const AActor *other);
template<class Seer>
FUA_NOINLINE void portals_PlaceSeen (const AActor *actor, const Seer *other, fixed_t &ax, fixed_t &ay)
{
	const fixedvec3 at = portals_PosRelative (actor, other);
	ax = at.x;
	ay = at.y;
}

// Map Object definition.
class AActor : public DThinker
{
	DECLARE_CLASS (AActor, DThinker)
	HAS_OBJECT_POINTERS
public:
	AActor () throw();
	AActor (const AActor &other) throw();
	AActor &operator= (const AActor &other);
	void Destroy ();
	~AActor ();

	void Serialize (FArchive &arc);

	static AActor *StaticSpawn (const PClass *type, fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement, bool SpawningMapThing = false);

	inline AActor *GetDefault () const
	{
		return (AActor *)(RUNTIME_TYPE(this)->Defaults);
	}

	FDropItem *GetDropItems();

	// Return true if the monster should use a missile attack, false for melee
	bool SuggestMissileAttack (fixed_t dist);

	// Adjusts the angle for deflection/reflection of incoming missiles
	// Returns true if the missile should be allowed to explode anyway
	bool AdjustReflectionAngle (AActor *thing, angle_t &angle);

	// Returns true if this actor is within melee range of its target
	bool CheckMeleeRange(fixed_t range = fixed_t(-1));

	virtual void BeginPlay();			// Called immediately after the actor is created
	virtual void PostBeginPlay();		// Called immediately before the actor's first tick
	virtual void LevelSpawned();		// Called after BeginPlay if this actor was spawned by the world
	virtual void HandleSpawnFlags();	// Translates SpawnFlags into in-game flags.

	virtual void MarkPrecacheSounds() const;	// Marks sounds used by this actor for precaching.
	void MarkPropertySounds(const PClass *cls) const;	// [ForkUnderA] The property-sound list itself, non-virtual so
												// fua-caching can call it on class Defaults (whose vtable
												// pointer must not be trusted -- Defaults are memcpy-built).

	virtual void Activate (AActor *activator);
	virtual void Deactivate (AActor *activator);
	// [BC]
	virtual bool IsActive( void ) const;
	// [MGOOOOOO] features/net-snapshot: whether what this thing does, it does on each client by its own start or switching, so a client keeps its copy at every level.
	virtual bool ActsOnClient( ) const { return false; }

	virtual void Tick ();

	// Called when actor dies
	virtual void Die (AActor *source, AActor *inflictor, int dmgflags = 0);

	// Perform some special damage action. Returns the amount of damage to do.
	// Returning -1 signals the damage routine to exit immediately
	virtual int DoSpecialDamage (AActor *target, int damage, FName damagetype);

	// Like DoSpecialDamage, but called on the actor receiving the damage.
	virtual int TakeSpecialDamage (AActor *inflictor, AActor *source, int damage, FName damagetype);

	// Centaurs and ettins squeal when electrocuted, poisoned, or "holy"-ed
	// Made a metadata property so no longer virtual
	void Howl ();

	// Actor just hit the floor
	virtual void HitFloor ();

	// plays bouncing sound
	void PlayBounceSound(bool onfloor);

	// Called when an actor with MF_MISSILE and MF2_FLOORBOUNCE hits the floor
	virtual bool FloorBounceMissile (secplane_t &plane);

	// Called when an actor is to be reflected by a disc of repulsion.
	// Returns true to continue normal blast processing.
	virtual bool SpecialBlastHandling (AActor *source, fixed_t strength);

	// Called by RoughBlockCheck
	bool IsOkayToAttack (AActor *target);

	// Plays the actor's ActiveSound if its voice isn't already making noise.
	void PlayActiveSound ();

	// Actor had MF_SKULLFLY set and rammed into something
	// Returns false to stop moving and true to keep moving
	virtual bool Slam (AActor *victim);

	// Called by PIT_CheckThing() and needed for some Hexen things.
	// Returns -1 for normal behavior, 0 to return false, and 1 to return true.
	// I'm not sure I like it this way, but it will do for now.
	virtual int SpecialMissileHit (AActor *victim);

	// Returns true if it's okay to switch target to "other" after being attacked by it.
	virtual bool OkayToSwitchTarget (AActor *other);

	// Something just touched this actor.
	virtual void Touch (AActor *toucher);

	// Adds the item to this actor's inventory and sets its Owner.
	virtual void AddInventory (AInventory *item);

	// Removes the item from the inventory list.
	virtual void RemoveInventory (AInventory *item);

	// Uses an item and removes it from the inventory.
	virtual bool UseInventory (AInventory *item);

	// Tosses an item out of the inventory.
	virtual AInventory *DropInventory (AInventory *item, int amt = 1);	// [Doruk-Aksoy] amt: how many to drop (uzdoom@e2d5a708f8)

	// Removes all items from the inventory.
	void ClearInventory();

	// Returns true if this view is considered "local" for the player.
	bool CheckLocalView (int playernum) const;

	// Finds the first item of a particular type.
	AInventory *FindInventory (const PClass *type, bool subclass = false);
	AInventory *FindInventory (FName type);
	template<class T> T *FindInventory ()
	{
		return static_cast<T *> (FindInventory (RUNTIME_CLASS(T)));
	}

	// Adds one item of a particular type. Returns NULL if it could not be added.
	// [AK] Added checkNoLMSFlag, specifically for weapons.
	AInventory *GiveInventoryType (const PClass *type, bool checkNoLMSFlag = false);

	// [BB] Adds one item of a particular type or its replacement. Returns NULL if it could not be added.
	// [AK] Added checkNoLMSFlag, specifically for weapons.
	AInventory *GiveInventoryTypeRespectingReplacements (const PClass *type, bool checkNoLMSFlag = false);

	// Returns the first item held with IF_INVBAR set.
	AInventory *FirstInv ();

	// Tries to give the actor some ammo.
	bool GiveAmmo (const PClass *type, int amount);

	// Destroys all the inventory the actor is holding.
	void DestroyAllInventory ();

	// Set the alphacolor field properly
	void SetShade (DWORD rgb);
	void SetShade (int r, int g, int b);

	// Plays a conversation animation
	void ConversationAnimation (int animnum);

	// Make this actor hate the same things as another actor
	void CopyFriendliness (AActor *other, bool changeTarget, bool resetHealth=true);

	// Moves the other actor's inventory to this one
	void ObtainInventory (AActor *other);

	// Die. Now.
	virtual bool Massacre ();

	// Transforms the actor into a finely-ground paste
	virtual bool Grind(bool items);

	// Is the other actor on my team?
	bool IsTeammate (AActor *other);

	// Is the other actor my friend?
	bool IsFriend (AActor *other);

	// Do I hate the other actor?
	bool IsHostile (AActor *other);

	inline bool IsNoClip2() const;

	// What species am I?
	virtual FName GetSpecies();
	// [Doruk-Aksoy] features/thru-bits: the species an actor of this class spawns with, leaving the class's defaults untouched.
	static FName SpeciesOfType(const PClass *type);

	fixed_t GetBobOffset(fixed_t ticfrac=0) const
	{
		 if (!(flags2 & MF2_FLOATBOB))
		 {
			 return 0;
		 }
		 return BobOffsetAt(BobPosition(), BobStrength(), ticfrac);
	}
	// [Doruk-Aksoy] Where its bob stands this tic in fixed tics, with its class's FloatBobFactor, as uzdoom@994078fe.
	int64_t BobPosition() const
	{
		 return zx::decorateuzdoom::ComputeBobPosition(FloatBobPhase, level.maptime, GetClass()->Meta.GetMetaFixed(AMETA_FloatBobFactor, FRACUNIT).Raw());
	}
	// [Doruk-Aksoy] Its class's FloatBobStrength, as uzdoom@2c7a0c87.
	fixed_t BobStrength() const
	{
		 return GetClass()->Meta.GetMetaFixed(AMETA_FloatBobStrength, FRACUNIT);
	}
	// [rc4l] The float bob at a position of its phase in fixed tics, ticfrac of the way on, which features/gamecopy's actor records read too.
	static fixed_t BobOffsetAt(int64_t position, fixed_t strength, fixed_t ticfrac)
	{
		 const fixed_t offset = finesine[(int)(MulScale22(position + ticfrac.Raw(), FINEANGLES) & FINEMASK)] * 8;
		 return zx::decorateuzdoom::ComputeBobStrength(offset.Raw(), strength.Raw());
	}

	// Enter the crash state
	void Crash();

	// Return starting health adjusted by skill level
	int SpawnHealth();
	int GibHealth();

	inline bool isMissile(bool precise=true)
	{
		return (flags&MF_MISSILE) || (precise && GetDefault()->flags&MF_MISSILE);
	}

	// Check for monsters that count as kill but excludes all friendlies.
	bool CountsAsKill() const;	// [Doruk-Aksoy] uzdoom@4b3f20bdab: and compat_nocountlost's +COMPATSOULCOUNT monsters

	bool intersects(AActor *other) const
	{
		if (portalGroupsActive) return portals_Intersects (this, other);	// [Doruk-Aksoy] features/portals, kept out of line so callers still take this in
		fixed_t blockdist = radius + other->radius;
		return ( abs(x - other->x) < blockdist && abs(y - other->y) < blockdist);
	}

	PalEntry GetBloodColor() const
	{
		return (PalEntry)GetClass()->Meta.GetMetaInt(AMETA_BloodColor);
	}

	// These also set CF_INTERPVIEW for players.
	void SetPitch(int p, bool interpolate);
	void SetAngle(angle_t ang, bool interpolate);
	void SetRoll(angle_t roll, bool interpolate);	// [rc4l] uzdoom@2b12db153
	// [Doruk-Aksoy] uzdoom@eaba63e13b: one of the view angles (ZxActorExt::ViewYaw and the rest), setting CF_INTERPVIEWANGLES for a player when asked; whether it changed.
	bool SetViewAngleOf(int ZxActorExt::*field, int value, bool interpolate);

	const PClass *GetBloodType(int type = 0) const
	{
		const PClass *bloodcls;
		if (type == 0)
		{
			bloodcls = PClass::FindClass((ENamedName)GetClass()->Meta.GetMetaInt(AMETA_BloodType, NAME_Blood));
		}
		else if (type == 1)
		{
			bloodcls = PClass::FindClass((ENamedName)GetClass()->Meta.GetMetaInt(AMETA_BloodType2, NAME_BloodSplatter));
		}
		else if (type == 2)
		{
			bloodcls = PClass::FindClass((ENamedName)GetClass()->Meta.GetMetaInt(AMETA_BloodType3, NAME_AxeBlood));
		}
		else return NULL;

		if (bloodcls != NULL)
		{
			bloodcls = bloodcls->GetReplacement();
		}
		return bloodcls;
	}

	inline void SetFriendPlayer(player_t *player);

	bool IsVisibleToPlayer() const;

	// Calculate amount of missile damage
	virtual int GetMissileDamage(int mask, int add);

	// [MGOOOOOO] Per-victim rip ledger (features/ripper). RipHitsOn returns how many times this
	// projectile has already ripped `victim`; RecordRipHit books one more. Both are no-ops when the
	// projectile authored no per-victim budget, so plain rippers never allocate.
	int RipHitsOn(AActor *victim);
	void RecordRipHit(AActor *victim);
	void ResetRipCounters();

	bool CanSeek(AActor *target) const;

	fixed_t GetGravity() const;
	bool IsSentient() const;
	const char *GetTag(const char *def = NULL) const;
	void SetTag(const char *def);

	// Triggers SECSPAC_Exit/SECSPAC_Enter and related events if oldsec != current sector
	void CheckSectorTransition(sector_t *oldsec);

// info for drawing
// NOTE: The first member variable *must* be x.
	fixed_t	 		x,y,z;

	// [Doruk-Aksoy] Up to the cold fields, each group is one 64-byte line of what one measured pass reads (features/actor-access), so keep each group's bytes at 64.
	// [Doruk-Aksoy] Line 1, with x,y,z: what another actor's collision check reads of this one.
	fixed_t			radius, height;		// for movement checking
	ActorFlags		flags;
	ActorFlags2		flags2;			// Heretic flags
	ActorFlags3		flags3;			// [RH] Hexen/Heretic actor-dependant behavior made flaggable
	ActorFlags6		flags6;			// Shit! Where did all the flags go?
	player_t		*player;		// only valid if type of APlayerPawn

	// [Doruk-Aksoy] Line 2: what this actor's own tick reads first, with both water levels.
	fixed_t			velx, vely, velz;	// velocity
	fixed_t			floorz, ceilingz;	// closest together of contacted secs
	struct sector_t	*Sector;
	FState			*state;
	int				waterlevel;		// 0=none, 1=feet, 2=waist, 3=eyes
	BYTE			boomwaterlevel;	// splash information for non-swimmable water sectors
	BYTE			movedir;		// 0-7
	SWORD			PainChance;		// [Doruk-Aksoy] A cold field in the padding before BounceFlags, which moves nothing hot.
	DWORD			BounceFlags;	// which bouncing type? [Doruk-Aksoy] 32 bits, as UZDoom's, for its flags past bit 15.
	// [Doruk-Aksoy] Four cold bytes in the padding before target, so the cold fields end one cache line sooner.
	BYTE			MinMissileChance;// [RH] If a random # is > than this, then missile attack.
	BYTE			smokecounter;
	BYTE			FriendPlayer;	// [RH] Player # + 1 this friendly monster works for (so 0 is no player, 1 is player 0, etc)
	bool			hasmodel;		// GZDoom specific addition

	// [Doruk-Aksoy] Line 3: the rest of the tick, blocking and the chase target.
	TObjPtr<AActor> target;			// thing being chased/attacked (or NULL)
									// also the originator for missiles
	AActor			*BlockingMobj;	// Actor that blocked the last move
	TObjPtr<AInventory>	Inventory;		// [RH] This actor's inventory
	subsector_t *		subsector;
	ActorFlags4		flags4;			// [RH] Even more flags!
	ActorFlags5		flags5;			// OMG! We need another one.
	ActorFlags7		flags7;			//
	DWORD			effects;			// [RH] see p_effect.h
	angle_t			angle;
	int 			health;
	int PoisonDurationReceived; // Duration left for receiving poison damage.
	SDWORD			tics;				// state tic counter

	// [Doruk-Aksoy] Line 4: what the render copy reads of how the actor looks.
	fixed_t			scaleX, scaleY;		// Scaling values; FRACUNIT is normal size
	fixed_t			alpha;
	fixed_t			pitch;
	WORD			sprite;				// used to find patch_t and flip value
	BYTE			frame;				// sprite frame to draw
	BYTE			FloatBobPhase;
	ActorRenderFlags	renderflags;		// Different rendering flags
	FRenderStyle	RenderStyle;		// Style to draw this actor with
	ActorRenderFlags2	renderflags2;	// [Doruk-Aksoy] UZDoom's second render word (see RF2_* above), in fillcolor's old place since the render copy reads it every tic.
	DWORD			Translation;
	float			renderradius;			// [Doruk-Aksoy] DECORATE's RenderRadius (uzdoom@87b23d160bcbfe8ed35d6ff0921b72f54109ae41): 0 leaves its reach to its model, above 0 it reaches at least that far, below 0 it is never drawn.
	angle_t			roll;	// This was fixed_t before, which is probably wrong
	unsigned int	NetworkFlags;	// [BC] A new set of flags that deal with network games.

	// [Doruk-Aksoy] Line 5: what the render copy reads of where the actor was and what it is drawn with.
	fixed_t PrevX, PrevY, PrevZ;	// [RH] Used to interpolate the view to get >35 FPS
	angle_t PrevAngle;
	angle_t PrevRoll;	// [rc4l] +ROLLSPRITE interpolation, mirrors PrevAngle
	fixed_t			floorclip;		// value to use for floor clipping
	fixed_t			projectilepassheight;	// height for clipping projectile movement against this actor
	fixed_t			projectilepassradius;	// effective radius (half-width) for clipping attacks against this actor, independent of movement radius
	int				fua_material;			// [Doruk-Aksoy] this actor's fua_Material plus one, 0 for none
	int				fua_materialSlot;		// [Doruk-Aksoy] the slot of its own uniform values in level.fua_actorMaterials plus one, 0 for none

	// [Doruk-Aksoy] Line 6: the sector and render list links, and the chase counters.
	AActor			*snext, **sprev;	// links in sector (if needed)
	fixed_t			Speed;
	struct sector_t	*floorsector;
	unsigned int	rcSerial;	// [rc4l] features/gamecopy: this actor's id, given by the first fill that takes it and never reused
	int				rcListed;		// [rc4l] features/gamecopy: its place in the actor list a tic's end made, read only to link that list
	int				rcRecord;		// [rc4l] features/gamecopy: this actor's record in the render copy, written between tics only
	SDWORD			reactiontime;	// if non 0, don't attack yet; used by
									// player to freeze a bit after teleporting
	unsigned int	STFlags;		// [BC] A new set of flags that ST uses.
	SWORD			movecount;		// when 0, select a new dir
	SWORD			strafecount;	// for MF3_AVOIDMELEE
	SDWORD			threshold;		// if > 0, the target will be chased
									// no matter what (even if shot)
	int				TIDtoHate;			// TID of things to hate (0 if none)

	// [Doruk-Aksoy] Line 7: what linking and unlinking read.
	FBlockNode		*BlockNode;			// links in blocks (if needed)
	struct msecnode_t	*touching_sectorlist;	// a linked list of sectors where this object appears (phares 3/14/98)
	ZxLinkedAt		FuaLinkedAt;		// [Doruk-Aksoy] features/relink-in-place: where and how the last link put this actor

	// [Doruk-Aksoy] Line 8: what a step and a chase read past the above.
	fixed_t			dropoffz;		// killough 11/98: the lowest floor over all contacted Sectors.
	fixed_t			MaxDropOffHeight, MaxStepHeight;
	struct sector_t	*ceilingsector;
	line_t			*BlockingLine;	// Line that blocked the last move
	TObjPtr<AActor> goal;			// Monster's goal if not chasing anything
	fixed_t			meleerange;		// specifies how far a melee attack reaches.
	FTextureID		floorpic;			// contacted sec floorpic
	FTextureID		ceilingpic;			// contacted sec ceilingpic

	// [Doruk-Aksoy] Line 9: specials, missiles' damage and gravity, the network id and the chase memory.
	int				special1;
	SDWORD			Damage;			// For missiles and monster railgun
	fixed_t			gravity;		// [GRB] Gravity factor
	int				args[5];		// special arguments
	int				special;		// special
	int				tid;			// thing identifier
	unsigned short	NetID;			// ID used to identify this actor over network games.
	SBYTE			LastLookPlayerNumber;// Player number last looked for (if TIDtoHate == 0)
	SBYTE			visdir;
	BYTE			FuaChasePhase;		// [Doruk-Aksoy] features/chase-trim: which call of a far monster's pair this is
	BYTE			FuaJamWait;			// [Doruk-Aksoy] features/chase-trim: chase calls a jammed walker still waits
	BYTE			FuaJamCount;		// [Doruk-Aksoy] features/chase-trim: re-plans in a row that failed every direction
	BYTE			FuaRoute;			// [Doruk-Aksoy] features/smart-chase: chase calls to the next look at the map, or re-plans left without it
	uint16_t		FuaMemoIndex;		// [Doruk-Aksoy] features/chase-trim: this walker's blocked-direction memo in the pool, 0 for none
	uint16_t		FuaJam;				// [Doruk-Aksoy] features/smart-chase: what is remembered of it in a jam, in that feature's pool, 0 for none
	TObjPtr<AActor>	lastenemy;		// Last known enemy -- killough 2/15/98
	TObjPtr<AActor> LastHeard;		// [RH] Last actor this one heard

	// [Doruk-Aksoy] The cold fields: no traced pass reads them every tic.

	// [BB] Last xyz-position that was sent to the client.
	fixed_t lastX, lastY, lastZ;
	zx::finechase::Course FuaCourse;	// [Doruk-Aksoy] features/fine-chase: where A_fua_Chase has it headed
	zx::finechase::Bank FuaBank;	// [Doruk-Aksoy] features/fine-chase: how far a flyer is drawn leaning
	zx::smoothsteps::StepGlide FuaStep;	// [Doruk-Aksoy] features/smooth-steps: the step it is drawn along
	zx::smoothsteps::TurnGlide FuaTurn;	// [Doruk-Aksoy] features/smooth-steps: the turn it is drawn along

	FTextureID		picnum;				// Draw this instead of sprite if valid

	DWORD			fua_handleSlot;			// [Doruk-Aksoy] features/acs-handles: its slot in this machine's handle table, 0 until a script asks
	int				PainThreshold;			// [Doruk-Aksoy] features/tic-pain: a tic's whole damage must reach it to hurt, 0 for no threshold; on the actor, as every hit reads it and a script setting it makes no rare-field block
	int				fua_spawnTic;			// [MGOOOOOO] features/hitboxviz: the gametic it was spawned in, so a box gone within that tic is still drawn
	int				SpawnTime;				// [Doruk-Aksoy] UZDoom's SpawnTime: level.totaltime when it spawned, what GetAge and GetLevelSpawnTime count from

	// [MGOOOOOO] Effective extents used when deciding whether an attack hits this actor. These are
	// independent of the physical radius/height that govern movement, so an actor can be shot at
	// a wider/taller extent without getting stuck on walls or under low ceilings. A value of 0
	// (unset) falls back to the physical extent (see ComputeAttackExtent in p_attackextent.h).
	fixed_t GetAttackRadius() const { return ComputeAttackExtent(projectilepassradius, radius); }
	// [MGOOOOOO] Scales a custom HitHeight by the crouch shrink (current height vs default height),
	// so a crouching player's vertical attack box shrinks like its physical height does.
	fixed_t GetAttackHeight() const { return ComputeAttackHeight(projectilepassheight, height, GetDefault()->height); }
	// [MGOOOOOO] True when the attack hitbox is larger than the physical box, so an occlusion check
	// is needed to stop the widened box hitting through thin geometry. Smaller/equal boxes skip it.
	bool AttackHitboxEnlarged() const { return AttackHitboxIsEnlarged(GetAttackRadius(), radius, GetAttackHeight(), height); }
	// [MGOOOOOO] features/hitshape: how many sides its attack hitbox has across the map, 4 for the box.
	int GetAttackSides() const { return zx::hitshape::ComputeHitSides(Ext().HitSides); }
	ActorFlags8		flags8;			// [Doruk-Aksoy] UZDoom's flags8 (see MF8_* above).
	ActorFlags9		flags9;			// [Doruk-Aksoy] UZDoom's flags9 (see MF9_* above).
	DWORD			fua_flags;		// [Doruk-Aksoy] ZandroX's own flags (see FUAF_* above).
	DWORD			mvFlags;		// [rc4l] Movement-model flags (see MV_* above).
	DWORD			ThruBits;		// [Doruk-Aksoy] features/thru-bits: UZDoom's pass-through groups, read only for a mover that has some.
	int				fua_index;		// [Doruk-Aksoy] features/actor-refs: the index fua_SetActorIndex gave it, 0 for none, where FastChaseStrafeCount was before it moved to ZxActorExt.
	int				bouncecount;	// Strife's grenades only bounce twice before exploding

	fixed_t			SpawnPoint[3]; 	// For nightmare respawn
	WORD			SpawnAngle;
	BYTE			WeaveIndexXY;	// Separated from special2 because it's used by globally accessible functions.
	BYTE			WeaveIndexZ;
	FNameNoInit		Species;		// For monster families
	TObjPtr<AActor>	tracer;			// Thing being chased/attacked for tracers
	TObjPtr<AActor>	master;			// Thing which spawned this one (prevents mutual attacks)

	AActor			*inext, **iprev;// Links to other mobjs in same bucket
	DWORD			SpawnFlags;		// Increased to DWORD because of Doom 64
	int				special2;		// Special info
	fixed_t			Friction;
	int				activationtype;	// How the thing behaves when activated with USESPECIAL or BUMPSPECIAL

	DWORD			InventoryID;	// A unique ID to keep track of inventory items

	//Added by MC:
	SDWORD id;						// Player ID (for items, # in list.)
	SDWORD			Mass;			// [Doruk-Aksoy] Per actor in the padding after id, as mods keep their own values in it (DnD's drops and burns, read by DECORATE every tic).

	fixed_t FloatSpeed;
	FNameNoInit DamageType;
	FNameNoInit DamageTypeReceived;

	FState *SpawnState;
	FState *MeleeState;		// [Doruk-Aksoy] Per actor, as a scripted marine's weapon (AScriptedMarine::SetWeapon) rewrites both.
	FState *MissileState;

	// [Doruk-Aksoy] The class values every actor of a class shares (features/actor-layout/classfields.h), read from its FActorInfo; a class's defaults object must read its class's own instead, as it may hold its parent's Class.
	const ZxClassFields &Cls() const { return GetClass()->ActorInfo->Fields; }

	// [BC] This is the state that the actor is put into after being spawned on a map (this
	// isn't necessarily the spawn state).
	FState	*InitialState;


	// [BC] End of ST stuff.

	// [Doruk-Aksoy] features/actor-layout: a map-placed actor's starting values for the map reset, NULL for every other actor.
	ZxMapResetState		*FuaMapReset = nullptr;
	// [Doruk-Aksoy] The saved values to read, all zero for an actor that has none.
	const ZxMapResetState &Saved () const { return zx::actorlayout::ComputeBlockRead (FuaMapReset); }
	// [Doruk-Aksoy] The saved values to write, made on the first write.
	ZxMapResetState &SavedForWrite () { return zx::actorlayout::ComputeBlockWrite (FuaMapReset); }
	// [Doruk-Aksoy] features/actor-layout: what a server last sent of this actor in a MoveThing, NULL until one goes out.
	ZxNetDelta			*FuaNetDelta = nullptr;
	// [Doruk-Aksoy] The sent motion to read, all zero for an actor that has none.
	const ZxNetDelta &NetDelta () const { return zx::actorlayout::ComputeBlockRead (FuaNetDelta); }
	// [Doruk-Aksoy] The sent motion to write, made on the first write.
	ZxNetDelta &NetDeltaW () { return zx::actorlayout::ComputeBlockWrite (FuaNetDelta); }
	// [Doruk-Aksoy] Marks the GC pointers this actor keeps in pools off the actor (features/chase-trim's memo).
	void MarkPooled ();

	// [Doruk-Aksoy] features/actor-layout: this actor's rare fields, its own block once written, else its class defaults' (see ZxActorExt).
	ZxActorExt			*FuaExt;
	// [Doruk-Aksoy] The rare fields to read.
	const ZxActorExt &Ext () const { return FuaExt != nullptr ? *FuaExt : ZxActorExt::None(); }
	// [Doruk-Aksoy] The rare fields to write: the actor's own block, copied from what it read on the first write.
	ZxActorExt &ExtW ();
	// [Doruk-Aksoy] Whether the block this actor reads is its own, which only its address in the block tells, since a copy's bytes are the same.
	bool OwnsExt () const { return FuaExt != nullptr && FuaExt->owner == this; }
	// [Doruk-Aksoy] Takes back the block this actor owned before its bytes moved (PClass::Extend's realloc), so whatever is made at the old address never owns it.
	void ReclaimExt () { FuaExt->owner = this; }
	// [Doruk-Aksoy] Frees the block this actor owns and reads none after.
	void FreeOwnedExt () { if (OwnsExt ()) delete FuaExt; FuaExt = nullptr; }
	// [Doruk-Aksoy] Copies another class's defaults over these class defaults (skip_super, DeHackEd's pickups), the rare-field block left their own, not the other's.
	void CopyClassDefaults (const AActor *from) { FreeOwnedExt (); memcpy ((void *)this, (const void *)from, sizeof(AActor)); OwnExt (); }
	// [Doruk-Aksoy] Gives a block read from elsewhere (a parent class's defaults) to this actor as its own copy.
	void OwnExt () { if (FuaExt != nullptr) ExtW (); }
	// [Doruk-Aksoy] Sets one rare field, leaving the block unmade when the value is what the actor already reads.
	template<class T, class V> void SetExt (T ZxActorExt::*field, const V &value)
	{
		T v;
		v = value;
		// [Doruk-Aksoy] The const_cast lets TObjPtr's non-const comparison read the field, and a shared block's pointers are null, so its read barrier writes nothing.
		if (!SameExt(const_cast<T &>(Ext().*field), v))
			ExtW().*field = v;
	}
	template<class T> static bool SameExt (T &a, T &b) { return a == b; }
	// [Doruk-Aksoy] A sound converts to both an int and a name, so it compares by its id.
	static bool SameExt (FSoundID &a, FSoundID &b) { return int(a) == int(b); }
	// [Doruk-Aksoy] The block's GC pointers, and chase-trim's pooled blockers, follow an actor replaced by another, as declared pointers do.
	size_t PointerSubstitution (DObject *old, DObject *notOld);

	// ThingIDs
	static void ClearTIDHashes ();
	void AddToHash ();
	void RemoveFromHash ();

private:
	// [Doruk-Aksoy] features/tid-hash: 16,384 buckets, not 128, so a mod tagging thousands of monsters keeps its chains short.
	static AActor *TIDHash[kZxTidHashSize];
	static AActor *ClientSideTIDHash[kZxTidHashSize];	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: client-side actors' TIDs, which the world never looks up
	static inline int TIDHASH (int key) { return ComputeTidBucket (key); }
	static FSharedStringArena mStringPropertyData;

	friend class FActorIterator;
	friend bool P_IsTIDUsed(int tid);

	sector_t *LinkToWorldForMapThing ();

public:
	void LinkToWorld (bool buggy=false);
	void LinkToWorld (sector_t *sector);
	void UnlinkFromWorld ();
	template<bool kGroups> void LinkToBlocks (fixed_t atx, fixed_t aty, fixed_t linkradius, int group, bool elsewhere, FBlockNode **&alink);	// [Doruk-Aksoy] features/portals
	void LinkToGroups (fixed_t linkradius, FBlockNode **&alink);
	void RelinkInPlace ();		// [Doruk-Aksoy] features/relink-in-place: what unlinking and linking again where the last link was would do
	// [ZandroX] Change radius/height at runtime (relinks to the world so blockmap
	// and sector-touch lists stay valid). If testpos is true, reverts and returns
	// false when the new size does not fit at the actor's current position.
	bool SetSize (fixed_t newradius, fixed_t newheight, bool testpos = false);
	// [ZandroX] Change the attack extent (HitRadius/HitHeight, i.e.
	// projectilepassradius/height) at runtime. Relinks because the blockmap link
	// radius is MAX(radius, GetAttackRadius()); the extent itself is server-authoritative.
	void SetHitSize (fixed_t hitradius, fixed_t hitheight);
	// [MGOOOOOO] features/hitshape: changes its attack hitbox's side count, server-authoritative like the extent and needing no relink.
	void SetHitSides (int hitsides);
	void AdjustFloorClip ();
	// [Doruk-Aksoy] uzdoom@1e2ce9a622, uzdoom@eafd2519b4: where this actor is as another actor, a sector or a line sees it, offset by the linked portals between them.
	template<class Seer>
	fixedvec3 PosRelative (const Seer *other) const
	{
		if (portalGroupsActive) return portals_PosRelative (this, other);
		const fixedvec3 ret = { x, y, z };
		return ret;
	}
	// [Doruk-Aksoy] uzdoom CheckPortalTransition: past a linked ceiling or floor, moved into the space beyond; `linked` when it is in the world's lists now.
	void CheckPortalTransition (bool linked) { if (g_linkedPlanes) ThroughLinkedPlane (linked); }
	void ThroughLinkedPlane (bool linked);
	// [Doruk-Aksoy] PosRelative's x and y for what runs most, by reference since MSVC checks the stack of every function with a fixedvec2 or fixedvec3 on it.
	template<class Seer>
	void PlaceSeen (const Seer *other, fixed_t &ax, fixed_t &ay) const
	{
		ax = x;
		ay = y;
		if (portalGroupsActive) portals_PlaceSeen (this, other, ax, ay);
	}
	// [Doruk-Aksoy] The distance, angle and offset to another actor, each as PosRelative places it.
	fixed_t AproxDistance (const AActor *other) const { fixed_t ox, oy; other->PlaceSeen (this, ox, oy); return P_AproxDistance (x - ox, y - oy); }
	fixed_t AproxDistance3D (const AActor *other) const { return P_AproxDistance (AproxDistance (other), z - other->PosRelative (this).z); }
	angle_t AngleTo (const AActor *other, fixed_t oxofs = 0, fixed_t oyofs = 0) const { fixed_t ox, oy; other->PlaceSeen (this, ox, oy); return R_PointToAngle2 (x, y, ox + oxofs, oy + oyofs); }
	fixedvec2 Vec2To (const AActor *other) const { const fixedvec3 o = other->PosRelative (this); fixedvec2 ret = { o.x - x, o.y - y }; return ret; }
	fixedvec3 Vec3To (const AActor *other) const { const fixedvec3 o = other->PosRelative (this); fixedvec3 ret = { o.x - x, o.y - y, o.z - z }; return ret; }
	virtual void SetOrigin (fixed_t x, fixed_t y, fixed_t z);
	bool InStateSequence(FState * newstate, FState * basestate);
	int GetTics(FState * newstate);
	bool SetState (FState *newstate, bool nofunction=false);
	// [BB] Free the network ID of the actor.
	void FreeNetID ();
	// [BB] Completely hides the actor if it's still needed for a map reset, otherwise destroys the actor.
	void HideOrDestroyIfSafe ();
	// [BB] Called before being hidden by HideOrDestroyIfSafe().
	virtual void PrepareForHiding ();
	// [BC]
	bool InSpawnState( );
	bool InDeathState();
	// [BB]
	bool InState(FState *pState, unsigned int *pOffset = NULL, FState *pCurrentActorStateOverride = NULL ) const;
	bool InState(FName label) const;

	virtual bool UpdateWaterLevel (fixed_t oldz, bool splash=true);
	bool isFast();
	bool isSlow();
	void SetIdle(bool nofunction=false);
	void ClearCounters();
	FState *GetRaiseState();
	void Revive();

	FState *FindState (FName label) const
	{
		return GetClass()->ActorInfo->FindState(1, &label);
	}

	FState *FindState (FName label, FName sublabel, bool exact = false) const
	{
		FName names[] = { label, sublabel };
		return GetClass()->ActorInfo->FindState(2, names, exact);
	}

	FState *FindState(int numnames, FName *names, bool exact = false) const
	{
		return GetClass()->ActorInfo->FindState(numnames, names, exact);
	}

	bool HasSpecialDeathStates () const;

	// begin of GZDoom specific additions
	// [Doruk-Aksoy] lightassociations moved to FActorInfo::FuaLightAssociations, as it is the class's (features/gldefs), and hasmodel to line 2's padding.
	// end of GZDoom specific additions

	size_t PropagateMark();
};

// [Doruk-Aksoy] features/acs-handles: this machine's handle table (acshandles.cpp), read inline by FActorIterator and ActorOf.
namespace zx { namespace acshandles { namespace detail { extern HandleTable g_table; } } }

class FActorIterator
{
public:
	FActorIterator (int i) : base (NULL), id (i), hash (AActor::TIDHash)
	{
	}
	FActorIterator (int i, AActor *start) : base (start), id (i), hash (AActor::TIDHash)
	{
	}
	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: the TID's actors on a caller's side, a client-side caller finding only client-side ones.
	static FActorIterator OnSide (int i, bool clientSide)
	{
		FActorIterator it (i);
		it.hash = clientSide ? AActor::ClientSideTIDHash : AActor::TIDHash;
		return it;
	}
	AActor *Next ()
	{
		// [Doruk-Aksoy] features/actor-refs: an id at or below kRefMax is a reference, resolved inline with no call, whose one actor cycles with NULL as a TID's chain does.
		if (id <= 0)
		{
			if (id <= zx::acshandles::kRefMax)
				return base = base != NULL ? NULL : static_cast<AActor *> (const_cast<void *> (zx::acshandles::detail::g_table.Resolve (id)));
			if (id == 0)
				return NULL;
		}
		if (!base)
			base = hash[AActor::TIDHASH (id)];
		else
			base = base->inext;

		while (base && base->tid != id)
			base = base->inext;

		return base;
	}
private:
	AActor *base;
	int id;
	AActor **hash;
};

template<class T>
class TActorIterator : public FActorIterator
{
public:
	TActorIterator (int id) : FActorIterator (id) {}
	T *Next ()
	{
		AActor *actor;
		do
		{
			actor = FActorIterator::Next ();
		} while (actor && !actor->IsKindOf (RUNTIME_CLASS(T)));
		return static_cast<T *>(actor);
	}
};

class NActorIterator : public FActorIterator
{
	const PClass *type;
public:
	NActorIterator (const PClass *cls, int id) : FActorIterator (id) { type = cls; }
	NActorIterator (FName cls, int id) : FActorIterator (id) { type = PClass::FindClass(cls); }
	NActorIterator (const char *cls, int id) : FActorIterator (id) { type = PClass::FindClass(cls); }
	AActor *Next ()
	{
		AActor *actor;
		if (type == NULL) return NULL;
		do
		{
			actor = FActorIterator::Next ();
		} while (actor && !actor->IsKindOf (type));
		return actor;
	}
};

bool P_IsTIDUsed(int tid);
int P_FindUniqueTID(int start_tid, int limit);

inline AActor *Spawn (const PClass *type, fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement)
{
	return AActor::StaticSpawn (type, x, y, z, allowreplacement);
}

AActor *Spawn (const char *type, fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement);
AActor *Spawn (FName classname, fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement);

template<class T>
inline T *Spawn (fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement)
{
	return static_cast<T *>(AActor::StaticSpawn (RUNTIME_CLASS(T), x, y, z, allowreplacement));
}


void PrintMiscActorInfo(AActor * query);

#define S_FREETARGMOBJ	1

//==========================================================================
//
// IDList
//
// Manages IDs to reference a certain type of objects over the network.
// Since it still mimics the old Actor ID mechanism, 0 is never assigned as
// ID.
//
// @author Benjamin Berkels
//
//==========================================================================

template <typename T>
class IDList
{
private:
	// List of all possible network ID's for an actor.
	typedef struct
	{
		// If this node is occupied, this is the actor occupying it.
		T	*pActor;

	} IDNODE_t;

	IDNODE_t _entries[zx::netids::kIdCount];
	// [rc4l] One entry and one bit for every value a net id can take.
	static_assert ( zx::netids::kIdCount == static_cast<unsigned>(( std::numeric_limits<unsigned short>::max )( )) + 1, "a net id is an unsigned short" );
	unsigned short _firstFreeID;
	// [Kaori-Chani] The id freed last, which fua_dev_reusenetids hands out again at once (B.11).
	unsigned short _lastFreed;
	// [Kaori-Chani] Each id's generation, which freeing a dynamic id moves on, so a reference to it
	// names the occupant it meant (B.11).
	unsigned char _generation[zx::netids::kIdCount];
	// [rc4l] Which ids are free, a bit each, the one record of it, so getNewID finds the next a word at a time (features/netids).
	uint64_t _freeBits[zx::netids::kIdWords];

	inline bool isIndexValid ( const unsigned short netID ) const
	{
		return ( netID > 0 );
	}
public:
	void clear ( );

	// [BB] Rebuild the global list of used / free NetIDs from scratch.
	void rebuild ( );

	IDList ( )
	{
		memset ( _generation, 0, sizeof ( _generation ));
		clear ( );
	}

	void useID ( const unsigned short netID, T *actor );

	void freeID ( const unsigned short netID )
	{
		if ( isIndexValid ( netID ) )
		{
			_entries[netID].pActor = NULL;
			zx::netids::ComputeMarkId ( _freeBits, netID, true );
			_lastFreed = netID;
			// [Kaori-Chani] A player's id is its own for the session, its bodies one occupant.
			if ( netID >= firstDynamicID( ))
				++_generation[netID];
		}
	}

	// [Kaori-Chani] The generation of the occupant an id holds, or the next one it gives out.
	unsigned char generation ( const unsigned short netID ) const
	{
		return ( _generation[netID] );
	}

	unsigned short getNewID ( );

	T* findPointerByID ( const unsigned short netID ) const
	{
		if ( isIndexValid ( netID ) == false )
			return ( NULL );

		if (( zx::netids::ComputeIdFree ( _freeBits, netID ) == false ) && ( _entries[netID].pActor ))
			return ( _entries[netID].pActor );

		return ( NULL );
	}

	// [Kaori-Chani] features/net-snapshot: the id reserved for a player, or 0 if the number is
	// out of range. A player's body keeps one id for the whole session, so a mirror can be made
	// before its spawn arrives.
	static unsigned short reservedIDForPlayer ( const int playernum )
	{
		if (( playernum < 0 ) || ( playernum >= MAXPLAYERS ))
			return ( 0 );
		return ( static_cast<unsigned short>( playernum ) + 1 );
	}

	// [Kaori-Chani] The lowest id the allocator may hand out, every id below it being a player's.
	static unsigned short firstDynamicID ( )
	{
		return ( static_cast<unsigned short>( MAXPLAYERS ) + 1 );
	}
};

extern	IDList<AActor> g_ActorNetIDList;
#endif // __P_MOBJ_H__
