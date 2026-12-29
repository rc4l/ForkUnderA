/*
** info.h
**
**---------------------------------------------------------------------------
** Copyright 1998-2007 Randy Heit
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

#ifndef __INFO_H__
#define __INFO_H__

#include <stddef.h>
#if !defined(_WIN32)
#include <inttypes.h>		// for intptr_t
#elif !defined(_MSC_VER)
#include <stdint.h>			// for mingw
#endif

#include "dobject.h"
#include "doomdef.h"

#include "m_fixed.h"
#include "m_random.h"
#include "features/decorate-uzdoom/actioncontext.h"
#include "features/actor-layout/classfields.h"   // [Doruk-Aksoy] ZxClassFields, the class values its actors read through Cls
#include "features/subtic/computation/subtic_compute.h"   // [Doruk-Aksoy] ComputeFrameTimed, FState::IsTimed's test

struct Baggage;
class FScanner;
struct FActorInfo;
class FArchive;
namespace zx { namespace actorsync { struct SyncKeys; }}	// [Doruk-Aksoy] features/actor-sync
class FIntCVar;

// Sprites that are fixed in position because they can have special meanings.
enum
{
	SPR_TNT1,		// The empty sprite
	SPR_FIXED,		// Do not change sprite or frame
	SPR_NOCHANGE,	// Do not change sprite (frame change is okay)
};

struct FState
{
	FState		*NextState;
	actionf_p	ActionFunc;
	WORD		sprite;
	SWORD		Tics;
	WORD		TicRange;
	BYTE		Frame;
	BYTE		DefineFlags;	// Unused byte so let's use it during state creation.
	int			Misc1;			// Was changed to SBYTE, reverted to long for MBF compat
	int			Misc2;			// Was changed to BYTE, reverted to long for MBF compat
	short		Light;
	BYTE		Fullbright:1;	// State is fullbright
	BYTE		SameFrame:1;	// Ignore Frame (except when spawning actor)
	BYTE		Fast:1;
	BYTE		NoDelay:1;		// Spawn states executes its action normally
	BYTE		CanRaise:1;		// Allows a monster to be resurrected without waiting for an infinate frame
	BYTE		Slow:1;			// Inverse of fast
	BYTE		FuaClientSetup:1;	// [Doruk-Aksoy] features/client-setup: a frame a ClientSetup walk owns, whose action SetState never runs
	BYTE		NoScale:1;		// [Doruk-Aksoy] features/subtic: fua_NoScale, no speed factor changes the frame's time
	WORD		TicFrac;		// [Doruk-Aksoy] features/subtic: the fraction of a tic past Tics, in 1/65536
	int			ParameterIndex;

	inline int GetFrame() const
	{
		return Frame;
	}
	inline bool GetSameFrame() const
	{
		return SameFrame;
	}
	inline int GetFullbright() const
	{
		return Fullbright ? 0x10 /*RF_FULLBRIGHT*/ : 0;
	}
	// [Doruk-Aksoy] features/subtic: whether the frame lasts any time, a fraction of a tic counting.
	inline bool IsTimed() const
	{
		return zx::subtic::ComputeFrameTimed(Tics, TicRange, TicFrac);
	}
	// [Doruk-Aksoy] features/subtic: whether SetState never passes the frame, its whole tics saying so; a fraction alone may be passed by the carry.
	inline bool IsTimedWhole() const
	{
		return zx::subtic::ComputeFrameTimed(Tics, TicRange, 0);
	}
	inline int GetTics() const
	{
		if (TicRange == 0)
		{
			return Tics;
		}
		return Tics + pr_statetics.GenRand32() % (TicRange + 1);
	}
	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: a client-side actor's random tics come from a stream of their own, so the world's draws stay the same online and off.
	inline int GetClientSideTics() const
	{
		if (TicRange == 0)
		{
			return Tics;
		}
		return Tics + pr_csstatetics.GenRand32() % (TicRange + 1);
	}
	inline int GetMisc1() const
	{
		return Misc1;
	}
	inline int GetMisc2() const
	{
		return Misc2;
	}
	inline FState *GetNextState() const
	{
		return NextState;
	}
	inline bool GetNoDelay() const
	{
		return NoDelay;
	}
	inline bool GetCanRaise() const
	{
		return CanRaise;
	}
	inline void SetFrame(BYTE frame)
	{
		Frame = frame - 'A';
	}
	void SetAction(PSymbolActionFunction *func, bool setdefaultparams = true)
	{
		if (func != NULL)
		{
			ActionFunc = func->Function;
			if (setdefaultparams) ParameterIndex = func->defaultparameterindex+1;
		}
		else 
		{
			ActionFunc = NULL;
			if (setdefaultparams) ParameterIndex = 0;
		}
	}
	// [Doruk-Aksoy] psprite and pspIndex say a weapon layer runs the state, which DECORATE's stateinfo reads.
	inline bool CallAction(AActor *self, AActor *stateowner, StateCallData *statecall = NULL, bool psprite = false, int pspIndex = 0)
	{
		if (ActionFunc != NULL)
		{
			// [Kaori-Chani] features/net-snapshot: the actor whose action spawns whatever is
			// spawned here, and whose own action sound its client copy plays.
			extern AActor *g_pSnapActionSelf;
			AActor *const pPrevSelf = g_pSnapActionSelf;
			g_pSnapActionSelf = self;
			{
				// [Doruk-Aksoy] The invoker, the state and how it was reached, which DECORATE's invoker and stateinfo read while it runs.
				const zx::decorateuzdoom::ActionContextScope context(self, stateowner, this, psprite, statecall != NULL, pspIndex);
				ActionFunc(self, stateowner, this, ParameterIndex-1, statecall);
			}
			g_pSnapActionSelf = pPrevSelf;
			return true;
		}
		else
		{
			return false;
		}
	}
	static const PClass *StaticFindStateOwner (const FState *state);
	static const PClass *StaticFindStateOwner (const FState *state, const FActorInfo *info);
	static FRandom pr_statetics;
	static FCRandom pr_csstatetics;
};

