/*
** p_effect.h
**
**---------------------------------------------------------------------------
** Copyright 1998-2006 Randy Heit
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

// [rc4l] Guarded, since features/gamecopy's particle copy includes it beside files that already do.
#ifndef __P_EFFECT_H__
#define __P_EFFECT_H__

#include "vectors.h"
#include "tables.h"

#define FX_ROCKET				0x00000001
#define FX_GRENADE				0x00000002
#define FX_RESPAWNINVUL			0x00000020
#define FX_VISIBILITYPULSE		0x00000040
#define	FX_VISIBILITYFLICKER	0x00000080

#define FX_FOUNTAINMASK		0x00070000
#define FX_FOUNTAINSHIFT	16
#define FX_REDFOUNTAIN		0x00010000
#define FX_GREENFOUNTAIN	0x00020000
#define FX_BLUEFOUNTAIN		0x00030000
#define FX_YELLOWFOUNTAIN	0x00040000
#define FX_PURPLEFOUNTAIN	0x00050000
#define FX_BLACKFOUNTAIN	0x00060000
#define FX_WHITEFOUNTAIN	0x00070000

struct subsector_t;

// [RH] Particle details
struct particle_t
{
	fixed_t	x,y,z;
	fixed_t velx,vely,velz;
	fixed_t accx,accy,accz;
	// [Doruk-Aksoy] UZDoom's alpha, fade, size and size step, as floats, so ACS SpawnParticle's particles fade, grow and shrink as UZDoom's do.
	float	alpha, fadestep;
	float	size, sizestep;
	int		color;
	BYTE	ttl;
	BYTE	bright;
	BYTE	notimefreeze;	// [Doruk-Aksoy] Ported from uzdoom@f787056198: moves on while the level is frozen (SPF_NOTIMEFREEZE).
	WORD	tnext;
	WORD	snext;
	subsector_t * subsector;
};

extern particle_t *Particles;
extern TArray<WORD>		ParticlesInSubsec;
extern WORD				ActiveParticles;   // [rc4l] the first active particle, which features/gamecopy copies the list from

const WORD NO_PARTICLE = 0xffff;

void P_ClearParticles ();
void P_FindParticleSubsectors ();


class AActor;

particle_t *JitterParticle (int ttl);
particle_t *JitterParticle (int ttl, float drift);

namespace zx { namespace acsparity { struct ParticleSpawn; } }
// [Doruk-Aksoy] Ported from UZDoom's P_SpawnParticle: one particle as ACS SpawnParticle makes it, NULL when every particle is in use.
particle_t *P_SpawnAcsParticle (const zx::acsparity::ParticleSpawn &spawn);

void P_ThinkParticles (void);
void P_InitEffects (void);
void P_RunEffects (void);

// [rc4l] Per-tic effect-actor registry (see p_effect.cpp): actors self-register from
// AActor::Tick so P_RunEffects doesn't walk the whole thinker list. Cleared each P_Ticker.
void P_ClearEffectRegistry (void);
void P_RegisterEffectActor (AActor *actor);

void P_RunEffect (AActor *actor, int effects);

// [Doruk-Aksoy] features/portals: a stretch of a rail's way, one for each side of a portal it went through.
struct FRailSegment
{
	FVector3 start, end;
};

void P_DrawRailTrail (AActor *source, const TArray<FRailSegment> &trail, int color1,
	int color2, float maxdiff = 0, int flags = 0, const PClass *spawnclass = NULL,
	angle_t angle = 0, int duration = 35, float sparsity = 1.0, float drift = 1.0,
	int SpiralOffset = 270,
	const PClass *weapon = NULL);	// [Kaori-Chani] the gun a player shot, NULL for the ready one
void P_DrawSplash (int count, fixed_t x, fixed_t y, fixed_t z, angle_t angle, int kind);
void P_DrawSplash2 (int count, fixed_t x, fixed_t y, fixed_t z, angle_t angle, int updown, int kind);
void P_DisconnectEffect (AActor *actor);

#endif // __P_EFFECT_H__
