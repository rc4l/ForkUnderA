/*
** d_dehacked.h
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

#ifndef __D_DEHACK_H__
#define __D_DEHACK_H__

#include "a_pickups.h"

class ADehackedPickup : public AInventory
{
	DECLARE_CLASS (ADehackedPickup, AInventory)
	HAS_OBJECT_POINTERS
public:
	void Destroy ();
	const char *PickupMessage ();
	bool ShouldRespawn ();
	bool ShouldStay ();
	bool TryPickup (AActor *&toucher);
	void PlayPickupSound (AActor *toucher);
	void DoPickupSpecial (AActor *toucher);
	void Serialize(FArchive &arc);
private:
	const PClass *DetermineType ();
	AInventory *RealPickup;
public:
	bool droppedbymonster;
	// [RK] Accessor
	AInventory* GetRealPickup();
};

// [rc4l] MBF21 thing-flag translation. Applies (set=true) or clears (set=false) a set of MBF21
// flag bits (DEH21F_*, see features/mbf21/computation/mbf21_flags_compute.h) on an actor's native
// flag words. Shared by the "MBF21 Bits" DeHackEd parser and, later, the A_AddFlags/A_RemoveFlags/
// A_JumpIfFlagsSet codepointers.
void DEH_ChangeMBF21Flags (AActor *actor, DWORD bits, bool set);
// True when every MBF21 bit in `bits` is currently set on the actor (for A_JumpIfFlagsSet).
bool DEH_CheckMBF21Flags (AActor *actor, DWORD bits);
// Same pair for the vanilla Doom thing-flag word the MBF21 flag codepointers take as their first arg.
void DEH_ChangeVanillaFlags (AActor *actor, DWORD bits, bool set);
bool DEH_CheckVanillaFlags (AActor *actor, DWORD bits);

int D_LoadDehLumps();
bool D_LoadDehLump(int lumpnum);
bool D_LoadDehFile(const char *filename);
void FinishDehPatch ();

// [Doruk-Aksoy] A frame's DeHackEd number once the patches are applied, or -1 where none reaches it (UZDoom's FState::DehIndex).
int DEH_FrameNumber (const FState *state);
// [Doruk-Aksoy] The frame a DeHackEd number names once the patches are applied, or NULL (UZDoom's dehExtStates).
FState *DEH_FrameByNumber (int number);
// [Doruk-Aksoy] A DeHackEd sound number's sound (1 is the pistol, 0 none), a DSDHacked one past the table by its [SOUNDS] name, for lumps read after the patches (ID24 finales).
FSoundID DEH_SoundForNumber (int number);
// [Doruk-Aksoy] The weapon and ammo classes DeHackEd numbers name (0 the fist, 0 the clip), or NULL, for lumps read after the patches (ID24 SBARDEF).
const class PClass *DEH_WeaponForNumber (int number);
const class PClass *DEH_AmmoForNumber (int number);
// [Doruk-Aksoy] Forgets DSDHacked's classes and frames before a restart frees the classes they point into, so the next patches make them again.
void DEH_ClearDsdTables ();

// [TP] & [Zalewa]
TArray<FString> D_GetDehFileNames();
const TArray<FString>& D_GetDehFiles( );

#endif //__D_DEHACK_H__