struct FStateLabels;
struct FStateLabel
{
	FName Label;
	FState *State;
	FStateLabels *Children;
};

struct FStateLabels
{
	int NumLabels;
	FStateLabel Labels[1];

	FStateLabel *FindLabel (FName label);

	void Destroy();	// intentionally not a destructor!
};



FArchive &operator<< (FArchive &arc, FState *&state);

#include "gametype.h"

// Standard pre-defined skin colors
struct FPlayerColorSet
{
	struct ExtraRange
	{
		BYTE RangeStart, RangeEnd;	// colors to remap
		BYTE FirstColor, LastColor;	// colors to map to
	};

	FName Name;			// Name of this color

	int Lump;			// Lump to read the translation from, otherwise use next 2 fields
	BYTE FirstColor, LastColor;		// Describes the range of colors to use for the translation

	BYTE RepresentativeColor;		// A palette entry representative of this translation,
									// for map arrows and status bar backgrounds and such
	BYTE NumExtraRanges;
	ExtraRange Extra[6];
};

struct DmgFactors : public TMap<FName, fixed_t>
{
	fixed_t *CheckFactor(FName type);
};
typedef TMap<FName, int> PainChanceList;
typedef TMap<FName, PalEntry> PainFlashList;
typedef TMap<int, FPlayerColorSet> FPlayerColorSetMap;



struct DamageTypeDefinition
{
public:
	DamageTypeDefinition() { Clear(); }

	fixed_t DefaultFactor;
	bool ReplaceFactor;
	bool NoArmor;

	void Apply(FName const type);
	void Clear()
	{
		DefaultFactor = FRACUNIT;
		ReplaceFactor = false;
		NoArmor = false;
	}

	static DamageTypeDefinition *Get(FName const type);
	static bool IgnoreArmor(FName const type);
	static int ApplyMobjDamageFactor(int damage, FName const type, DmgFactors const * const factors);
};


struct FActorInfo
{
	static void StaticInit ();
	static void StaticSetActorNums ();

	void BuildDefaults ();
	void ApplyDefaults (BYTE *defaults);
	void RegisterIDs ();
	void SetDamageFactor(FName type, fixed_t factor);
	void SetPainChance(FName type, int chance);
	void SetPainFlash(FName type, PalEntry color);
	bool GetPainFlash(FName type, PalEntry *color) const;
	void SetColorSet(int index, const FPlayerColorSet *set);

	FState *FindState (int numnames, FName *names, bool exact=false) const;
	FState *FindStateByString(const char *name, bool exact=false);
	FState *FindState (FName name) const
	{
		return FindState(1, &name);
	}

	bool OwnsState(const FState *state)
	{
		return state >= OwnedStates && state < OwnedStates + NumOwnedStates;
	}

	FActorInfo *GetReplacement (bool lookskill=true);
	FActorInfo *GetReplacee (bool lookskill=true);

	PClass *Class;
	FState *OwnedStates;
	FActorInfo *Replacement;
	FActorInfo *Replacee;
	int NumOwnedStates;
	BYTE GameFilter;
	WORD SpawnID;
	WORD ConversationID;
	SWORD DoomEdNum;
	FStateLabels *StateList;
	DmgFactors *DamageFactors;
	PainChanceList *PainChances;
	PainFlashList *PainFlashes;
	FPlayerColorSetMap *ColorSets;
	TArray<const PClass *> VisibleToPlayerClass;
	TArray<const PClass *> RestrictedToPlayerClass;
	TArray<const PClass *> ForbiddenToPlayerClass;
	void *FuaLightAssociations = nullptr;	// [Doruk-Aksoy] features/gldefs: the class's GLDEFS frame lights, once kept in every actor
	void *FuaEffect = nullptr;	// [Doruk-Aksoy] features/effects: the class's FUA_EFFECT verdict and stand-in, made at its first effect
	void *FuaPhases = nullptr;	// [Doruk-Aksoy] features/subtic: the frames its known labels point at and the phase each sets, made at first use
	void *FuaAnimLines = nullptr;	// [Doruk-Aksoy] features/subtic: its fua_AnimSpeed, fua_MinAnimTics and fua_AnimPhase lines
	void *FuaMoveSpans = nullptr;	// [Doruk-Aksoy] features/move-record: the class's See, Spawn and Idle sequences, found at its first move
	FState *FuaClientSetup = nullptr;	// [Doruk-Aksoy] features/client-setup: the class's ClientSetup label, found as its states are installed
	int FuaClientSetupFrames = 0;		// [Doruk-Aksoy] features/client-setup: how many frames from it the walk runs
	const zx::actorsync::SyncKeys *FuaSyncKeys = nullptr;	// [Doruk-Aksoy] features/actor-sync: the class's synced actor-data keys, null for none
	bool FuaLightsAttached = false;		// [Doruk-Aksoy] features/gldefs: an actor of the class was given a dynamic light since GLDEFS was read
	bool DehackedThing = false;		// [Doruk-Aksoy] features/mbf21: a loaded DeHackEd patch can name the class, so its death drops its items once
	FIntCVar *DistanceCheck = nullptr;	// [Doruk-Aksoy] uzdoom@3f0ed5d252: the int CVar past whose distance from the view the class is not drawn
	uint32_t RenderRequired = 0;		// [Doruk-Aksoy] uzdoom@712d21e26a: the RFF_ features a renderer must have to draw the class
	uint32_t RenderHidden = 0;		// [Doruk-Aksoy] uzdoom@712d21e26a: the RFF_ features that keep a renderer having one from drawing it
	ZxClassFields Fields;	// [Doruk-Aksoy] features/actor-layout: what each of its actors once held a copy of, inherited as its defaults are
};

// [rc4l] uzdoom@15dbbc913 -- a plain TMap now, with the entry carrying the map special and its
// args so MAPINFO can define editor numbers that are not actors at all.
struct FDoomEdEntry
{
	const PClass *Type;
	short Special;
	signed char ArgsDefined;	// [Doruk-Aksoy] how many of Args replace the map thing's, as uzdoom@bd95c5eadf counts them
	bool NoSkillFlags;			// [Doruk-Aksoy] spawns on every skill, uzdoom@050acc9271
	int Args[5];
};

// [rc4l] uzdoom@9e5bf3812 -- the special mapthings that used to be recognised by hardcoded
// number checks in P_SpawnMapThing are now MAPINFO entries carrying one of these codes.
enum ESpecialMapthings
{
	SMT_Player1Start = 1,
	SMT_Player2Start,
	SMT_Player3Start,
	SMT_Player4Start,
	SMT_Player5Start,
	SMT_Player6Start,
	SMT_Player7Start,
	SMT_Player8Start,
	SMT_DeathmatchStart,
	SMT_SSeqOverride,
	SMT_PolyAnchor,
	SMT_PolySpawn,
	SMT_PolySpawnCrush,
	SMT_PolySpawnHurt,
	SMT_SlopeFloorPointLine,
	SMT_SlopeCeilingPointLine,
	SMT_SetFloorSlope,
	SMT_SetCeilingSlope,
	SMT_VavoomFloor,
	SMT_VavoomCeiling,
	SMT_CopyFloorPlane,
	SMT_CopyCeilingPlane,
	SMT_VertexFloorZ,
	SMT_VertexCeilingZ,

};

typedef TMap<int, FDoomEdEntry> FDoomEdMap;

extern FDoomEdMap DoomEdMap;

void InitActorNumsFromMapinfo();

int GetSpriteIndex(const char * spritename, bool add = true);
TArray<FName> &MakeStateNameList(const char * fname);
void AddStateLight(FState *state, const char *lname);

#endif	// __INFO_H__
