/*
** d_dehacked.cpp
** Parses dehacked/bex patches and changes game structures accordingly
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
** Much of this file is fudging code to compensate for the fact that most of
** what could be changed with Dehacked is no longer in the same state it was
** in as of Doom 1.9. There is a lump in zdoom.wad (DEHSUPP) that stores most
** of the lookup tables used so that they need not be loaded all the time.
** Also, their total size is less in the lump than when they were part of the
** executable, so it saves space on disk as well as in memory.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <climits>
#include <cstdint>
#include <string>
#include <vector>

#include "doomtype.h"
#include "templates.h"
#include "doomstat.h"
#include "info.h"
#include "d_dehacked.h"
#include "s_sound.h"
#include "g_level.h"
#include "cmdlib.h"
#include "gstrings.h"
#include "m_alloc.h"
#include "m_misc.h"
#include "w_wad.h"
#include "d_player.h"
#include "r_state.h"
#include "gi.h"
#include "c_dispatch.h"
#include "decallib.h"
#include "v_palette.h"
#include "a_sharedglobal.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "vectors.h"
#include "dobject.h"
#include "r_data/r_translate.h"
#include "sc_man.h"
#include "i_system.h"
#include "doomerrors.h"
#include "p_effect.h"
#include "farchive.h"
// [BC] New #includes.
#include "cl_demo.h"
#include "network.h"
#include "sv_commands.h"
#include "features/mbf21/computation/dehacked_fields_compute.h"
#include "features/mbf21/computation/dehacked_pool_compute.h"
#include "features/mbf21/computation/mbf21_flags_compute.h"
#include "features/mbf21/computation/dehflags_compute.h"
#include "features/mbf21/computation/dehweapons_compute.h"
#include "features/mbf21/computation/dehthing_compute.h"
#include "features/mbf21/computation/dehsound_compute.h"
#include "features/decorate-uzdoom/vanillatrans.h"

// [SO] Just the way Randy said to do it :)
// [RH] Made this CVAR_SERVERINFO
CVAR (Int, infighting, 0, CVAR_SERVERINFO)

static bool LoadDehSupp ();
static void UnloadDehSupp ();


// This is a list of all the action functions used by each of Doom's states.
static TArray<PSymbol *> Actions;

// These are the original heights of every Doom 2 thing. They are used if a patch
// specifies that a thing should be hanging from the ceiling but doesn't specify
// a height for the thing, since these are the heights it probably wants.
static TArray<int> OrgHeights;

// DeHackEd made the erroneous assumption that if a state didn't appear in
// Doom with an action function, then it was incorrect to assign it one.
// This is a list of the states that had action functions, so we can figure
// out where in the original list of states a DeHackEd codepointer is.
// (DeHackEd might also have done this for compatibility between Doom
// versions, because states could move around, but actions would never
// disappear, but that doesn't explain why frame patches specify an exact
// state rather than a code pointer.)
static TArray<int> CodePConv;

// [TP] Which external patches are currently applied?
static TArray<FString> g_LoadedDehFiles;

// Sprite names in the order Doom originally had them.
struct DEHSprName
{
	char c[5];
};
static TArray<DEHSprName> OrgSprNames;

// [rc4l] A frame's "Sprite number", resolved when the patch ends because its [SPRITES] names may come after the frame (Eviternity II's do).
struct DehFrameSprite
{
	int frameNum;
	int dehSprite;
};
static TMap<FState *, DehFrameSprite> DehFrameSprites;

struct StateMapper
{
	FState *State;
	int StateSpan;
	const PClass *Owner;
	bool OwnerIsPickup;
};

static TArray<StateMapper> StateMap;

// Sound equivalences. When a patch tries to change a sound,
// use these sound names.
static TArray<FSoundID> SoundMap;

// [Doruk-Aksoy] A DEHSUPP list block from its opening brace, its names in order.
static void ReadDehSuppNames(FScanner &sc, TArray<FString> &out)
{
	sc.MustGetStringName("{");
	while (!sc.CheckString("}"))
	{
		sc.MustGetString();
		out.Push(sc.String);
		if (sc.CheckString("}")) break;
		sc.MustGetStringName(",");
	}
}

// [Doruk-Aksoy] The engine's own DEHSUPP list block on its own, for lumps read after the patches' tables are freed or when a game loads no patch.
static void ReadDehSuppBlock(const char *block, TArray<FString> &out)
{
	const int lump = Wads.CheckNumForName("DEHSUPP");
	if (lump == -1 || Wads.GetLumpFile(lump) != 0) return;
	FScanner sc;
	sc.OpenLumpNum(lump);
	sc.SetCMode(true);
	while (sc.GetString())
	{
		if (sc.Compare(block))
		{
			ReadDehSuppNames(sc, out);
			return;
		}
	}
}

// Names of different actor types, in original Doom 2 order
static TArray<const PClass *> InfoNames;

// [rc4l] DSDHacked (doomwiki.org/wiki/DSDhacked): once a patch identifies itself as
// "Doom version = 2021", thing/frame numbers beyond the static DEHEXTRA pools are no longer errors
// -- DECOHack output routinely starts content at large arbitrary bases (e.g. 70000). Matching
// GZDoom, such numbers get a class/state created lazily on first reference rather than a giant
// static pool. Each is permanent for the process's life so pointers into it stay valid. Declared
// up here so both FindState (lazy states) and FindOrCreateDsdActor (below) can see them.
static bool DsdHackedEnabled = false;
static TMap<int, PClass *> DsdActors;
static TMap<int, FState *> DsdStates;
// [Doruk-Aksoy] Every frame a patch can number and its number, kept past FinishDehPatch for saves, the netcode and P_SetSafeFlash.
static TMap<int, FState *> DehFrames;
static TMap<const FState *, int> DehFrameNumbers;

// bit flags for PatchThing (a .bex extension):
struct BitName
{
	char Name[20];
	BYTE Bit;
	BYTE WhichFlags;
};

static TArray<BitName> BitNames;

// Render styles
struct StyleName
{
	char Name[20];
	BYTE Num;
};

static TArray<StyleName> StyleNames;

static TArray<const PClass *> AmmoNames;
static TArray<const PClass *> WeaponNames;

// DeHackEd trickery to support MBF-style parameters
// List of states that are hacked to use a codepointer
struct MBFParamState
{
	FState *state;
	int pointer;
};
static TArray<MBFParamState> MBFParamStates;
// Data on how to correctly modify the codepointers
struct CodePointerAlias
{
	char name[20];
	char alias[20];
	BYTE params;
};
static TArray<CodePointerAlias> MBFCodePointers;

struct AmmoPerAttack
{
	actionf_p func;
	int ammocount;
};

DECLARE_ACTION(A_Punch)
DECLARE_ACTION(A_FirePistol)
DECLARE_ACTION(A_FireShotgun)
DECLARE_ACTION(A_FireShotgun2)
DECLARE_ACTION(A_FireCGun)
DECLARE_ACTION(A_FireMissile)
DECLARE_ACTION_PARAMS(A_Saw)
DECLARE_ACTION(A_FirePlasma)
DECLARE_ACTION(A_FireBFG)
DECLARE_ACTION(A_FireOldBFG)
DECLARE_ACTION_PARAMS(A_FireRailgun) // [TP/BB] Added params
DECLARE_ACTION_PARAMS(A_ConsumeAmmo)	// [Doruk-Aksoy] MBF21, recognised in a patched weapon's Fire chain

// Default ammo use of the various weapon attacks
static AmmoPerAttack AmmoPerAttacks[] = {
	{ AF_A_Punch, 0},
	{ AF_A_FirePistol, 1},
	{ AF_A_FireShotgun, 1}, 
	{ AF_A_FireShotgun2, 2},
	{ AF_A_FireCGun, 1},
	{ AF_A_FireMissile, 1},
	{ AFP_A_Saw, 0},
	{ AF_A_FirePlasma, 1},
	{ AF_A_FireBFG, -1},	// uses deh.BFGCells
	{ AF_A_FireOldBFG, 1},
	{ AFP_A_FireRailgun, 1}, // [TP/BB] Added params
	{ NULL, 0}
};


// Miscellaneous info that used to be constant
DehInfo deh =
{
	100,	// .StartHealth
	 50,	// .StartBullets
	100,	// .MaxHealth
	200,	// .MaxArmor
	  1,	// .GreenAC
	  2,	// .BlueAC
	200,	// .MaxSoulsphere
	100,	// .SoulsphereHealth
	200,	// .MegasphereHealth
	100,	// .GodHealth
	200,	// .FAArmor
	  2,	// .FAAC
	200,	// .KFAArmor
	  2,	// .KFAAC
	"PLAY",	// Name of player sprite
	255,	// Rocket explosion style, 255=use cvar
	FRACUNIT*2/3,		// Rocket explosion alpha
	false,	// .NoAutofreeze
	40,		// BFG cells per shot
};

// Doom identified pickup items by their sprites. ZDoom prefers to use their
// class type to identify them instead. To support the traditional Doom
// behavior, for every thing touched by dehacked that has the MF_PICKUP flag,
// a new subclass of ADehackedPickup will be created with properties copied
// from the original actor's defaults. The original actor is then changed to
// spawn the new class.

IMPLEMENT_POINTY_CLASS (ADehackedPickup)
 DECLARE_POINTER (RealPickup)
END_POINTERS

TArray<PClass *> TouchedActors;
// [Doruk-Aksoy] The pickup message each patch gave a thing, which may name the engine item it was re-skinned as.
static TMap<const PClass *, FString> DehGivenPickupMessages;

char *UnchangedSpriteNames;
int NumUnchangedSprites;

// Sprite<->Class map for ADehackedPickup::DetermineType
static struct DehSpriteMap
{
	char Sprite[5];
	const char *ClassName;
}
DehSpriteMappings[] =
{
	{ "AMMO", "ClipBox" },
	{ "ARM1", "GreenArmor" },
	{ "ARM2", "BlueArmor" },
	{ "BFUG", "BFG9000" },
	{ "BKEY", "BlueCard" },
	{ "BON1", "HealthBonus" },
	{ "BON2", "ArmorBonus" },
	{ "BPAK", "Backpack" },
	{ "BROK", "RocketBox" },
	{ "BSKU", "BlueSkull" },
	{ "CELL", "Cell" },
	{ "CELP", "CellPack" },
	{ "CLIP", "Clip" },
	{ "CSAW", "Chainsaw" },
	{ "LAUN", "RocketLauncher" },
	{ "MEDI", "Medikit" },
	{ "MEGA", "Megasphere" },
	{ "MGUN", "Chaingun" },
	{ "PINS", "BlurSphere" },
	{ "PINV", "InvulnerabilitySphere" },
	{ "PLAS", "PlasmaRifle" },
	{ "PMAP", "Allmap" },
	{ "PSTR", "Berserk" },
	{ "PVIS", "Infrared" },
	{ "RKEY", "RedCard" },
	{ "ROCK", "RocketAmmo" },
	{ "RSKU", "RedSkull" },
	{ "SBOX", "ShellBox" },
	{ "SGN2", "SuperShotgun" },
	{ "SHEL", "Shell" },
	{ "SHOT", "Shotgun" },
	{ "SOUL", "Soulsphere" },
	{ "STIM", "Stimpack" },
	{ "SUIT", "RadSuit" },
	{ "YKEY", "YellowCard" },
	{ "YSKU", "YellowSkull" }
};

#define LINESIZE 2048

#define CHECKKEY(a,b)		if (!stricmp (Line1, (a))) (b) = atoi(Line2);

static char *PatchFile, *PatchPt, *PatchName;
static int PatchSize;
static char *Line1, *Line2;
static int	 dversion, pversion;
static bool  including, includenotext;

static const char *unknown_str = "Unknown key %s encountered in %s %d.\n";

static FStringTable *EnglishStrings;

// This is an offset to be used for computing the text stuff.
// Straight from the DeHackEd source which was
// Written by Greg Lewis, gregl@umich.edu.
static int toff[] = {129044, 129044, 129044, 129284, 129380};

struct Key {
	const char *name;
	ptrdiff_t offset;
};

static int PatchThing (int);
static int PatchSound (int);
static int PatchFrame (int);
static int PatchSprite (int);
static int PatchAmmo (int);
static int PatchWeapon (int);
static int PatchPointer (int);
static int PatchCheats (int);
static int PatchMisc (int);
static int PatchText (int);
static int PatchStrings (int);
static int PatchPars (int);
static int PatchCodePtrs (int);
static int PatchMusic (int);
static int PatchSpriteNames (int);	// [rc4l] DSDHacked
static int PatchSoundNames (int);	// [rc4l] DSDHacked
static int DoInclude (int);
static bool DoDehPatch();

static const struct {
	const char *name;
	int (*func)(int);
} Modes[] = {
	// These appear in .deh and .bex files
	{ "Thing",		PatchThing },
	{ "Sound",		PatchSound },
	{ "Frame",		PatchFrame },
	{ "Sprite",		PatchSprite },
	{ "Ammo",		PatchAmmo },
	{ "Weapon",		PatchWeapon },
	{ "Pointer",	PatchPointer },
	{ "Cheat",		PatchCheats },
	{ "Misc",		PatchMisc },
	{ "Text",		PatchText },
	// These appear in .bex files
	{ "include",	DoInclude },
	{ "[STRINGS]",	PatchStrings },
	{ "[PARS]",		PatchPars },
	{ "[CODEPTR]",	PatchCodePtrs },
	{ "[MUSIC]",	PatchMusic },
	// [rc4l] These appear in DSDHacked patches.
	{ "[SPRITES]",	PatchSpriteNames },
	{ "[SOUNDS]",	PatchSoundNames },
	{ NULL, NULL },
};

static int HandleMode (const char *mode, int num);
static bool HandleKey (const struct Key *keys, void *structure, const char *key, int value);
static bool ReadChars (char **stuff, int size);
static char *igets (void);
static int GetLine (void);

static void PushTouchedActor(PClass *cls)
{
	for(unsigned i = 0; i < TouchedActors.Size(); i++)
	{
		if (TouchedActors[i] == cls) return;
	}
	TouchedActors.Push(cls);
}


static int HandleMode (const char *mode, int num)
{
	int i = 0;
	while (Modes[i].name && stricmp (Modes[i].name, mode))
		i++;

	if (Modes[i].name)
		return Modes[i].func (num);

	// Handle unknown or unimplemented data
	Printf ("Unknown chunk %s encountered. Skipping.\n", mode);
	do
		i = GetLine ();
	while (i == 1);

	return i;
}

static bool HandleKey (const struct Key *keys, void *structure, const char *key, int value)
{
	while (keys->name && stricmp (keys->name, key))
		keys++;

	if (keys->name) {
		*((int *)(((BYTE *)structure) + keys->offset)) = value;
		return false;
	}

	return true;
}

static int FindSprite (const char *sprname)
{
	int i;
	DWORD nameint = *((DWORD *)sprname);

	for (i = 0; i < NumUnchangedSprites; ++i)
	{
		if (*((DWORD *)&UnchangedSpriteNames[i*4]) == nameint)
		{
			return i;
		}
	}
	return -1;
}

// [Doruk-Aksoy] uzdoom@3d6664c28: mustexist finds a DSDHacked frame only if a patch made it, where a blank one would be made.
static FState *FindState (int statenum, bool mustexist = false)
{
	int stateacc;
	unsigned i;

	if (statenum == 0)
		return NULL;

	for (i = 0, stateacc = 1; i < StateMap.Size(); i++)
	{
		if (stateacc <= statenum && stateacc + StateMap[i].StateSpan > statenum)
		{
			if (StateMap[i].State != NULL)
			{
				if (StateMap[i].OwnerIsPickup)
				{
					PushTouchedActor(const_cast<PClass *>(StateMap[i].Owner));
				}
				return StateMap[i].State + statenum - stateacc;
			}
			else return NULL;
		}
		stateacc += StateMap[i].StateSpan;
	}

	// [rc4l] DSDHacked: for any frame number beyond the static pools, lazily allocate a permanent,
	// individually-allocated state (Tics -1, loops to itself, TNT1 sprite) so pointers stay valid.
	if (DsdHackedEnabled && statenum > 0)
	{
		FState **cached = DsdStates.CheckKey(statenum);
		if (cached != NULL)
			return *cached;
		if (mustexist)
			return NULL;

		FState *state = new FState;
		memset(state, 0, sizeof(FState));
		state->Tics = -1;
		state->NextState = state;
		state->sprite = GetSpriteIndex("TNT1");
		DsdStates.Insert(statenum, state);
		return state;
	}
	return NULL;
}

int FindStyle (const char *namestr)
{
	for(unsigned i = 0; i < StyleNames.Size(); i++)
	{
		if (!stricmp(StyleNames[i].Name, namestr)) return StyleNames[i].Num;
	}
	DPrintf("Unknown render style %s\n", namestr);
	return -1;
}

static bool ReadChars (char **stuff, int size)
{
	char *str = *stuff;

	if (!size) {
		*str = 0;
		return true;
	}

	do {
		// Ignore carriage returns
		if (*PatchPt != '\r')
			*str++ = *PatchPt;
		else
			size++;

		PatchPt++;
	} while (--size && *PatchPt != 0);

	*str = 0;
	return true;
}

static void ReplaceSpecialChars (char *str)
{
	char *p = str, c;
	int i;

	while ( (c = *p++) ) {
		if (c != '\\') {
			*str++ = c;
		} else {
			switch (*p) {
				case 'n':
				case 'N':
					*str++ = '\n';
					break;
				case 't':
				case 'T':
					*str++ = '\t';
					break;
				case 'r':
				case 'R':
					*str++ = '\r';
					break;
				case 'x':
				case 'X':
					c = 0;
					p++;
					for (i = 0; i < 2; i++) {
						c <<= 4;
						if (*p >= '0' && *p <= '9')
							c += *p-'0';
						else if (*p >= 'a' && *p <= 'f')
							c += 10 + *p-'a';
						else if (*p >= 'A' && *p <= 'F')
							c += 10 + *p-'A';
						else
							break;
						p++;
					}
					*str++ = c;
					break;
				case '0':
				case '1':
				case '2':
				case '3':
				case '4':
				case '5':
				case '6':
				case '7':
					c = 0;
					for (i = 0; i < 3; i++) {
						c <<= 3;
						if (*p >= '0' && *p <= '7')
							c += *p-'0';
						else
							break;
						p++;
					}
					*str++ = c;
					break;
				default:
					*str++ = *p;
					break;
			}
			p++;
		}
	}
	*str = 0;
}

static char *skipwhite (char *str)
{
	if (str)
		while (*str && isspace(*str))
			str++;
	return str;
}

static void stripwhite (char *str)
{
	char *end = str + strlen(str) - 1;

	while (end >= str && isspace(*end))
		end--;

	end[1] = '\0';
}

static char *igets (void)
{
	char *line;

	if (*PatchPt == '\0' || PatchPt >= PatchFile + PatchSize )
		return NULL;

	line = PatchPt;

	while (*PatchPt != '\n' && *PatchPt != '\0')
		PatchPt++;

	if (*PatchPt == '\n')
		*PatchPt++ = 0;

	return line;
}

static int GetLine (void)
{
	char *line, *line2;

	do {
		while ( (line = igets ()) )
			if (line[0] != '#')		// Skip comment lines
				break;

		if (!line)
			return 0;

		Line1 = skipwhite (line);
	} while (Line1 && *Line1 == 0);	// Loop until we get a line with
									// more than just whitespace.
	line = strchr (Line1, '=');

	if (line) {					// We have an '=' in the input line
		line2 = line;
		while (--line2 >= Line1)
			if (*line2 > ' ')
				break;

		if (line2 < Line1)
			return 0;			// Nothing before '='

		*(line2 + 1) = 0;

		line++;
		while (*line && *line <= ' ')
			line++;

		if (*line == 0)
			return 0;			// Nothing after '='

		Line2 = line;

		return 1;
	} else {					// No '=' in input line
		line = Line1 + 1;
		while (*line > ' ')
			line++;				// Get beyond first word

		*line++ = 0;
		while (*line && *line <= ' ')
			line++;				// Skip white space

		//.bex files don't have this restriction
		//if (*line == 0)
		//	return 0;			// No second word

		Line2 = line;

		return 2;
	}
}

// This enum must be in sync with the Aliases array in DEHSUPP.
enum MBFCodePointers
{
	// Die and Detonate are not in this list because these codepointers have
	// no dehacked arguments and therefore do not need special handling.
	// [Doruk-Aksoy] NailBomb is a function of its own since uzdoom@3c961a2aa, so no A_Explode is taken for it.
	MBF_Mushroom,	// misc1 = vrange (arg +3), misc2 = hrange (arg+4)
	MBF_Spawn,		// misc1 = type (arg +0), misc2 = Z-pos (arg +2)
	MBF_Turn,		// misc1 = angle (in degrees) (arg +0 but factor in current actor angle too)
	MBF_Face,		// misc1 = angle (in degrees) (arg +0)
	MBF_Scratch,	// misc1 = damage, misc 2 = sound
	MBF_PlaySound,	// misc1 = sound, misc2 = attenuation none (true) or normal (false)
	MBF_RandomJump,	// misc1 = state, misc2 = probability
	MBF_LineEffect,	// misc1 = Boom linedef type, misc2 = sector tag
};

int PrepareStateParameters(FState * state, int numparams, const PClass *cls);// Should probably be in a .h file.

static const PClass *LookupThingType(int value, bool mustexist = false);

// [Doruk-Aksoy] UZDoom's DehFindSound: a 0-based DeHackEd sound index's table sound, else in a DSDHacked patch its placeholder, which a [SOUNDS] line may name before or after.
static FSoundID DehFindSound(int index, bool mustexist = false)
{
	const int mapped = (index >= 0 && (unsigned)index < SoundMap.Size()) ? int(SoundMap[index]) : 0;
	switch (zx::mbf21::ComputeDehSoundSlot(index, SoundMap.Size(), mapped, DsdHackedEnabled, mustexist))
	{
	case zx::mbf21::kDehSoundMapped:
		return SoundMap[index];
	case zx::mbf21::kDehSoundTentative:
	{
		const unsigned before = S_sfx.Size();
		const int id = S_FindSoundTentative(zx::mbf21::ComputeDehTentativeSoundName(index).c_str());
		// [Doruk-Aksoy] A new sound changes the table's size, by which the name hash is keyed.
		if (S_sfx.Size() != before)
			S_HashSounds();
		return FSoundID(id);
	}
	default:
		return FSoundID(0);
	}
}

FSoundID DEH_SoundForNumber(int number)
{
	// [Doruk-Aksoy] DEHSUPP's names, read once on their own, since SoundMap is freed with the patches' tables and a game may load none.
	static TArray<FString> names;
	static bool read = false;
	if (number <= 0) return FSoundID(0);
	if (!read)
	{
		read = true;
		ReadDehSuppBlock("SoundMap", names);
	}
	const unsigned int index = unsigned(number - 1);
	if (index < names.Size()) return FSoundID(S_FindSound(names[index]));
	return FSoundID(S_FindSound(zx::mbf21::ComputeDehTentativeSoundName(number - 1).c_str()));
}

// [Doruk-Aksoy] A class named by a DEHSUPP list at number, looked up on each call since a restart frees the classes the names stand for.
static const PClass *DehSuppClass(const char *block, TArray<FString> &names, bool &read, int number)
{
	if (!read)
	{
		read = true;
		ReadDehSuppBlock(block, names);
	}
	return number >= 0 && unsigned(number) < names.Size() ? PClass::FindClass(names[number]) : NULL;
}

const PClass *DEH_WeaponForNumber(int number)
{
	static TArray<FString> names;
	static bool read = false;
	return DehSuppClass("WeaponNames", names, read, number);
}

const PClass *DEH_AmmoForNumber(int number)
{
	static TArray<FString> names;
	static bool read = false;
	return DehSuppClass("AmmoNames", names, read, number);
}

// Hacks the parameter list for the given state so as to convert MBF-args (misc1 and misc2) into real args.
void SetDehParams(FState * state, int codepointer)
{
	int value1 = state->GetMisc1();
	int value2 = state->GetMisc2();
	// [Doruk-Aksoy] uzdoom@3acc5a272: misc fields of 0 are values too, so a 0/0 A_Mushroom is still classic and a 0/0 A_PlaySound silent.

	// Fakey fake script position thingamajig. Because NULL cannot be used instead.
	// Even if the lump was parsed by an FScanner, there would hardly be a way to
	// identify which line is troublesome.
	FScriptPosition * pos = new FScriptPosition(FString("DEHACKED"), 0);
	
	// Let's identify the codepointer we're dealing with.
	PSymbolActionFunction * sym; PSymbol * s;	
	s = RUNTIME_CLASS(AInventory)->Symbols.FindSymbol(FName(MBFCodePointers[codepointer].name), true);
	if (!s || s->SymbolType != SYM_ActionFunction) return;
	sym = static_cast<PSymbolActionFunction*>(s);


	// Bleargh! This will all have to be redone once scripting works

	// Not sure exactly why the index for a state is greater by one point than the index for a symbol.
	DPrintf("SetDehParams: Paramindex is %d, default is %d.\n", 
		state->ParameterIndex-1, sym->defaultparameterindex);
	if (state->ParameterIndex-1 == sym->defaultparameterindex)
	{
		int a = PrepareStateParameters(state, MBFCodePointers[codepointer].params+1, 
			FState::StaticFindStateOwner(state)) -1;
		int b = sym->defaultparameterindex;
		//		StateParams.Copy(a, b, MBFParams[codepointer]);
		// Meh, function doesn't work. For some reason it resets the paramindex to the default value.
		// For instance, a dehacked Commander Keen calling A_Explode would result in a crash as
		// ACTION_PARAM_INT(damage, 0) would properly evaluate at paramindex 1377, but then 
		// ACTION_PARAM_INT(distance, 1) would improperly evaluate at paramindex 148! Now I'm not sure
		// whether it's a genuine problem or working as intended and merely not appropriate for the
		// task at hand here. So rather than modify it, I use a simple for loop of Set()s and Get()s,
		// with a small modification to Set() that I know will have no repercussion anywhere else.
		for (int i = 0; i<MBFCodePointers[codepointer].params; i++)
		{
			StateParams.Set(a+i, StateParams.Get(b+i), true);
		}
		DPrintf("New paramindex is %d.\n", state->ParameterIndex-1);
	}
	int ParamIndex = state->ParameterIndex - 1;

	switch (codepointer)
	{
	case MBF_Mushroom:
		StateParams.Set(ParamIndex+2, new FxConstant(1, *pos)); // Flag
		// NOTE: Do not convert to float here because it will lose precision. It must be double.
		StateParams.Set(ParamIndex+3, new FxConstant(value1 ? value1/65536. : 4.0, *pos)); // vrange
		StateParams.Set(ParamIndex+4, new FxConstant(value2 ? value2/65536. : 0.5, *pos)); // hrange
		break;
	case MBF_Spawn:
	{
		// [Doruk-Aksoy] MBF's own A_Spawn spawns nothing for misc1 0, where UZDoom stops the load, and a type no patch defines still stops it as in UZDoom.
		const PClass *spawntype = NULL;
		if (value1 != 0)
		{
			// [Doruk-Aksoy] uzdoom@24d57b58c: looked up in range and among DSDHacked's things, where InfoNames[value1-1] read out of bounds.
			spawntype = LookupThingType(value1, true);
			if (spawntype == NULL)
			{
				I_Error("No class found for dehackednum %d!\n", value1+1);
				return;
			}
		}
		StateParams.Set(ParamIndex+0, new FxConstant(spawntype, *pos));	// type
		StateParams.Set(ParamIndex+2, new FxConstant(value2, *pos));				// height
		StateParams.Set(ParamIndex+3, new FxConstant(false, *pos));				// [Doruk-Aksoy] useammo, as UZDoom passes, so a weapon frame spends none
		break;
	}
	case MBF_Turn:
		// Intentional fall through. I tried something more complicated by creating an
		// FxExpression that corresponded to "variable angle + angle" so as to use A_SetAngle
		// as well, but it became an overcomplicated mess that didn't even work as I had to
		// create a compile context as well and couldn't get it right.
	case MBF_Face:
		StateParams.Set(ParamIndex+0, new FxConstant(value1, *pos)); // angle
		break;
	case MBF_Scratch:	// misc1 = damage, misc 2 = sound
		StateParams.Set(ParamIndex+0, new FxConstant(value1, *pos));							// damage
		if (value2) StateParams.Set(ParamIndex+1, new FxConstant(DehFindSound(value2 - 1, true), *pos));	// hit sound
		break;
	case MBF_PlaySound:
		StateParams.Set(ParamIndex+0, new FxConstant(DehFindSound(value1 - 1), *pos));				// soundid
		StateParams.Set(ParamIndex+1, new FxConstant(CHAN_BODY, *pos));							// channel
		StateParams.Set(ParamIndex+2, new FxConstant(1.0, *pos));								// volume
		StateParams.Set(ParamIndex+3, new FxConstant(false, *pos));								// looping
		StateParams.Set(ParamIndex+4, new FxConstant((value2 ? ATTN_NONE : ATTN_NORM), *pos));	// attenuation
		break;
	case MBF_RandomJump:
		StateParams.Set(ParamIndex+0, new FxConstant(2, *pos));					// count
		StateParams.Set(ParamIndex+1, new FxConstant(value2, *pos));			// maxchance
		StateParams.Set(ParamIndex+2, new FxConstant(FindState(value1, true), *pos));	// jumpto, [Doruk-Aksoy] a frame no patch made is no jump, as UZDoom
		break;
	case MBF_LineEffect:
		// This is the second MBF codepointer that couldn't be translated easily.
		// Calling P_TranslateLineDef() here was a simple matter, as was adding an
		// extra parameter to A_CallSpecial so as to replicate the LINEDONE stuff,
		// but unfortunately DEHACKED lumps are processed before the map translation
		// arrays are initialized so this didn't work.
		StateParams.Set(ParamIndex+0, new FxConstant(value1, *pos));	// special
		StateParams.Set(ParamIndex+1, new FxConstant(value2, *pos));	// tag
		break;
	default:
		// This simply should not happen.
		Printf("Unmanaged dehacked codepointer alias num %i\n", codepointer);
	}
}

// [rc4l] Shared translation of MBF21 thing flags to native flags/properties. Used when parsing the
// "MBF21 Bits" field and, later, by the A_AddFlags/A_RemoveFlags/A_JumpIfFlagsSet codepointers.
// Most MBF21 bits map onto existing flags2/3/4 words or a property (gravity / target range / melee
// threshold); the nine that have no ZDoom equivalent live in flags8 (MF8_*). Mapping follows
// Zandronum lz/mbf21 and the MBF21 spec v1.4.
// [rc4l] uzdoom@ca012bc9b typed the actor flag words, so this takes the flagset and its enum
// rather than a pair of DWORDs.
// [rc4l] WeaponFlags is still a plain integer word, so the original form stays for it.
static inline void Deh21SetFlag (DWORD &flagword, DWORD flag, bool set)
{
	if (set) flagword |= flag;
	else flagword &= ~flag;
}

template<typename T, typename TT>
static inline void Deh21SetFlag (TFlags<T, TT> &flagword, T flag, bool set)
{
	if (set) flagword |= flag;
	else flagword &= ~flag;
}

// [rc4l] a caller may pass two bits or'd together, which yields the flagset type rather than the
// enum, so it needs its own overload.
template<typename T, typename TT>
static inline void Deh21SetFlag (TFlags<T, TT> &flagword, TFlags<T, TT> flag, bool set)
{
	if (set) flagword |= flag;
	else flagword &= ~flag;
}

void DEH_ChangeMBF21Flags (AActor *actor, DWORD bits, bool set)
{
	using namespace zx::mbf21;	// DEH21F_* bit constants
	if (bits & DEH21F_LOGRAV)			actor->gravity = set ? FRACUNIT/8 : FRACUNIT;
	if (bits & DEH21F_SHORTMRANGE)		actor->SetExt(&ZxActorExt::maxtargetrange, set ? 896*FRACUNIT : fixed_t(0));
	if (bits & DEH21F_DMGIGNORED)		Deh21SetFlag(actor->flags3, MF3_NOTARGET, set);
	if (bits & DEH21F_NORADIUSDMG)		Deh21SetFlag(actor->flags3, MF3_NORADIUSDMG, set);
	if (bits & DEH21F_FORCERADIUSDMG)	Deh21SetFlag(actor->flags4, MF4_FORCERADIUSDMG, set);
	// [Doruk-Aksoy] uzdoom@e2e8ec8b3: a higher missile chance is MinMissileChance 160 (200 cleared), not a distance flag.
	if (bits & DEH21F_HIGHERMPROB)		actor->MinMissileChance = set ? 160 : 200;
	if (bits & DEH21F_RANGEHALF)		Deh21SetFlag(actor->flags4, MF4_MISSILEMORE, set);
	if (bits & DEH21F_NOTHRESHOLD)		Deh21SetFlag(actor->flags4, MF4_QUICKTORETALIATE, set);
	if (bits & DEH21F_LONGMELEE)		actor->SetExt(&ZxActorExt::meleethreshold, set ? 196*FRACUNIT : fixed_t(0));
	if (bits & DEH21F_BOSS)
	{
		// [Doruk-Aksoy] uzdoom@0980b5388: BOSS brings splash immunity with it and takes it away again, as UZDoom's SetBoss/ClearBoss.
		Deh21SetFlag(actor->flags2, MF2_BOSS, set);
		Deh21SetFlag(actor->flags3, MF3_NORADIUSDMG, set);
	}
	if (bits & DEH21F_MAP07BOSS1)		Deh21SetFlag(actor->flags8, MF8_MAP07BOSS1, set);
	if (bits & DEH21F_MAP07BOSS2)		Deh21SetFlag(actor->flags8, MF8_MAP07BOSS2, set);
	if (bits & DEH21F_E1M8BOSS)			Deh21SetFlag(actor->flags8, MF8_E1M8BOSS, set);
	if (bits & DEH21F_E2M8BOSS)			Deh21SetFlag(actor->flags8, MF8_E2M8BOSS, set);
	if (bits & DEH21F_E3M8BOSS)			Deh21SetFlag(actor->flags8, MF8_E3M8BOSS, set);
	if (bits & DEH21F_E4M6BOSS)			Deh21SetFlag(actor->flags8, MF8_E4M6BOSS, set);
	if (bits & DEH21F_E4M8BOSS)			Deh21SetFlag(actor->flags8, MF8_E4M8BOSS, set);
	if (bits & DEH21F_RIP)				Deh21SetFlag(actor->flags2, MF2_RIP, set);
	// [Doruk-Aksoy] The death sound's full volume is MF3_FULLVOLDEATH, as UZDoom's FULLVOLSOUNDS sets it.
	if (bits & DEH21F_FULLVOLSOUNDS)	{ Deh21SetFlag(actor->flags8, MF8_FULLVOLSEE, set); Deh21SetFlag(actor->flags3, MF3_FULLVOLDEATH, set); }
}

bool DEH_CheckMBF21Flags (AActor *actor, DWORD bits)
{
	using namespace zx::mbf21;	// DEH21F_* bit constants
	if ((bits & DEH21F_LOGRAV) && actor->gravity != FRACUNIT/8) return false;
	if ((bits & DEH21F_SHORTMRANGE) && actor->Ext().maxtargetrange != 896*FRACUNIT) return false;
	if ((bits & DEH21F_DMGIGNORED) && !(actor->flags3 & MF3_NOTARGET)) return false;
	if ((bits & DEH21F_NORADIUSDMG) && !(actor->flags3 & MF3_NORADIUSDMG)) return false;
	if ((bits & DEH21F_FORCERADIUSDMG) && !(actor->flags4 & MF4_FORCERADIUSDMG)) return false;
	if ((bits & DEH21F_HIGHERMPROB) && actor->MinMissileChance > 160) return false;
	if ((bits & DEH21F_RANGEHALF) && !(actor->flags4 & MF4_MISSILEMORE)) return false;
	if ((bits & DEH21F_NOTHRESHOLD) && !(actor->flags4 & MF4_QUICKTORETALIATE)) return false;
	if ((bits & DEH21F_LONGMELEE) && actor->Ext().meleethreshold != 196*FRACUNIT) return false;
	if ((bits & DEH21F_BOSS) && !(actor->flags2 & MF2_BOSS)) return false;
	if ((bits & DEH21F_MAP07BOSS1) && !(actor->flags8 & MF8_MAP07BOSS1)) return false;
	if ((bits & DEH21F_MAP07BOSS2) && !(actor->flags8 & MF8_MAP07BOSS2)) return false;
	if ((bits & DEH21F_E1M8BOSS) && !(actor->flags8 & MF8_E1M8BOSS)) return false;
	if ((bits & DEH21F_E2M8BOSS) && !(actor->flags8 & MF8_E2M8BOSS)) return false;
	if ((bits & DEH21F_E3M8BOSS) && !(actor->flags8 & MF8_E3M8BOSS)) return false;
	if ((bits & DEH21F_E4M6BOSS) && !(actor->flags8 & MF8_E4M6BOSS)) return false;
	if ((bits & DEH21F_E4M8BOSS) && !(actor->flags8 & MF8_E4M8BOSS)) return false;
	if ((bits & DEH21F_RIP) && !(actor->flags2 & MF2_RIP)) return false;
	if ((bits & DEH21F_FULLVOLSOUNDS) && !(actor->flags8 & MF8_FULLVOLSEE)) return false;
	return true;
}

// ==========================================================================
// [rc4l] MBF21 codepointer support. A DeHackEd frame can point at one of the MBF21 codepointers and
// supply up to eight "Args" fields. We record the raw args per state, remap the pointer to a native
// DECORATE action (a purpose-built one, or an existing generic function it aliases), and once the
// whole patch is parsed convert the args into that function's DECORATE parameters. Machinery ported
// from Zandronum lz/mbf21; arg mappings copied verbatim so they match the MBF21 spec's arg order.
// ==========================================================================

static const PClass *FindOrCreateDsdActor(int thingnum)
{
	if (!DsdHackedEnabled)
		return NULL;

	PClass **cached = DsdActors.CheckKey(thingnum);
	if (cached != NULL)
		return *cached;

	FString name;
	// [rc4l] Named like the static pool, whose last class is Deh_Actor_499, so DECORATE can replace them.
	name.Format("Deh_Actor_%d", zx::mbf21::ComputeDehActorClassNumber(thingnum));
	// [Doruk-Aksoy] uzdoom@387d74dfb: a class already of that name (a PWAD's DECORATE) takes the patch, where a second would split the name.
	PClass *cls = const_cast<PClass *>(PClass::FindActor(name.GetChars()));
	if (cls == NULL)
		cls = RUNTIME_CLASS(AActor)->CreateDerivedClass(name, sizeof(AActor));

	// [Doruk-Aksoy] UZDoom's FindInfoName: a new thing keeps AActor's own defaults (health 1000, radius 20, height 16, mass 100, reactiontime 8), where dsda zeroes them.
	AActor *def = GetDefaultByType (cls);
	def->flags8 |= MF8_RETARGETAFTERSLAM;	// [Doruk-Aksoy] uzdoom@24d57b58c: not a ZDoom default, but a DeHackEd one.
	cls->ActorInfo->DehackedThing = true;

	DsdActors.Insert(thingnum, cls);
	return cls;
}

// Maps a DeHackEd thing number to its class (1-based, like the rest of PatchThing). Numbers past the
// static InfoNames pool fall back to a lazily-created DSDHacked class (or NULL if DSDHacked is off).
// [Doruk-Aksoy] uzdoom@24d57b58c: mustexist finds a DSDHacked thing only if a patch made it, as FindInfoName's codepointer lookups do.
static const PClass *LookupThingType(int value, bool mustexist)
{
	if (value <= 0)
		return NULL;
	if (value <= (int)InfoNames.Size())
		return InfoNames[value - 1];
	if (mustexist)
	{
		PClass **cached = DsdActors.CheckKey(value);
		return cached != NULL ? *cached : NULL;
	}
	return FindOrCreateDsdActor(value);
}

// Per-state MBF21 "Args1".."Args8" storage, filled by PatchFrame and consumed by SetMBF21Params.
struct MBF21FrameArgs
{
	int  value[8];
	BYTE argsused;	// bitmask of the args the patch actually set
};
static TMap<FState *, MBF21FrameArgs> MBF21StateArgs;

// How one MBF21 Arg becomes a DECORATE parameter.
enum EMBF21ArgType
{
	M21ARG_INT,		// plain integer
	M21ARG_FIXED,	// 16.16 fixed point -> float (double) parameter
	M21ARG_STATE,	// dehacked state index -> state parameter
	M21ARG_SOUND,	// dehacked sound index -> sound parameter
	M21ARG_CLASS,	// dehacked thing number -> class parameter
	M21ARG_ATTN,	// sound attenuation: 0 = normal, nonzero = full volume
};
struct MBF21ArgMapping { BYTE type; BYTE param; int defvalue; };
struct MBF21ConstParam { SBYTE param; int value; };
struct MBF21CodePointerInfo
{
	const char *name;		// name the DEHACKED patch uses (after the "A_" prefix is prepended)
	const char *function;	// native DECORATE function that implements it
	BYTE numargs;			// how many Args fields the pointer reads
	BYTE numparams;			// total parameter count of the native function
	MBF21ArgMapping args[8];
	MBF21ConstParam consts[2];	// constant params needed when aliasing to a generic function
};
struct MBF21ParamState { FState *state; int pointer; };
static TArray<MBF21ParamState> MBF21ParamStates;

#define M21_NOARG		{ 0, 0, 0 }
#define M21_NOCONST		{ -1, 0 }

// The MBF21 codepointers we support, with the exact arg->param mapping from the spec. Purpose-built
// functions map onto themselves; the rest alias to an existing generic function. (Tracer/heal/weapon
// codepointers are added as their functions are ported.)
static const MBF21CodePointerInfo MBF21CodePointers[] =
{
	{ "A_SpawnObject", "A_SpawnObject", 8, 8,
		{ { M21ARG_CLASS, 0, 0 }, { M21ARG_FIXED, 1, 0 }, { M21ARG_FIXED, 2, 0 }, { M21ARG_FIXED, 3, 0 },
		  { M21ARG_FIXED, 4, 0 }, { M21ARG_FIXED, 5, 0 }, { M21ARG_FIXED, 6, 0 }, { M21ARG_FIXED, 7, 0 } },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_MonsterProjectile", "A_MonsterProjectile", 5, 5,
		{ { M21ARG_CLASS, 0, 0 }, { M21ARG_FIXED, 1, 0 }, { M21ARG_FIXED, 2, 0 }, { M21ARG_FIXED, 3, 0 },
		  { M21ARG_FIXED, 4, 0 }, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_MonsterMeleeAttack", "A_MonsterMeleeAttack", 4, 4,
		{ { M21ARG_INT, 0, 3 }, { M21ARG_INT, 1, 8 }, { M21ARG_SOUND, 2, 0 }, { M21ARG_FIXED, 3, 0 },
		  M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_RadiusDamage", "A_RadiusDamage", 2, 2,	// [Doruk-Aksoy] uzdoom@3c961a2aa: its own function, where aliasing A_Explode queued it as a nail bomb
		{ { M21ARG_INT, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_JumpIfHealthBelow", "A_JumpIfHealthLower", 2, 3,	// [Doruk-Aksoy] with its ptr_selector
		{ { M21ARG_STATE, 1, 0 }, { M21ARG_INT, 0, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_JumpIfTargetInSight", "A_JumpIfTargetInSight", 2, 2,	// [Doruk-Aksoy] its own function, as UZDoom's
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_FIXED, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_JumpIfTargetCloser", "A_JumpIfCloser", 2, 3,	// [Doruk-Aksoy] noz on: MBF21 measures across the ground (UZDoom's Distance2D)
		{ { M21ARG_STATE, 1, 0 }, { M21ARG_FIXED, 0, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ { 2, 1 }, M21_NOCONST } },
	{ "A_JumpIfFlagsSet", "A_JumpIfFlagsSet", 3, 3,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_INT, 1, 0 }, { M21ARG_INT, 2, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_AddFlags", "A_AddFlags", 2, 2,
		{ { M21ARG_INT, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_RemoveFlags", "A_RemoveFlags", 2, 2,
		{ { M21ARG_INT, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_WeaponSound", "A_PlaySound", 2, 7,
		{ { M21ARG_SOUND, 0, 0 }, { M21ARG_ATTN, 4, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ { 1, 1 /*CHAN_WEAPON*/ }, M21_NOCONST } },
	{ "A_MonsterBulletAttack", "A_MonsterBulletAttack", 5, 5,
		{ { M21ARG_FIXED, 0, 0 }, { M21ARG_FIXED, 1, 0 }, { M21ARG_INT, 2, 1 }, { M21ARG_INT, 3, 3 },
		  { M21ARG_INT, 4, 5 }, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	// [Doruk-Aksoy] UZDoom's A_NoiseAlert, which alerts to the caller's target alone, a player's included.
	{ "A_NoiseAlert", "A_NoiseAlert", 0, 0,
		{ M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_HealChase", "A_HealChase", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_SOUND, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_SeekTracer", "A_SeekTracer", 2, 2,
		{ { M21ARG_FIXED, 0, 0 }, { M21ARG_FIXED, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_FindTracer", "A_FindTracer", 2, 2,
		{ { M21ARG_FIXED, 0, 0 }, { M21ARG_INT, 1, 10 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_ClearTracer", "A_ClearTracer", 0, 0,
		{ M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_JumpIfTracerInSight", "A_JumpIfTracerInSight", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_FIXED, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_JumpIfTracerCloser", "A_JumpIfTracerCloser", 2, 3,	// [Doruk-Aksoy] noz on: MBF21 measures across the ground (UZDoom's Distance2D)
		{ { M21ARG_STATE, 1, 0 }, { M21ARG_FIXED, 0, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ { 2, 1 }, M21_NOCONST } },
	{ "A_WeaponProjectile", "A_WeaponProjectile", 5, 5,
		{ { M21ARG_CLASS, 0, 0 }, { M21ARG_FIXED, 1, 0 }, { M21ARG_FIXED, 2, 0 }, { M21ARG_FIXED, 3, 0 },
		  { M21ARG_FIXED, 4, 0 }, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_WeaponBulletAttack", "A_WeaponBulletAttack", 5, 5,
		{ { M21ARG_FIXED, 0, 0 }, { M21ARG_FIXED, 1, 0 }, { M21ARG_INT, 2, 1 }, { M21ARG_INT, 3, 5 },
		  { M21ARG_INT, 4, 3 }, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_WeaponMeleeAttack", "A_WeaponMeleeAttack", 5, 5,
		{ { M21ARG_INT, 0, 2 }, { M21ARG_INT, 1, 10 }, { M21ARG_FIXED, 2, 0x10000 }, { M21ARG_SOUND, 3, 0 },
		  { M21ARG_FIXED, 4, 0 }, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_WeaponAlert", "A_WeaponAlert", 0, 0,	// [Doruk-Aksoy] UZDoom's own function, where A_AlertMonsters alerted a non-player's target
		{ M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_WeaponJump", "A_WeaponJump", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_ConsumeAmmo", "A_ConsumeAmmo", 1, 1,
		{ { M21ARG_INT, 0, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_CheckAmmo", "A_CheckAmmo", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_RefireTo", "A_RefireTo", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
	{ "A_GunFlashTo", "A_GunFlashTo", 2, 2,
		{ { M21ARG_STATE, 0, 0 }, { M21ARG_INT, 1, 0 }, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG, M21_NOARG },
		{ M21_NOCONST, M21_NOCONST } },
};

// Converts a state's recorded MBF21 Args into DECORATE parameters for its (possibly aliased) native
// action. Runs from FinishDehPatch, after the whole patch is parsed. Mirrors SetDehParams.
static void SetMBF21Params(FState *state, int codepointer)
{
	const MBF21CodePointerInfo &cp = MBF21CodePointers[codepointer];
	MBF21FrameArgs *args = MBF21StateArgs.CheckKey(state);

	if (args != NULL)
	{
		for (int i = cp.numargs; i < 8; i++)
		{
			if (args->argsused & (1 << i))
				Printf("Warning: %s uses only %d args, but Args%d was set.\n", cp.name, cp.numargs, i + 1);
		}
	}
	if (cp.numparams == 0)
		return;

	FScriptPosition *pos = new FScriptPosition(FString("DEHACKED"), 0);

	PSymbol *s = RUNTIME_CLASS(AInventory)->Symbols.FindSymbol(FName(cp.function), true);
	if (s == NULL || s->SymbolType != SYM_ActionFunction) return;
	PSymbolActionFunction *sym = static_cast<PSymbolActionFunction *>(s);

	// Clone the default parameter list first; see SetDehParams for the rationale.
	if (state->ParameterIndex - 1 == sym->defaultparameterindex)
	{
		int a = PrepareStateParameters(state, cp.numparams, FState::StaticFindStateOwner(state));
		int b = sym->defaultparameterindex;
		for (int i = 0; i < cp.numparams; i++)
			StateParams.Set(a + i, StateParams.Get(b + i), true);
	}
	int ParamIndex = state->ParameterIndex - 1;

	for (int i = 0; i < cp.numargs; i++)
	{
		const MBF21ArgMapping &m = cp.args[i];
		bool provided = args != NULL && (args->argsused & (1 << i));
		int val = provided ? args->value[i] : m.defvalue;

		switch (m.type)
		{
		case M21ARG_INT:
			StateParams.Set(ParamIndex + m.param, new FxConstant(val, *pos));
			break;
		case M21ARG_FIXED:
			// Divide as double, not float, to keep the 16.16 precision.
			StateParams.Set(ParamIndex + m.param, new FxConstant(val / 65536., *pos));
			break;
		case M21ARG_ATTN:
			StateParams.Set(ParamIndex + m.param, new FxConstant(val ? 0. /*ATTN_NONE*/ : 1. /*ATTN_NORM*/, *pos));
			break;
		case M21ARG_STATE:
			// [Doruk-Aksoy] UZDoom's GetStateArg: frame 0 or none is S_NULL, which removes the actor or clears the layer (Actor's Null state, a tic later), but A_HealChase falls back to its Heal state.
			if (provided && val != 0)
				StateParams.Set(ParamIndex + m.param, new FxConstant(FindState(val), *pos));
			else if (stricmp(cp.name, "A_HealChase") != 0)
				StateParams.Set(ParamIndex + m.param, new FxConstant(RUNTIME_CLASS(AActor)->ActorInfo->FindState(NAME_Null), *pos));
			break;
		case M21ARG_SOUND:
		{
			// [Doruk-Aksoy] UZDoom's GetSoundArg: none, 0 or a bad index is no sound, never the DECORATE default (A_PlaySound's pistol for A_WeaponSound).
			const FSoundID snd = val != 0 ? DehFindSound(val - 1) : FSoundID(0);
			if (val != 0 && snd == 0)
				Printf("Bad sound index %d for %s\n", val, cp.name);
			StateParams.Set(ParamIndex + m.param, new FxConstant(snd, *pos));
			break;
		}
		case M21ARG_CLASS:
			if (provided && val != 0)
			{
				const PClass *argtype = LookupThingType(val, true);
				if (argtype != NULL)
					StateParams.Set(ParamIndex + m.param, new FxConstant(argtype, *pos));
				else
					Printf("Bad thing type %d for %s\n", val, cp.name);
			}
			break;
		}
	}
	for (int i = 0; i < 2; i++)
	{
		if (cp.consts[i].param >= 0)
			StateParams.Set(ParamIndex + cp.consts[i].param, new FxConstant(cp.consts[i].value, *pos));
	}
}

// Applies (or clears) a set of vanilla Doom thing-flag bits on an actor. Shared by the
// A_AddFlags/A_RemoveFlags/A_JumpIfFlagsSet codepointers (their first flag word is vanilla bits;
// the second is the MBF21 word handled by DEH_ChangeMBF21Flags). Ported from lz/mbf21.
// [Doruk-Aksoy] uzdoom@9082ef7d: Boom's two colour bits as a level of the standard translations, 0 for none or any other.
static int DehTranslationLevel (DWORD translation)
{
	for (int i = 0; i < 3; i++)
		if (translation == TRANSLATION (TRANSLATION_Standard, i))
			return i + 1;
	return 0;
}

void DEH_ChangeVanillaFlags (AActor *actor, DWORD bits, bool set)
{
	// Bits that map directly onto ZDoom's own flags word. Excludes the SLIDE/translation slots and
	// the MBF-specific bits, which are remapped below (as PatchThing does).
	const DWORD directmask = 0x03ffdfff;
	if (bits & directmask)
	{
		if (set) actor->flags |= ActorFlags::FromInt (bits & directmask);
		else actor->flags &= ActorFlags::FromInt (~(bits & directmask));
	}
	// [Doruk-Aksoy] uzdoom@9082ef7d: a DeHackEd bounce follows MISSILE, a missile bouncing classic and a grenade off walls too.
	if (bits & MF_MISSILE)
	{
		// [Doruk-Aksoy] uzdoom@04815f9db: MISSILE brings and takes away the flags a missile has implicitly.
		Deh21SetFlag (actor->flags2, MF2_NOTELEPORT | MF2_PCROSS | MF2_IMPACT, set);
		actor->BounceFlags = zx::mbf21::ComputeDehMissileBounce (actor->BounceFlags, set, BOUNCE_Classic, BOUNCE_Grenade, BOUNCE_DEH);
	}
	// [Doruk-Aksoy] uzdoom@9082ef7d: Boom's colour bits combine into the standard translation they name.
	for (int b = 0; b < 2; b++)
	{
		if (!(bits & (0x04000000u << b)))
			continue;
		const int level = zx::mbf21::ComputeDehTranslationLevel (DehTranslationLevel (actor->Translation), 1 << b, set);
		actor->Translation = level ? TRANSLATION (TRANSLATION_Standard, level - 1) : 0;
	}
	if (bits & MF_SHADOW)
	{
		// [Doruk-Aksoy] uzdoom@a9cba906: the SHADOW bit sets the render style too, and drops ZDoom's translucency.
		static const ERenderStyle styles[] = { STYLE_Normal, STYLE_Translucent, STYLE_OptFuzzy };
		actor->RenderStyle = styles[zx::decorateuzdoom::ComputeDehShadowStyle(set, FIXED2DBL(actor->alpha))];
		actor->renderflags &= ~RF_ZDOOMTRANS;
	}
	if (bits & 0x10000000)	// MBF TOUCHY
		Deh21SetFlag(actor->flags6, MF6_TOUCHY, set);
	if (bits & 0x20000000)	// MBF BOUNCES
	{
		// [Doruk-Aksoy] uzdoom@9082ef7d: what PatchThing's BOUNCES gives, a rocket's trail dropped, all taken away again on clearing.
		Deh21SetFlag (actor->flags6, MF6_VULNERABLE, set);
		Deh21SetFlag (actor->flags3, MF3_NOBLOCKMONST, set);
		Deh21SetFlag (actor->flags4, MF4_FORCERADIUSDMG | MF4_DONTHARMCLASS, set);
		if (set)
		{
			actor->effects &= ~FX_ROCKET;
			actor->BounceFlags = zx::mbf21::ComputeDehBounceFlags (!!(actor->flags & MF_MISSILE), BOUNCE_Classic, BOUNCE_Grenade, BOUNCE_DEH);
		}
		else actor->BounceFlags = BOUNCE_None;
	}
	if (bits & 0x40000000)	// MBF FRIEND
	{
		Deh21SetFlag(actor->flags, MF_FRIENDLY, set);
		Deh21SetFlag(actor->flags3, MF3_NOBLOCKMONST, set);
	}
	if (bits & 0x80000000)	// Boom TRANSLUCENT
	{
		actor->RenderStyle = set ? STYLE_Translucent : STYLE_Normal;
		actor->alpha = set ? TRANSLUC50 : OPAQUE;
		actor->renderflags &= ~RF_ZDOOMTRANS;	// [Doruk-Aksoy] uzdoom@9082ef7d
	}
}

bool DEH_CheckVanillaFlags (AActor *actor, DWORD bits)
{
	const DWORD directmask = 0x03ffdfff;
	if ((actor->flags & (bits & directmask)) != (bits & directmask)) return false;
	if ((bits & 0x10000000) && !(actor->flags6 & MF6_TOUCHY)) return false;
	// [Doruk-Aksoy] uzdoom@9082ef7d: BOUNCES is a DeHackEd bounce, the colour bits the standard translation's.
	if ((bits & 0x20000000) && !(actor->BounceFlags & BOUNCE_DEH)) return false;
	const int level = DehTranslationLevel (actor->Translation);
	if ((bits & 0x04000000) && !(level & 1)) return false;
	if ((bits & 0x08000000) && !(level & 2)) return false;
	if ((bits & 0x40000000) && !(actor->flags & MF_FRIENDLY)) return false;
	// [Doruk-Aksoy] uzdoom@9082ef7d: translucent by its alpha, a ZDOOMTRANS actor counting as opaque.
	if ((bits & 0x80000000) && !zx::decorateuzdoom::ComputeDehTranslucentSet((actor->renderflags & RF_ZDOOMTRANS) != 0, FIXED2DBL(actor->alpha))) return false;
	return true;
}

// [Doruk-Aksoy] A thing's group as UZDoom stores it, warning as UZDoom does of a negative infighting or splash group.
static int DehGroup (int val, bool projectile, const char *what)
{
	if (val < 0 && !projectile)
		Printf ("%s groups must be >= 0 (check your dehacked)\n", what);
	return zx::mbf21::ComputeDehGroupStored (val, projectile);
}

// [Doruk-Aksoy] Every other weapon class's pickup message and tag, which ComputeDehPickupTag picks from.
static std::vector<zx::mbf21::DehTagDonor> DEH_WeaponTagDonors (const PClass *patched)
{
	std::vector<zx::mbf21::DehTagDonor> donors;
	for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
	{
		const PClass *cls = PClass::m_Types[i];
		if (cls == patched || cls->ActorInfo == NULL || !cls->IsDescendantOf (RUNTIME_CLASS(AWeapon)))
			continue;
		const FString *tag = GetDefaultByType (cls)->Ext().Tag;
		const char *message = cls->Meta.GetMetaString (AIMETA_PickupMessage);
		if (tag != NULL && message != NULL)
			donors.push_back ({ message, tag->GetChars() });
	}
	return donors;
}

// [Doruk-Aksoy] What an inventory class is, which its stand-in must share.
static zx::mbf21::DehItemKind DEH_ItemKind (const PClass *cls)
{
	if (cls->IsDescendantOf (RUNTIME_CLASS(AWeapon)))
		return zx::mbf21::DEH_ITEM_WEAPON;
	if (cls->IsDescendantOf (RUNTIME_CLASS(AAmmo)))
		return zx::mbf21::DEH_ITEM_AMMO;
	if (cls->IsDescendantOf (RUNTIME_CLASS(AInventory)) && !cls->IsDescendantOf (RUNTIME_CLASS(ADehackedPickup)))
		return zx::mbf21::DEH_ITEM_OTHER;
	return zx::mbf21::DEH_ITEM_NONE;
}

// [Doruk-Aksoy] The engine item no thing number reaches whose pickup message the patch gave `type`, which replaces it; NULL when none, or either side is already a replacement.
static const PClass *DEH_StandIn (const PClass *type)
{
	const FString *given = DehGivenPickupMessages.CheckKey (type);
	if (given == NULL || type->ActorInfo->Replacement != NULL)
		return NULL;
	std::vector<zx::mbf21::DehStandIn> items;
	std::vector<const PClass *> classes;
	for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
	{
		const PClass *cls = PClass::m_Types[i];
		if (cls->ActorInfo == NULL || cls->IsDescendantOf (type) || InfoNames.Find (cls) < InfoNames.Size()
			|| TouchedActors.Find (const_cast<PClass *>(cls)) < TouchedActors.Size())
			continue;
		const char *message = cls->Meta.GetMetaString (AIMETA_PickupMessage);
		const zx::mbf21::DehItemKind kind = DEH_ItemKind (cls);
		if (message == NULL || kind == zx::mbf21::DEH_ITEM_NONE)
			continue;
		items.push_back ({ message, kind });
		classes.push_back (cls);
	}
	const int found = zx::mbf21::ComputeDehStandIn (items, DEH_ItemKind (type), given->GetChars());
	if (found < 0 || classes[found]->ActorInfo->Replacee != NULL)
		return NULL;
	return classes[found];
}

static int PatchThing (int thingy)
{
	enum
	{
		// Boom flags
		MF_TRANSLATION	= 0x0c000000,	// if 0x4 0x8 or 0xc, use a translation
		MF_TRANSSHIFT	= 26,			// table for player colormaps
		// A couple of Boom flags that don't exist in ZDoom
		MF_SLIDE		= 0x00002000,	// Player: keep info about sliding along walls.
		MF_TRANSLUCENT	= 0x80000000,	// Translucent sprite?
		// MBF flags: TOUCHY is remapped to flags6, FRIEND is turned into FRIENDLY,
		// and finally BOUNCES is replaced by bouncetypes with the BOUNCES_MBF bit.
		MF_TOUCHY		= 0x10000000,	// killough 11/98: dies when solids touch it
		MF_BOUNCES		= 0x20000000,	// killough 7/11/98: for beta BFG fireballs
		MF_FRIEND		= 0x40000000,	// killough 7/18/98: friendly monsters
	};

	int result;
	AActor *info;
	BYTE dummy[sizeof(AActor)];
	bool hadHeight = false;
	bool hadPhysHeight = false, hadProjHeight = false;	// [Doruk-Aksoy] uzdoom@80c36d406
	bool hadTranslucency = false;
	bool hadStyle = false;
	FStateDefinitions statedef;
	bool patchedStates = false;
	int oldflags;
	const PClass *type;
	SWORD *ednum, dummyed;
	// [Doruk-Aksoy] The class values its actors read (features/actor-layout), beside its defaults as info is.
	ZxClassFields dummyFields;
	ZxClassFields *fields = &dummyFields;

	type = NULL;
	info = (AActor *)&dummy;
	ednum = &dummyed;
	if (thingy <= 0)
	{
		Printf ("Thing %d out of range.\n", thingy);
	}
	else if (thingy > (int)InfoNames.Size())
	{
		// [rc4l] DSDHacked: things past the static DEHEXTRA/DEHSUPP pool are allocated on demand --
		// dsda-doom grows mobjinfo[] for ANY index (dsda/mobjinfo.c). Route the block to a lazily-
		// created class (with AActor's own defaults as UZDoom's, see FindOrCreateDsdActor) instead of
		// discarding it into a throwaway dummy, so e.g. "Thing 70000 { ... }" actually defines a thing.
		if (DsdHackedEnabled)
		{
			DPrintf ("Thing %d (DSDHacked)\n", thingy);
			type = FindOrCreateDsdActor (thingy);
			info = GetDefaultByType (type);
			fields = &type->ActorInfo->Fields;
			ednum = &type->ActorInfo->DoomEdNum;
		}
		else
		{
			Printf ("Thing %d out of range.\n", thingy);
		}
	}
	else
	{
		DPrintf ("Thing %d\n", thingy);
		type = InfoNames[thingy - 1];
		if (type == NULL)
		{
			info = (AActor *)&dummy;
			ednum = &dummyed;
			// An error for the name has already been printed while loading DEHSUPP.
			Printf ("Could not find thing %d\n", thingy);
		}
		else
		{
			info = GetDefaultByType (type);
			fields = &type->ActorInfo->Fields;
			ednum = &type->ActorInfo->DoomEdNum;
		}
	}

	oldflags = info->flags;

	while ((result = GetLine ()) == 1)
	{
		char *endptr;
		// [Doruk-Aksoy] uzdoom@26a377c00: signed 64-bit, so a negative value is the same on every platform (Windows' 32-bit strtoul wrapped it).
		int64_t val;
		const bool inRange = zx::mbf21::ComputeDehNumber (Line2, val, &endptr);
		size_t linelen = strlen (Line1);

		if (!inRange)
		{
			Printf ("Bad numeric constant %s for %s\n", Line2, Line1);
		}
		else if (linelen == 10 && stricmp (Line1, "Hit points") == 0)
		{
			info->health = val;
		}
		else if (linelen == 13 && stricmp (Line1, "Reaction time") == 0)
		{
			info->reactiontime = val;
		}
		else if (linelen == 11 && stricmp (Line1, "Pain chance") == 0)
		{
			info->PainChance = (SWORD)val;
		}
		else if (linelen == 12 && stricmp (Line1, "Translucency") == 0)
		{
			info->alpha = fixed_t(val);
			info->RenderStyle = STYLE_Translucent;
			info->renderflags &= ~RF_ZDOOMTRANS;	// [Doruk-Aksoy] uzdoom@01f88cfb: a patch's own translucency is never dropped
			hadTranslucency = true;
			hadStyle = true;
		}
		else if (linelen == 6 && stricmp (Line1, "Height") == 0)
		{
			// [Doruk-Aksoy] uzdoom@80c36d406: a "Physical height" or "Projectile pass height" the patch gave wins over this.
			if (!hadPhysHeight)
				info->height = fixed_t(val);
			if (!hadProjHeight)
				info->projectilepassheight = 0;	// needs to be disabled
			hadHeight = true;
		}
		else if (linelen == 14 && stricmp (Line1, "Missile damage") == 0)
		{
			info->Damage = val;
		}
		// [rc4l] MBF21 damage groups. (int)val recovers the signed value (projectile group -1 =
		// groupless). [Doruk-Aksoy] Stored as written, as UZDoom stores them; semantics in features/mbf21/computation.
		else if (linelen == 16 && stricmp (Line1, "Infighting group") == 0)
		{
			fields->InfightingGroup = DehGroup((int)val, false, "Infighting");
		}
		else if (linelen == 16 && stricmp (Line1, "Projectile group") == 0)
		{
			fields->ProjectileGroup = DehGroup((int)val, true, "Projectile");
		}
		else if (linelen == 12 && stricmp (Line1, "Splash group") == 0)
		{
			fields->SplashGroup = DehGroup((int)val, false, "Splash");
		}
		// [Doruk-Aksoy] uzdoom@8354c4a5c: Crispy Doom's missile and melee fields, 16.16 like the vanilla ones.
		else if (stricmp (Line1, "Melee threshold") == 0)
		{
			info->SetExt(&ZxActorExt::meleethreshold, fixed_t(val));
		}
		else if (stricmp (Line1, "Max target range") == 0)
		{
			info->SetExt(&ZxActorExt::maxtargetrange, fixed_t(val));
		}
		// [Doruk-Aksoy] A whole number as Crispy Doom reads it, where UZDoom's DEHToDouble turns 160 into 0 and the monster always fires.
		else if (stricmp (Line1, "Min missile chance") == 0)
		{
			info->MinMissileChance = (BYTE)clamp<int64_t>(val, 0, 255);
		}
		else if (stricmp (Line1, "Missile chance multiplier") == 0)
		{
			if (type != NULL)
				const_cast<PClass *>(type)->Meta.SetMetaFixed (AMETA_MissileChanceMult, fixed_t(val));
		}
		// [Doruk-Aksoy] uzdoom@80c36d406: GZDoom's own fields a cross-port patch may set.
		else if (stricmp (Line1, "Projectile pass height") == 0)
		{
			info->projectilepassheight = fixed_t(val);
			hadProjHeight = true;
		}
		else if (stricmp (Line1, "Physical height") == 0)
		{
			info->height = fixed_t(val);
			hadPhysHeight = true;
		}
		else if (stricmp (Line1, "Tag") == 0)
		{
			stripwhite (Line2);
			info->SetTag (Line2);
		}
		// [Doruk-Aksoy] ID24's pickup message, a LANGUAGE name; a weapon given another weapon's message takes its tag.
		else if (stricmp (Line1, "Pickup message") == 0)
		{
			stripwhite (Line2);
			if (type != NULL)
			{
				const std::string message = zx::mbf21::ComputeDehPickupMessage (Line2);
				const_cast<PClass *>(type)->Meta.SetMetaString (AIMETA_PickupMessage, message.c_str());
				DehGivenPickupMessages[type] = message.c_str();
				const std::string tag = type->IsDescendantOf (RUNTIME_CLASS(AWeapon))
					? zx::mbf21::ComputeDehPickupTag (DEH_WeaponTagDonors (type), message) : std::string();
				if (!tag.empty())
					info->SetTag (tag.c_str());
			}
		}
		else if (stricmp (Line1, "Obituary") == 0 || stricmp (Line1, "Melee obituary") == 0 || stricmp (Line1, "Self obituary") == 0)
		{
			stripwhite (Line2);
			if (type != NULL)
				const_cast<PClass *>(type)->Meta.SetMetaString (toupper (Line1[0]) == 'O' ? AMETA_Obituary : toupper (Line1[0]) == 'M' ? AMETA_HitObituary : AMETA_SelfObituary, Line2);
		}
		// [Doruk-Aksoy] uzdoom@49ae1482a: the respawn timing DECORATE's MinRespawnTics and RespawnDice set.
		else if (stricmp (Line1, "Min respawn tics") == 0)
		{
			if (type != NULL)
				const_cast<PClass *>(type)->Meta.SetMetaInt (AMETA_MinRespawnTics, (int)val);
		}
		else if (stricmp (Line1, "Respawn dice") == 0)
		{
			if (type != NULL)
				const_cast<PClass *>(type)->Meta.SetMetaInt (AMETA_RespawnDice, (int)clamp<int64_t>(val, 0, 255));
		}
		// [Doruk-Aksoy] uzdoom@dfd51ec6d: MBF21's "Blood color", one of nine, stored as DECORATE's BloodColor stores it.
		else if (linelen == 11 && stricmp (Line1, "Blood color") == 0)
		{
			if (type != NULL)
			{
				PalEntry pe = zx::mbf21::ComputeDehBloodColor ((long)val);
				if (pe.d != 0)
					pe.a = CreateBloodTranslation (pe);
				const_cast<PClass *>(type)->Meta.SetMetaInt (AMETA_BloodColor, pe);
			}
		}
		// [rc4l] DEHEXTRA "Dropped item": a thing number (0 = none) dropped on death, stored as the
		// class's drop-item chain like DECORATE's DropItem.
		else if (linelen == 12 && stricmp (Line1, "Dropped item") == 0)
		{
			if (type != NULL)
			{
				const PClass *dropitem = val >= 1 ? LookupThingType((int)val) : NULL;
				if (dropitem != NULL)
				{
					FDropItem *di = new FDropItem;
					di->Name = dropitem->TypeName;
					di->probability = 255;
					di->amount = -1;
					di->Next = NULL;
					const_cast<PClass *>(type)->Meta.SetMetaInt (ACMETA_DropItems, StoreDropItemChain (di));
				}
				// [Doruk-Aksoy] uzdoom@bdab9c2d9: 0 takes the class's drops away (a zombieman's clip).
				else if (val == 0)
				{
					const_cast<PClass *>(type)->Meta.SetMetaInt (ACMETA_DropItems, 0);
				}
			}
		}
		// [rc4l] MBF21 thing flags. A space-/comma-/plus-separated list of mnemonics (or raw bit
		// numbers) that REPLACES the actor's whole MBF21 flag set. Mnemonic->bit is the tested
		// helper; DEH_ChangeMBF21Flags maps the resulting bits onto native flags.
		else if (linelen == 10 && stricmp (Line1, "MBF21 Bits") == 0)
		{
			DWORD value = 0;
			char *strval;

			for (strval = Line2; (strval = strtok (strval, ",+| \t\f\r")); strval = NULL)
			{
				if (IsNum (strval))
				{
					value |= (DWORD)strtoul(strval, NULL, 10);
				}
				else
				{
					DWORD bit = zx::mbf21::ComputeMbf21ThingBitFromName(strval);
					if (bit != 0) value |= bit;
					else DPrintf("Unknown MBF21 bit mnemonic %s\n", strval);
				}
			}
			// The field replaces all MBF21 flags at once.
			// [Doruk-Aksoy] Cleared first and then set, as UZDoom's ClearBits2Stuff, so what a named bit implies (BOSS's NORADIUSDMG) survives the clearing.
			DEH_ChangeMBF21Flags(info, zx::mbf21::DEH21F_ALLFLAGS, false);
			DEH_ChangeMBF21Flags(info, value & zx::mbf21::DEH21F_ALLFLAGS, true);
		}
		// [Doruk-Aksoy] Any DECORATE flag by its name, added to what the other lines set, so a patch can keep a mod's debris off the net.
		else if (linelen == 8 && stricmp (Line1, "FUA Bits") == 0)
		{
			for (const zx::mbf21::DehFlagName &flag : zx::mbf21::ComputeDehFlagNames(Line2))
			{
				FFlagDef *fd = (type == NULL) ? NULL : flag.group.empty() ? FindFlag(type, flag.name.c_str(), NULL)
					: FindFlag(type, flag.group.c_str(), flag.name.c_str());
				if (type != NULL && flag.set && stricmp(flag.name.c_str(), "FUA_EFFECT") == 0)
					SetFuaEffect(info);
				else if (fd == NULL)
					Printf("Thing %d: \"%s\" is an unknown flag\n", thingy, flag.name.c_str());
				else if (fd->structoffset == -1)
					HandleDeprecatedFlags(info, type->ActorInfo, flag.set, fd->flagbit);
				else
					ModActorFlag(info, fd, flag.set);
			}
		}
		// [rc4l] MBF21 "Fast speed": the actor's speed while fast-monsters is on. Stored as a class
		// meta value, and given the same small-integer <<FRACBITS treatment the Speed field gets.
		else if (linelen == 10 && stricmp (Line1, "Fast speed") == 0)
		{
			fixed_t fspeed = fixed_t(val);
			if (abs(fspeed) < 256)
			{
				fspeed <<= FRACBITS;
			}
			if (type != NULL)
			{
				const_cast<PClass *>(type)->Meta.SetMetaFixed(AMETA_FastSpeed, fspeed);
			}
		}
		// [rc4l] MBF21 "Melee range": how far a melee attack reaches. The DeHackEd value uses the
		// vanilla MELEERANGE convention (includes the target radius); ZDoom's meleerange does not,
		// hence the -20*FRACUNIT the tested helper applies.
		else if (linelen == 11 && stricmp (Line1, "Melee range") == 0)
		{
			info->meleerange = fixed_t(zx::mbf21::ComputeMeleeRangeFixed((int64_t)val));
		}
		else if (linelen == 5)
		{
			if (stricmp (Line1, "Speed") == 0)
			{
				info->Speed = fixed_t(val);
			}
			else if (stricmp (Line1, "Width") == 0)
			{
				info->radius = fixed_t(val);
				info->projectilepassradius = 0;	// [MGOOOOOO] disable, matching the Height handling
			}
			else if (stricmp (Line1, "Alpha") == 0)
			{
				info->alpha = (fixed_t)(double(atof (Line2)) * double(FRACUNIT));
				hadTranslucency = true;
			}
			else if (stricmp (Line1, "Scale") == 0)
			{
				info->scaleY = info->scaleX = clamp<fixed_t> (FLOAT2FIXED(atof (Line2)), 1, 256*FRACUNIT);
			}
			else if (stricmp (Line1, "Decal") == 0)
			{
				stripwhite (Line2);
				const FDecalTemplate *decal = DecalLibrary.GetDecalByName (Line2);
				if (decal != NULL)
				{
					info->ExtW().DecalGenerator = const_cast <FDecalTemplate *>(decal);
				}
				else
				{
					Printf ("Thing %d: Unknown decal %s\n", thingy, Line2);
				}
			}
		}
		else if (linelen == 12 && stricmp (Line1, "Render Style") == 0)
		{
			stripwhite (Line2);
			int style = FindStyle (Line2);
			if (style >= 0)
			{
				info->RenderStyle = ERenderStyle(style);
				hadStyle = true;
			}
		}
		else if (linelen > 6)
		{
			if (linelen == 12 && stricmp (Line1, "No Ice Death") == 0)
			{
				if (val)
				{
					info->flags4 |= MF4_NOICEDEATH;
				}
				else
				{
					info->flags4 &= ~MF4_NOICEDEATH;
				}
			}
			else if (stricmp (Line1 + linelen - 6, " frame") == 0)
			{
				FState *state = FindState (val);

				if (type != NULL && !patchedStates)
				{
					statedef.MakeStateDefines(type);
					patchedStates = true;
				}

				if (!strnicmp (Line1, "Initial", 7))
					statedef.SetStateLabel("Spawn", state ? state : GetDefault<AActor>()->SpawnState);
				else if (!strnicmp (Line1, "First moving", 12))
					statedef.SetStateLabel("See", state);
				else if (!strnicmp (Line1, "Injury", 6))
					statedef.SetStateLabel("Pain", state);
				else if (!strnicmp (Line1, "Close attack", 12))
				{
					if (thingy != 1)	// Not for players!
					{
						statedef.SetStateLabel("Melee", state);
					}
				}
				else if (!strnicmp (Line1, "Far attack", 10))
				{
					if (thingy != 1)	// Not for players!
					{
						statedef.SetStateLabel("Missile", state);
					}
				}
				else if (!strnicmp (Line1, "Death", 5))
					statedef.SetStateLabel("Death", state);
				else if (!strnicmp (Line1, "Exploding", 9))
					statedef.SetStateLabel("XDeath", state);
				else if (!strnicmp (Line1, "Respawn", 7))
					statedef.SetStateLabel("Raise", state);
			}
			else if (stricmp (Line1 + linelen - 6, " sound") == 0)
			{
				// [Doruk-Aksoy] UZDoom's DehFindSound(val - 1), so a DSDHacked patch's number past the table gets its placeholder.
				FSoundID snd = (val > 0 && val <= INT_MAX) ? DehFindSound((int)(val - 1)) : FSoundID(0);

				if (snd == 0 && endptr == Line2)
				{ // Sound was not a (valid) number,
					// so treat it as an actual sound name.
					stripwhite (Line2);
					snd = Line2;
				}

				if (!strnicmp (Line1, "Alert", 5))
					info->SetExt(&ZxActorExt::SeeSound, snd);
				else if (!strnicmp (Line1, "Attack", 6))
					info->SetExt(&ZxActorExt::AttackSound, snd);
				else if (!strnicmp (Line1, "Pain", 4))
					info->SetExt(&ZxActorExt::PainSound, snd);
				else if (!strnicmp (Line1, "Death", 5))
					info->SetExt(&ZxActorExt::DeathSound, snd);
				else if (!strnicmp (Line1, "Action", 6))
					info->SetExt(&ZxActorExt::ActiveSound, snd);
				else if (!strnicmp (Line1, "Rip", 3))	// [rc4l] MBF21
					fields->RipSound = snd;
			}
		}
		else if (linelen == 4)
		{
			if (stricmp (Line1, "Mass") == 0)
			{
				info->Mass = val;
			}
			else if (stricmp (Line1, "Bits") == 0)
			{
				DWORD value[4] = { 0, 0, 0 };
				bool vchanged[4] = { false, false, false };
				// ZDoom used to block the upper range of bits to force use of mnemonics for extra flags.
				// MBF also defined extra flags in the same range, but without forcing mnemonics. For MBF
				// compatibility, the upper bits are freed, but we have conflicts between the ZDoom bits
				// and the MBF bits. The only such flag exposed to DEHSUPP, though, is STEALTH -- the others
				// are not available through mnemonics, and aren't available either through their bit value.
				// So if we find the STEALTH keyword, it's a ZDoom mod, otherwise assume FRIEND.
				bool zdoomflags = false;
				char *strval;

				for (strval = Line2; (strval = strtok (strval, ",+| \t\f\r")); strval = NULL)
				{
					if (IsNum (strval))
					{
						// I have no idea why everyone insists on using strtol here even though it fails
						// dismally if a value is parsed where the highest bit it set. Do people really
						// use negative values here? Let's better be safe and check both.
						if (strchr(strval, '-')) value[0] |= (unsigned long)strtol(strval, NULL, 10);
						else value[0] |= (unsigned long)strtoul(strval, NULL, 10);
						vchanged[0] = true;
					}
					else
					{
						// STEALTH FRIEND HACK!
						if (!stricmp(strval, "STEALTH")) zdoomflags = true;
						unsigned i;
						for(i = 0; i < BitNames.Size(); i++)
						{
							if (!stricmp(strval, BitNames[i].Name))
							{
								vchanged[BitNames[i].WhichFlags] = true;
								value[BitNames[i].WhichFlags] |= 1 << BitNames[i].Bit;
								break;
							}
						}
						if (i == BitNames.Size())
						{
							DPrintf("Unknown bit mnemonic %s\n", strval);
						}
					}
				}
				if (vchanged[0])
				{
					if (value[0] & MF_SLIDE)
					{
						// SLIDE (which occupies in Doom what is the MF_INCHASE slot in ZDoom)
						value[0] &= ~MF_SLIDE; // clean the slot
						// Nothing else to do, this flag is never actually used.
					}
					if (value[0] & MF_TRANSLATION)
					{
						info->Translation = TRANSLATION (TRANSLATION_Standard,
							((value[0] & MF_TRANSLATION) >> (MF_TRANSSHIFT))-1);
						value[0] &= ~MF_TRANSLATION;
					}
					if (value[0] & MF_TOUCHY)
					{
						// TOUCHY (which occupies in MBF what is the MF_UNMORPHED slot in ZDoom)
						value[0] &= ~MF_TOUCHY; // clean the slot
						info->flags6 |= MF6_TOUCHY; // remap the flag
					}
					if (value[0] & MF_BOUNCES)
					{
						// BOUNCES (which occupies in MBF the MF_NOLIFTDROP slot)
						// This flag is especially convoluted as what it does depend on what
						// other flags the actor also has, and whether it's "sentient" or not.
						value[0] &= ~MF_BOUNCES; // clean the slot

						// MBF considers that things that bounce can be damaged, even if not shootable.
						info->flags6 |= MF6_VULNERABLE;
						// MBF also considers that bouncers pass through blocking lines as projectiles.
						info->flags3 |= MF3_NOBLOCKMONST;
						// MBF also considers that bouncers that explode are grenades, and MBF grenades
						// are supposed to hurt everything, except cyberdemons if they're fired by cybies.
						// Let's translate that in a more generic way as grenades which hurt everything
						// except the class of their shooter. Yes, it does diverge a bit from MBF, as for
						// example a dehacked arachnotron that shoots grenade would kill itself quickly
						// in MBF and will not here. But class-specific checks are cumbersome and limiting.
						info->flags4 |= (MF4_FORCERADIUSDMG | MF4_DONTHARMCLASS);

						// MBF bouncing missiles rebound on floors and ceiling, but not on walls.
						// This is different from BOUNCE_Heretic behavior as in Heretic the missiles
						// die when they bounce, while in MBF they will continue to bounce until they
						// collide with a wall or a solid actor.
						// MBF bouncing actors that do not have the missile flag will also rebound on
						// walls, and this does correspond roughly to the ZDoom bounce style.
						// [Doruk-Aksoy] uzdoom@9082ef7d: marked DeHackEd's, so the factors and the type follow the flags later.
						info->BounceFlags = zx::mbf21::ComputeDehBounceFlags (!!(value[0] & MF_MISSILE), BOUNCE_Classic, BOUNCE_Grenade, BOUNCE_DEH);

						// MBF grenades are dehacked rockets that gain the BOUNCES flag but
						// lose the MISSILE flag, so they can be identified here easily.
						if (!(value[0] & MF_MISSILE) && info->effects & FX_ROCKET)
						{
							info->effects &= ~FX_ROCKET;	// replace rocket trail
							info->effects |= FX_GRENADE;	// by grenade trail
						}

						// [Doruk-Aksoy] uzdoom@9082ef7d: MBF's factors and jumping are read from the flags as it bounces (features/mbf21/dehflags.h); these are defaults, kept off the dummy an unknown thing patches.
						if (type != NULL)
						{
							info->ExtW().bouncefactor = fixed_t::FromRaw (zx::mbf21::kDehBounceFactor);
							info->ExtW().wallbouncefactor = fixed_t::FromRaw (zx::mbf21::kDehWallBounceFactor);
						}

						// Non sentient actors can be damaged but they shouldn't bleed.
						// [Doruk-Aksoy] Read from fields, as IsSentient would ask a defaults object for its class, which it does not have.
						if (!zx::mbf21::ComputeSentient (info->health, fields->SeeState != NULL))
						{
							value[0] |= MF_NOBLOOD;
						}
					}
					if (zdoomflags && (value [0] & MF_STEALTH))
					{
						// STEALTH FRIEND HACK!
					}
					else if (value[0] & MF_FRIEND) 
					{
						// FRIEND (which occupies in MBF the MF_STEALTH slot)
						value[0] &= ~MF_FRIEND; // clean the slot
						value[0] |= MF_FRIENDLY; // remap the flag to its ZDoom equivalent
						// MBF friends are not blocked by monster blocking lines:
						info->flags3 |= MF3_NOBLOCKMONST;
					}
					if (value[0] & MF_TRANSLUCENT)
					{
						// TRANSLUCENT (which occupies in Boom the MF_ICECORPSE slot)
						value[0] &= ~MF_TRANSLUCENT; // clean the slot
						vchanged[2] = true; value[2] |= 2; // let the TRANSLUCxx code below handle it
					}
					// [Doruk-Aksoy] uzdoom@04815f9db: all missiles in Doom are NOTELEPORT, the other flags are for consistency.
					if (value[0] & MF_MISSILE)
					{
						info->flags2 |= MF2_IMPACT | MF2_PCROSS | MF2_NOTELEPORT;
					}
					if ((info->flags & MF_MISSILE) && (info->flags2 & MF2_NOTELEPORT)
						&& !(value[0] & MF_MISSILE))
					{
						// ZDoom gives missiles flags that did not exist in Doom: MF2_NOTELEPORT, 
						// MF2_IMPACT, and MF2_PCROSS. The NOTELEPORT one can be a problem since 
						// some projectile actors (those new to Doom II) were not excluded from 
						// triggering line effects and can teleport when the missile flag is removed.
						info->flags2 &= ~MF2_NOTELEPORT;
					}
					info->flags = ActorFlags::FromInt (value[0]);
				}
				if (vchanged[1])
				{
					info->flags2 = ActorFlags2::FromInt (value[1]);
					if (info->flags2 & 0x00000004)	// old BOUNCE1
					{ 	
						info->flags2 &= ActorFlags2::FromInt (~4);
						info->BounceFlags = BOUNCE_DoomCompat;
					}
					// Damage types that once were flags but now are not
					if (info->flags2 & 0x20000000)
					{
						info->DamageType = NAME_Ice;
						info->flags2 &= ActorFlags2::FromInt (~0x20000000);
					}
					if (info->flags2 & 0x10000)
					{
						info->DamageType = NAME_Fire;
						info->flags2 &= ActorFlags2::FromInt (~0x10000);
					}
					if (info->flags2 & 1)
					{
						info->gravity = FRACUNIT/4;
						info->flags2 &= ActorFlags2::FromInt (~1);
					}
				}
				if (vchanged[2])
				{
					if (value[2] & 7)
					{
						hadTranslucency = true;
						if (value[2] & 1)
							info->alpha = TRANSLUC25;
						else if (value[2] & 2)
							info->alpha = TRANSLUC50;
						else if (value[2] & 4)
							info->alpha = TRANSLUC75;
						info->RenderStyle = STYLE_Translucent;
						info->renderflags &= ~RF_ZDOOMTRANS;	// [Doruk-Aksoy] uzdoom@01f88cfb
					}
					if (value[2] & 8)
						info->renderflags |= RF_INVISIBLE;
					else
						info->renderflags &= ~RF_INVISIBLE;
				}
				DPrintf ("Bits: %d,%d (0x%08x,0x%08x)\n", info->flags.GetValue(), info->flags2.GetValue(),
													      info->flags.GetValue(), info->flags2.GetValue());
			}
			else if (stricmp (Line1, "ID #") == 0)
			{
				*ednum = (SWORD)val;
			}
		}
		else Printf (unknown_str, Line1, "Thing", thingy);
	}

	// [Doruk-Aksoy] uzdoom@80c36d406: the two heights come together, so no port reads half of them.
	if (hadPhysHeight != hadProjHeight)
	{
		I_Error ("Thing %d: DEHACKED actors that set '%s' must also set '%s'\n", thingy, hadPhysHeight ? "Physical height" : "Projectile pass height", hadPhysHeight ? "Projectile pass height" : "Physical height");
	}

	if (info != (AActor *)&dummy)
	{
		// [Doruk-Aksoy] uzdoom@72791b33: what r_vanillatrans's auto modes learn from the patch.
		zx::decorateuzdoom::VanillaTransPatchedThing(type, (info->renderflags & RF_ZDOOMTRANS) != 0, hadTranslucency);
		// Reset heights for things hanging from the ceiling that
		// don't specify a new height.
		if (info->flags & MF_SPAWNCEILING &&
			!hadHeight && !hadPhysHeight &&
			thingy <= (int)OrgHeights.Size() && thingy > 0)
		{
			info->height = OrgHeights[thingy - 1] * FRACUNIT;
			info->projectilepassheight = 0;
		}
		// If the thing's shadow changed, change its fuzziness if not already specified
		if ((info->flags ^ oldflags) & MF_SHADOW)
		{
			if (info->flags & MF_SHADOW)
			{ // changed to shadow
				if (!hadStyle)
					info->RenderStyle = STYLE_OptFuzzy;
				if (!hadTranslucency)
					info->alpha = FRACUNIT/5;
			}
			else
			{ // changed from shadow
				if (!hadStyle)
					info->RenderStyle = STYLE_Normal;
			}
		}
		// If this thing's speed is really low (i.e. meant to be a monster),
		// bump it up, because all speeds are fixed point now.
		if (abs(info->Speed) < 256)
		{
			info->Speed <<= FRACBITS;
		}

		if (info->flags & MF_SPECIAL)
		{
			PushTouchedActor(const_cast<PClass *>(type));
		}

		// If MF_COUNTKILL is set, make sure the other standard monster flags are
		// set, too. And vice versa.
		if (thingy != 1) // don't mess with the player's flags
		{
			if (info->flags & MF_COUNTKILL)
			{
				info->flags2 |= MF2_PUSHWALL | MF2_MCROSS | MF2_PASSMOBJ;
				info->flags3 |= MF3_ISMONSTER;
			}
			else
			{
				info->flags2 &= ~(MF2_PUSHWALL | MF2_MCROSS);
				info->flags3 &= ~MF3_ISMONSTER;
			}
		}
		// Everything that's altered here gets the CANUSEWALLS flag, just in case
		// it calls P_Move().
		info->flags4 |= MF4_CANUSEWALLS;
		if (patchedStates)
		{
			statedef.InstallStates(type->ActorInfo, info);
		}
	}

	return result;
}

// The only remotely useful thing Dehacked sound patches could do
// was change where the sound's name was stored. Since there is no
// real benefit to doing this, and it would be very difficult for
// me to emulate it, I have disabled them entirely.

static int PatchSound (int soundNum)
{
	int result;

	DPrintf ("Sound %d (no longer supported)\n", soundNum);
/*
	sfxinfo_t *info, dummy;
	int offset = 0;
	if (soundNum >= 1 && soundNum <= NUMSFX) {
		info = &S_sfx[soundNum];
	} else {
		info = &dummy;
		Printf ("Sound %d out of range.\n");
	}
*/
	while ((result = GetLine ()) == 1) {
		/*
		if (!stricmp  ("Offset", Line1))
			offset = atoi (Line2);
		else CHECKKEY ("Zero/One",			info->singularity)
		else CHECKKEY ("Value",				info->priority)
		else CHECKKEY ("Zero 1",			info->link)
		else CHECKKEY ("Neg. One 1",		info->pitch)
		else CHECKKEY ("Neg. One 2",		info->volume)
		else CHECKKEY ("Zero 2",			info->data)
		else CHECKKEY ("Zero 3",			info->usefulness)
		else CHECKKEY ("Zero 4",			info->lumpnum)
		else Printf (unknown_str, Line1, "Sound", soundNum);
		*/
	}
/*
	if (offset) {
		// Calculate offset from start of sound names
		offset -= toff[dversion] + 21076;

		if (offset <= 64)			// pistol .. bfg
			offset >>= 3;
		else if (offset <= 260)		// sawup .. oof
			offset = (offset + 4) >> 3;
		else						// telept .. skeatk
			offset = (offset + 8) >> 3;

		if (offset >= 0 && offset < NUMSFX) {
			S_sfx[soundNum].name = OrgSfxNames[offset + 1];
		} else {
			Printf ("Sound name %d out of range.\n", offset + 1);
		}
	}
*/
	return result;
}

static int PatchFrame (int frameNum)
{
	int result;
	int tics, misc1, frame;
	FState *info, dummy;

	info = FindState (frameNum);
	if (info)
	{
		DPrintf ("Frame %d\n", frameNum);
		if (frameNum == 47)
		{ // Use original tics for S_DSGUNFLASH1
			tics = 5;
		}
		else if (frameNum == 48)
		{ // Ditto for S_DSGUNFLASH2
			tics = 4;
		}
		else
		{
			tics = info->GetTics ();
		}
		misc1 = info->GetMisc1 ();
		frame = info->GetFrame () | (info->GetFullbright() ? 0x8000 : 0);
	}
	else
	{
		info = &dummy;
		tics = misc1 = frame = 0;
		Printf ("Frame %d out of range\n", frameNum);
	}

	while ((result = GetLine ()) == 1)
	{
		int val = atoi (Line2);
		size_t keylen = strlen (Line1);

		if (keylen == 8 && stricmp (Line1, "Duration") == 0)
		{
			tics = clamp (val, -1, SHRT_MAX);
			info->TicFrac = 0;	// [Doruk-Aksoy] features/subtic: DEHACKED durations are whole tics.
		}
		else if (keylen == 9 && stricmp (Line1, "Unknown 1") == 0)
		{
			misc1 = val;
		}
		else if (keylen == 9 && stricmp (Line1, "Unknown 2") == 0)
		{
			info->Misc2 = val;
		}
		else if (keylen == 13 && stricmp (Line1, "Sprite number") == 0)
		{
			if (info != &dummy)
			{
				DehFrameSprite entry = { frameNum, val };
				DehFrameSprites.Insert (info, entry);
			}
		}
		else if (keylen == 10 && stricmp (Line1, "Next frame") == 0)
		{
			info->NextState = FindState (val);
		}
		else if (keylen == 16 && stricmp (Line1, "Sprite subnumber") == 0)
		{
			frame = val;
		}
		// [rc4l] MBF21 frame flags. Only SKILL5FAST is defined: it makes the frame use its Fast tics
		// when fast-monsters is on (the FState::Fast bit).
		else if (keylen == 10 && stricmp (Line1, "MBF21 Bits") == 0)
		{
			DWORD value = 0;
			char *strval;

			for (strval = Line2; (strval = strtok (strval, ",+| \t\f\r")); strval = NULL)
			{
				if (IsNum (strval))
					value |= (DWORD)strtoul(strval, NULL, 10);
				else if (!stricmp(strval, "SKILL5FAST"))
					value |= 1;
				else
					DPrintf("Unknown MBF21 frame bit mnemonic %s\n", strval);
			}
			info->Fast = !!(value & 1);
		}
		// [rc4l] MBF21 codepointer arguments ("Args1".."Args8"), stored per state and converted into
		// DECORATE parameters once the whole patch is parsed (see SetMBF21Params).
		else if (keylen == 5 && strnicmp (Line1, "Args", 4) == 0 && Line1[4] >= '1' && Line1[4] <= '8')
		{
			if (info != &dummy)
			{
				MBF21FrameArgs *args = MBF21StateArgs.CheckKey(info);
				if (args == NULL)
				{
					MBF21FrameArgs newargs;
					memset(&newargs, 0, sizeof(newargs));
					args = &MBF21StateArgs.Insert(info, newargs);
				}
				const int argi = Line1[4] - '1';
				args->value[argi] = val;
				args->argsused |= 1 << argi;
			}
		}
		else
		{
			Printf (unknown_str, Line1, "Frame", frameNum);
		}
	}

	if (info != &dummy)
	{
		info->DefineFlags |= SDF_DEHACKED;	// Signals the state has been modified by dehacked
		if ((unsigned)(frame & 0x7fff) > 63)
		{
			Printf ("Frame %d: Subnumber must be in range [0,63]\n", frameNum);
		}
		info->Tics = tics;
		info->Misc1 = misc1;
		info->Frame = frame & 0x3f;
		info->Fullbright = frame & 0x8000 ? true : false;
	}

	return result;
}

static int PatchSprite (int sprNum)
{
	int result;
	int offset = 0;

	if ((unsigned)sprNum < OrgSprNames.Size())
	{
		DPrintf ("Sprite %d\n", sprNum);
	}
	else
	{
		Printf ("Sprite %d out of range.\n", sprNum);
		sprNum = -1;
	}

	while ((result = GetLine ()) == 1)
	{
		if (!stricmp ("Offset", Line1))
			offset = atoi (Line2);
		else Printf (unknown_str, Line1, "Sprite", sprNum);
	}

	if (offset > 0 && sprNum != -1)
	{
		// Calculate offset from beginning of sprite names.
		offset = (offset - toff[dversion] - 22044) / 8;
	
		if ((unsigned)offset < OrgSprNames.Size())
		{
			sprNum = FindSprite (OrgSprNames[sprNum].c);
			if (sprNum != -1)
				strncpy (sprites[sprNum].name, OrgSprNames[offset].c, 4);
		}
		else
		{
			Printf ("Sprite name %d out of range.\n", offset);
		}
	}

	return result;
}

static int PatchAmmo (int ammoNum)
{
	const PClass *ammoType = NULL;
	AAmmo *defaultAmmo = NULL;
	int result;
	int oldclip;
	int dummy;
	int *max = &dummy;
	int *per = &dummy;

	if (ammoNum >= 0 && ammoNum < 4 && (unsigned)ammoNum <= AmmoNames.Size())
	{
		DPrintf ("Ammo %d.\n", ammoNum);
		ammoType = AmmoNames[ammoNum];
		if (ammoType != NULL)
		{
			defaultAmmo = (AAmmo *)GetDefaultByType (ammoType);
			if (defaultAmmo != NULL)
			{
				max = &defaultAmmo->MaxAmount;
				per = &defaultAmmo->Amount;
			}
		}
	}

	if (ammoType == NULL)
	{
		Printf ("Ammo %d out of range.\n", ammoNum);
	}

	oldclip = *per;

	while ((result = GetLine ()) == 1)
	{
			 CHECKKEY ("Max ammo", *max)
		else CHECKKEY ("Per ammo", *per)
		else Printf (unknown_str, Line1, "Ammo", ammoNum);
	}

	// Calculate the new backpack-given amounts for this ammo.
	if (ammoType != NULL)
	{
		defaultAmmo->BackpackMaxAmount = defaultAmmo->MaxAmount * 2;
		defaultAmmo->BackpackAmount = defaultAmmo->Amount;
	}

	// Fix per-ammo/max-ammo amounts for descendants of the base ammo class
	if (oldclip != *per)
	{
		for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
		{
			PClass *type = PClass::m_Types[i];

			if (type == ammoType)
				continue;

			if (type->IsDescendantOf (ammoType))
			{
				defaultAmmo = (AAmmo *)GetDefaultByType (type);
				defaultAmmo->MaxAmount = *max;
				defaultAmmo->Amount = Scale (defaultAmmo->Amount, *per, oldclip);
			}
			else if (type->IsDescendantOf (RUNTIME_CLASS(AWeapon)))
			{
				AWeapon *defWeap = (AWeapon *)GetDefaultByType (type);
				if (defWeap->AmmoType1 == ammoType)
				{
					defWeap->AmmoGive1 = Scale (defWeap->AmmoGive1, *per, oldclip);
				}
				if (defWeap->AmmoType2 == ammoType)
				{
					defWeap->AmmoGive2 = Scale (defWeap->AmmoGive2, *per, oldclip);
				}
			}
		}
	}

	return result;
}

static int PatchWeapon (int weapNum)
{
	int result;
	const PClass *type = NULL;
	BYTE dummy[sizeof(AWeapon)];
	AWeapon *info = (AWeapon *)&dummy;
	bool patchedStates = false;
	FStateDefinitions statedef;

	if (weapNum >= 0 && weapNum < 9 && (unsigned)weapNum < WeaponNames.Size())
	{
		type = WeaponNames[weapNum];
		if (type != NULL)
		{
			info = (AWeapon *)GetDefaultByType (type);
			DPrintf ("Weapon %d\n", weapNum);
		}
	}

	if (type == NULL)
	{
		Printf ("Weapon %d out of range.\n", weapNum);
	}

	FState *readyState = NULL;	// [Doruk-Aksoy] uzdoom@431c47c95
	while ((result = GetLine ()) == 1)
	{
		int val = atoi (Line2);

		if (strlen (Line1) >= 9)
		{
			if (stricmp (Line1 + strlen (Line1) - 6, " frame") == 0)
			{
				FState *state = FindState (val);

				if (type != NULL && !patchedStates)
				{
					statedef.MakeStateDefines(type);
					patchedStates = true;
				}

				if (strnicmp (Line1, "Deselect", 8) == 0)
					statedef.SetStateLabel("Select", state);
				else if (strnicmp (Line1, "Select", 6) == 0)
					statedef.SetStateLabel("Deselect", state);
				else if (strnicmp (Line1, "Bobbing", 7) == 0)
				{
					readyState = state;
					statedef.SetStateLabel("Ready", state);
				}
				else if (strnicmp (Line1, "Shooting", 8) == 0)
					statedef.SetStateLabel("Fire", state);
				else if (strnicmp (Line1, "Firing", 6) == 0)
					statedef.SetStateLabel("Flash", state);
			}
			else if (stricmp (Line1, "Ammo type") == 0)
			{
				if (val < 0 || val >= 12 || (unsigned)val >= AmmoNames.Size())
				{
					val = 5;
				}
				info->AmmoType1 = AmmoNames[val];
				if (info->AmmoType1 != NULL)
				{
					info->AmmoGive1 = ((AAmmo*)GetDefaultByType (info->AmmoType1))->Amount * 2;
					if (info->AmmoUse1 == 0)
					{
						info->AmmoUse1 = 1;
					}
				}
			}
			// [rc4l] MBF21 weapon flags, translated to their ZDoom counterparts. ("MBF21 Bits" is 10
			// chars so it only ever reaches this >=9 branch.)
			else if (stricmp (Line1, "MBF21 Bits") == 0)
			{
				DWORD value = 0;
				char *strval;

				for (strval = Line2; (strval = strtok (strval, ",+| \t\f\r")); strval = NULL)
				{
					if (IsNum (strval))
					{
						value |= (DWORD)strtoul(strval, NULL, 10);
					}
					else
					{
						DWORD bit = zx::mbf21::ComputeMbf21WeaponBitFromName(strval);
						if (bit != 0) value |= bit;
						else DPrintf("Unknown MBF21 weapon bit mnemonic %s\n", strval);
					}
				}
				using namespace zx::mbf21;
				info->Kickback = (value & DEH21WF_NOTHRUST) ? 0 : 100;
				Deh21SetFlag(info->WeaponFlags, WIF_NOALERT, !!(value & DEH21WF_SILENT));
				Deh21SetFlag(info->WeaponFlags, WIF_NOAUTOFIRE, !!(value & DEH21WF_NOAUTOFIRE));
				Deh21SetFlag(info->WeaponFlags, WIF_MELEEWEAPON, !!(value & DEH21WF_FLEEMELEE));
				Deh21SetFlag(info->WeaponFlags, WIF_WIMPY_WEAPON, !!(value & DEH21WF_AUTOSWITCHFROM));
				Deh21SetFlag(info->WeaponFlags, WIF_NOAUTOSWITCHTO, !!(value & DEH21WF_NOAUTOSWITCHTO));	// [Doruk-Aksoy] uzdoom@1a0398ae5: the ammo-pickup switch, not the weapon pickup's
			}
			// [rc4l] "Ammo per shot" is MBF21's name for "Ammo use"; at 13 chars it only reaches this
			// >=9 branch, so it must be handled here too (the <9 branch below never sees it).
			else if (stricmp (Line1, "Ammo per shot") == 0)
			{
				info->AmmoUse1 = val;
				info->flags6 |= MF6_INTRYMOVE;	// flag the weapon for postprocessing (reuse a flag that can't be set by external means)
			}
			else
			{
				Printf (unknown_str, Line1, "Weapon", weapNum);
			}
		}
		else if (stricmp (Line1, "Decal") == 0)
		{
			stripwhite (Line2);
			const FDecalTemplate *decal = DecalLibrary.GetDecalByName (Line2);
			if (decal != NULL)
			{
				info->ExtW().DecalGenerator = const_cast <FDecalTemplate *>(decal);
			}
			else
			{
				Printf ("Weapon %d: Unknown decal %s\n", weapNum, Line2);
			}
		}
		else if (stricmp (Line1, "Ammo use") == 0)	// [rc4l] "Ammo per shot" (>=9 chars) is handled above
		{
			info->AmmoUse1 = val;
			info->flags6 |= MF6_INTRYMOVE;	// flag the weapon for postprocessing (reuse a flag that can't be set by external means)
		}
		else if (stricmp (Line1, "Min ammo") == 0)
		{
			info->MinAmmo1 = val;
		}
		else
		{
			Printf (unknown_str, Line1, "Weapon", weapNum);
		}
	}

	if (info->AmmoType1 == NULL)
	{
		info->AmmoUse1 = 0;
	}

	// [Doruk-Aksoy] uzdoom@431c47c95: vanilla's idle sound belongs to the chainsaw's ready frame (S_SAW, 67), wherever a patch puts it.
	if (readyState != NULL)
	{
		info->ReadySound = (readyState == FindState (67)) ? FSoundID ("weapons/sawidle") : FSoundID (0);
	}

	if (patchedStates)
	{
		statedef.InstallStates(type->ActorInfo, info);
	}

	return result;
}

static void SetPointer(FState *state, PSymbol *sym, int frame = 0)
{
	if (sym==NULL || sym->SymbolType != SYM_ActionFunction)
	{
		state->SetAction(NULL);
		return;
	}
	else
	{
		FString symname = sym->SymbolName.GetChars();
		state->SetAction(static_cast<PSymbolActionFunction*>(sym));

		// Note: CompareNoCase() calls stricmp() and therefore returns 0 when they're the same.
		for (unsigned int i = 0; i < MBFCodePointers.Size(); i++)
		{
			if (!symname.CompareNoCase(MBFCodePointers[i].name))
			{
				MBFParamState newstate;
				newstate.state = state;
				newstate.pointer = i;
				MBFParamStates.Push(newstate);
				break; // No need to cycle through the rest of the list.
			}
		}
	}
}

static int PatchPointer (int ptrNum)
{
	int result;

	// Hack for some Boom dehacked patches that are of the form Pointer 0 (x statenumber)
	char * key;
	int indexnum;
	key=strchr(Line2, '(');
	if (key++) key=strchr(key, ' '); else key=NULL;
	if ((ptrNum == 0) && key++)
	{
		*strchr(key, ')') = '\0';
		indexnum = atoi(key);
		for (ptrNum = 0; (unsigned int) ptrNum < CodePConv.Size(); ++ptrNum)
		{
			if (CodePConv[ptrNum] == indexnum) break;
		}
		DPrintf("Final ptrNum: %i\n", ptrNum);
	}
	// End of hack.

	// 448 Doom states with codepointers + 74 extra MBF states with codepointers = 522 total
	// Better to just use the size of the array rather than a hardcoded value.
	if (ptrNum >= 0 && (unsigned int) ptrNum < CodePConv.Size())
	{
		DPrintf ("Pointer %d\n", ptrNum);
	}
	else
	{
		Printf ("Pointer %d out of range.\n", ptrNum);
		ptrNum = -1;
	}

	while ((result = GetLine ()) == 1)
	{
		if ((unsigned)ptrNum < CodePConv.Size() && (!stricmp (Line1, "Codep Frame")))
		{
			FState *state = FindState (CodePConv[ptrNum], true);	// [Doruk-Aksoy] uzdoom@3d6664c28: no blank frame made just to point it
			if (state)
			{
				int index = atoi(Line2);
				if ((unsigned)(index) >= Actions.Size())
					SetPointer(state, NULL);
				else
				{
					SetPointer(state, Actions[index], CodePConv[ptrNum]);
				}
				DPrintf("%s has a hacked state for pointer num %i with index %i\nLine1=%s, Line2=%s\n", 
					state->StaticFindStateOwner(state)->TypeName.GetChars(), ptrNum, index, Line1, Line2);
			}
			else
			{
				Printf ("Bad code pointer %d\n", ptrNum);
			}
		}
		else Printf (unknown_str, Line1, "Pointer", ptrNum);
	}
	return result;
}

static int PatchCheats (int dummy)
{
	int result;

	DPrintf ("Cheats (support removed by request)\n");

	while ((result = GetLine ()) == 1)
	{
	}
	return result;
}

static int PatchMisc (int dummy)
{
	static const struct Key keys[] = {
		{ "Initial Health",			static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,StartHealth)) },
		{ "Initial Bullets",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,StartBullets)) },
		{ "Max Health",				static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,MaxHealth)) },
		{ "Max Armor",				static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,MaxArmor)) },
		{ "Green Armor Class",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,GreenAC)) },
		{ "Blue Armor Class",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,BlueAC)) },
		{ "Max Soulsphere",			static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,MaxSoulsphere)) },
		{ "Soulsphere Health",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,SoulsphereHealth)) },
		{ "Megasphere Health",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,MegasphereHealth)) },
		{ "God Mode Health",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,GodHealth)) },
		{ "IDFA Armor",				static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,FAArmor)) },
		{ "IDFA Armor Class",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,FAAC)) },
		{ "IDKFA Armor",			static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,KFAArmor)) },
		{ "IDKFA Armor Class",		static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,KFAAC)) },
		{ "No Autofreeze",			static_cast<ptrdiff_t>(myoffsetof(struct DehInfo,NoAutofreeze)) },
		{ NULL, 0 }
	};
	int result;

	DPrintf ("Misc\n");

	while ((result = GetLine()) == 1)
	{
		if (HandleKey (keys, &deh, Line1, atoi (Line2)))
		{
			if (stricmp (Line1, "BFG Cells/Shot") == 0)
			{
				deh.BFGCells = atoi (Line2);
			}
			else if (stricmp (Line1, "Rocket Explosion Style") == 0)
			{
				stripwhite (Line2);
				int style = FindStyle (Line2);
				if (style >= 0)
				{
					deh.ExplosionStyle = style;
				}
			}
			else if (stricmp (Line1, "Rocket Explosion Alpha") == 0)
			{
				deh.ExplosionAlpha = (fixed_t)(double(atof (Line2)) * double(FRACUNIT));
			}
			else if (stricmp (Line1, "Monsters Infight") == 0)
			{
				infighting = atoi (Line2);
			}
			else if (stricmp (Line1, "Monsters Ignore Each Other") == 0)
			{
				infighting = atoi (Line2) ? -1 : 0;
			}
			else if (strnicmp (Line1, "Powerup Color ", 14) == 0)
			{
				static const char * const names[] =
				{
					"Invulnerability",
					"Berserk",
					"Invisibility",
					"Radiation Suit",
					"Infrared",
					"Tome of Power",
					"Wings of Wrath",
					"Speed",
					"Minotaur",
					NULL
				};
				static const PClass * const types[] =
				{
					RUNTIME_CLASS(APowerInvulnerable),
					RUNTIME_CLASS(APowerStrength),
					RUNTIME_CLASS(APowerInvisibility),
					RUNTIME_CLASS(APowerIronFeet),
					RUNTIME_CLASS(APowerLightAmp),
					RUNTIME_CLASS(APowerWeaponLevel2),
					RUNTIME_CLASS(APowerSpeed),
					RUNTIME_CLASS(APowerMinotaur)
				};
				int i;

				for (i = 0; names[i] != NULL; ++i)
				{
					if (stricmp (Line1 + 14, names[i]) == 0)
					{
						break;
					}
				}
				if (names[i] == NULL)
				{
					Printf ("Unknown miscellaneous info %s.\n", Line1);
				}
				else
				{
					int r, g, b;
					float a;

					if (4 != sscanf (Line2, "%d %d %d %f", &r, &g, &b, &a))
					{
						Printf ("Bad powerup color description \"%s\" for %s\n", Line2, Line1);
					}
					else if (a > 0)
					{
						static_cast<APowerup *>(GetDefaultByType (types[i]))->BlendColor = PalEntry(
							BYTE(clamp(a,0.f,1.f)*255.f),
							clamp(r,0,255),
							clamp(g,0,255),
							clamp(b,0,255));
					}
					else
					{
						static_cast<APowerup *>(GetDefaultByType (types[i]))->BlendColor = 0;
					}
				}
			}
			else
			{
				Printf ("Unknown miscellaneous info %s.\n", Line1);
			}
		}
	}

	// Update default item properties by patching the affected items
	// Note: This won't have any effect on DECORATE derivates of these items!
	ABasicArmorPickup *armor;

	armor = static_cast<ABasicArmorPickup *> (GetDefaultByName ("GreenArmor"));
	if (armor!=NULL)
	{
		armor->SaveAmount = 100 * deh.GreenAC;
		armor->SavePercent = deh.GreenAC == 1 ? FRACUNIT/3 : FRACUNIT/2;
	}
	armor = static_cast<ABasicArmorPickup *> (GetDefaultByName ("BlueArmor"));
	if (armor!=NULL)
	{
		armor->SaveAmount = 100 * deh.BlueAC;
		armor->SavePercent = deh.BlueAC == 1 ? FRACUNIT/3 : FRACUNIT/2;
	}

	ABasicArmorBonus *barmor;
	barmor = static_cast<ABasicArmorBonus *> (GetDefaultByName ("ArmorBonus"));
	if (barmor!=NULL)
	{
		barmor->MaxSaveAmount = deh.MaxArmor;
	}

	AHealth *health;
	health = static_cast<AHealth *> (GetDefaultByName ("HealthBonus"));
	if (health!=NULL) 
	{
		health->MaxAmount = -1;	// [Doruk-Aksoy] uzdoom@3f05f38a6: worked out at pickup, as compat_dehhealth decides it.
	}

	health = static_cast<AHealth *> (GetDefaultByName ("Soulsphere"));
	if (health!=NULL)
	{
		health->Amount = deh.SoulsphereHealth;
		health->MaxAmount = deh.MaxSoulsphere;
	}

	health = static_cast<AHealth *> (GetDefaultByName ("MegasphereHealth"));
	if (health!=NULL)
	{
		health->Amount = health->MaxAmount = deh.MegasphereHealth;
	}

	APlayerPawn *player = static_cast<APlayerPawn *> (GetDefaultByName ("DoomPlayer"));
	if (player != NULL)
	{
		player->health = deh.StartHealth;

		// Hm... I'm not sure that this is the right way to change this info...
		int index = PClass::FindClass(NAME_DoomPlayer)->Meta.GetMetaInt (ACMETA_DropItems) - 1;
		if (index >= 0 && index < (signed)DropItemList.Size())
		{
			FDropItem * di = DropItemList[index];
			while (di != NULL)
			{
				if (di->Name == NAME_Clip)
				{
					di->amount = deh.StartBullets;
				}
				di = di->Next;
			}
		}
	}


	// 0xDD means "enable infighting"
	if (infighting == 0xDD)
	{
		infighting = 1;
	}
	else if (infighting != -1)
	{
		infighting = 0;
	}

	return result;
}

static int PatchPars (int dummy)
{
	char *space, mapname[8], *moredata;
	level_info_t *info;
	int result, par;

	DPrintf ("[Pars]\n");

	while ( (result = GetLine()) ) {
		// Argh! .bex doesn't follow the same rules as .deh
		if (result == 1) {
			Printf ("Unknown key in [PARS] section: %s\n", Line1);
			continue;
		}
		if (stricmp ("par", Line1))
			return result;

		space = strchr (Line2, ' ');

		if (!space) {
			Printf ("Need data after par.\n");
			continue;
		}

		*space++ = '\0';

		while (*space && isspace(*space))
			space++;

		moredata = strchr (space, ' ');

		if (moredata) {
			// At least 3 items on this line, must be E?M? format
			mysnprintf (mapname, countof(mapname), "E%cM%c", *Line2, *space);
			par = atoi (moredata + 1);
		} else {
			// Only 2 items, must be MAP?? format
			mysnprintf (mapname, countof(mapname), "MAP%02d", atoi(Line2) % 100);
			par = atoi (space);
		}

		if (!(info = FindLevelInfo (mapname)) ) {
			Printf ("No map %s\n", mapname);
			continue;
		}

		info->partime = par;
		DPrintf ("Par for %s changed to %d\n", mapname, par);
	}
	return result;
}

static int PatchCodePtrs (int dummy)
{
	int result;

	DPrintf ("[CodePtr]\n");

	while ((result = GetLine()) == 1)
	{
		if (!strnicmp ("Frame", Line1, 5) && isspace(Line1[5]))
		{
			int frame = atoi (Line1 + 5);
			FState *state = FindState (frame);

			stripwhite (Line2);
			if (state == NULL)
			{
				Printf ("Frame %d out of range\n", frame);
			}
			else if (!stricmp(Line2, "NULL"))
			{
				SetPointer(state, NULL);
			}
			else
			{
				FString symname;


				if ((Line2[0] == 'A' || Line2[0] == 'a') && Line2[1] == '_')
					symname = Line2;
				else
					symname.Format("A_%s", Line2);

				// Let's consider as aliases some redundant MBF pointer
				for (unsigned int i = 0; i < MBFCodePointers.Size(); i++)
				{
					if (!symname.CompareNoCase(MBFCodePointers[i].alias))
					{
						symname = MBFCodePointers[i].name;
						// [rc4l] Developer output only, as UZDoom's DMSG_SPAMMY, since a patch printed one line per aliased frame (Eviternity II's 525).
						DPrintf("%s --> %s\n", MBFCodePointers[i].alias, MBFCodePointers[i].name);
					}
				}

				// [rc4l] MBF21 codepointers: some are implemented by existing generic functions, so
				// remap the name and remember the state for the Args conversion that runs once the
				// patch is fully parsed.
				int mbf21index = -1;
				for (unsigned int i = 0; i < countof(MBF21CodePointers); i++)
				{
					if (!symname.CompareNoCase(MBF21CodePointers[i].name))
					{
						mbf21index = i;
						symname = MBF21CodePointers[i].function;
						break;
					}
				}

				// This skips the action table and goes directly to the internal symbol table
				// DEH compatible functions are easy to recognize.
				// [Doruk-Aksoy] uzdoom@f72da434a: A_CPosAttack runs the variant with vanilla's fixed sound.
				if (!symname.CompareNoCase("A_CPosAttack")) symname = "A_CPosAttackDehacked";
				PSymbol *sym = RUNTIME_CLASS(AInventory)->Symbols.FindSymbol(symname, true);
				if (sym == NULL || sym->SymbolType != SYM_ActionFunction)
				{
					Printf("Frame %d: Unknown code pointer '%s'\n", frame, Line2);
				}
				else
				{
					FString &args = static_cast<PSymbolActionFunction*>(sym)->Arguments;
					if (args.Len()!=0 && (args[0]<'a' || args[0]>'z'))
					{
						Printf("Frame %d: Incompatible code pointer '%s'\n", frame, Line2);
						sym = NULL;
					}
				}
				SetPointer(state, sym, frame);
				if (mbf21index >= 0 && sym != NULL)
				{
					MBF21ParamState ps;
					ps.state = state;
					ps.pointer = mbf21index;
					MBF21ParamStates.Push(ps);
				}
			}
		}
	}
	return result;
}

static int PatchMusic (int dummy)
{
	int result;

	DPrintf ("[Music]\n");

	while ((result = GetLine()) == 1)
	{
		const char *newname = skipwhite (Line2);
		FString keystring;
		
		keystring << "MUSIC_" << Line1;

		GStrings.SetString (keystring, newname);
		DPrintf ("Music %s set to:\n%s\n", keystring.GetChars(), newname);
	}

	return result;
}

// [rc4l] DSDHacked: a [SPRITES] block assigns 4-char names to new sprite indices, e.g.
// "145 = SP00" for the sprite lump SP00A0. Grows OrgSprNames and registers the sprite.
static int PatchSpriteNames (int dummy)
{
	int result;

	DPrintf ("[Sprites]\n");

	while ((result = GetLine ()) == 1)
	{
		if (IsNum (Line1))
		{
			int index = atoi (Line1);
			stripwhite (Line2);

			if (index < 0 || strlen (Line2) != 4)
			{
				Printf ("Bad sprite name assignment: %s = %s\n", Line1, Line2);
				continue;
			}

			if ((unsigned)index >= OrgSprNames.Size ())
			{
				DEHSprName zero;
				memset (&zero, 0, sizeof(zero));
				while ((unsigned)index >= OrgSprNames.Size ())
					OrgSprNames.Push (zero);
			}

			DEHSprName &name = OrgSprNames[index];
			for (int i = 0; i < 4; ++i)
				name.c[i] = toupper (Line2[i]);
			name.c[4] = 0;
			GetSpriteIndex (name.c);
		}
		else
		{
			// The old BEX form that renames a sprite by its mnemonic; a "Text" chunk does the same,
			// so this has never been supported here.
			Printf ("Sprite mnemonic assignment %s ignored.\n", Line1);
		}
	}

	return result;
}

// [Doruk-Aksoy] UZDoom's ReplaceSoundName: the sound a DeHackEd number reaches (a DSDHacked placeholder past the table) plays the lump DS<name>, every user of that sound with it.
static void ReplaceSoundName (int index, const char *newname)
{
	const FSoundID snd = DehFindSound (index - 1);
	if (snd == 0)
		return;
	sfxinfo_t *sfx = &S_sfx[snd];
	FString dsname;
	dsname.Format ("ds%s", newname);
	sfx->lumpnum = Wads.CheckNumForName (dsname, ns_sounds);
	sfx->bTentative = false;
	sfx->bRandomHeader = false;
	sfx->bLoadRAW = false;
	sfx->b16bit = false;
	sfx->bUsed = false;
	// [Doruk-Aksoy] UZDoom clears the record's UserData flags, which are these bits here.
	sfx->bPlayerReserve = false;
	sfx->bPlayerCompat = false;
	sfx->bPlayerSilent = false;
}

// [rc4l] DSDHacked: a [SOUNDS] block names sound numbers' lumps, e.g. "700 = CASIN0" for the lump DSCASIN0.
static int PatchSoundNames (int dummy)
{
	int result;

	DPrintf ("[Sounds]\n");

	while ((result = GetLine ()) == 1)
	{
		if (IsNum (Line1))
		{
			stripwhite (Line2);
			ReplaceSoundName (atoi (Line1), skipwhite (Line2));
		}
		else
		{
			Printf ("Sound mnemonic assignment %s ignored.\n", Line1);
		}
	}

	// [Doruk-Aksoy] A placeholder made here grew the sound table, by whose size the name hash is keyed.
	S_HashSounds ();

	return result;
}

static int PatchText (int oldSize)
{
	int newSize;
	char *oldStr;
	char *newStr;
	char *temp;
	INTBOOL good;
	int result;
	int i;

	// Skip old size, since we already know it
	temp = Line2;
	while (*temp > ' ')
		temp++;
	while (*temp && *temp <= ' ')
		temp++;

	if (*temp == 0)
	{
		Printf ("Text chunk is missing size of new string.\n");
		return 2;
	}
	newSize = atoi (temp);

	oldStr = new char[oldSize + 1];
	newStr = new char[newSize + 1];

	if (!oldStr || !newStr)
	{
		Printf ("Out of memory.\n");
		goto donewithtext;
	}

	good = ReadChars (&oldStr, oldSize);
	good += ReadChars (&newStr, newSize);

	if (!good)
	{
		delete[] newStr;
		delete[] oldStr;
		Printf ("Unexpected end-of-file.\n");
		return 0;
	}

	if (includenotext)
	{
		Printf ("Skipping text chunk in included patch.\n");
		goto donewithtext;
	}

	DPrintf ("Searching for text:\n%s\n", oldStr);
	good = false;

	// Search through sprite names; they are always 4 chars
	if (oldSize == 4)
	{
		i = FindSprite (oldStr);
		if (i != -1)
		{
			strncpy (sprites[i].name, newStr, 4);
			if (strncmp ("PLAY", oldStr, 4) == 0)
			{
				strncpy (deh.PlayerSprite, newStr, 4);
			}
			// [rc4l] uzdoom@de68361f2: the original-name table has to be renamed too, or a later
			// "Sprite number" lookup still matches against the pre-rename name and misses.
			for (unsigned ii = 0; ii < OrgSprNames.Size(); ii++)
			{
				if (!stricmp(OrgSprNames[ii].c, oldStr))
				{
					strcpy(OrgSprNames[ii].c, newStr);
				}
			}
			// If this sprite is used by a pickup, then the DehackedPickup sprite map
			// needs to be updated too.
			for (i = 0; (size_t)i < countof(DehSpriteMappings); ++i)
			{
				if (strncmp (DehSpriteMappings[i].Sprite, oldStr, 4) == 0)
				{
					// Found a match, so change it.
					strncpy (DehSpriteMappings[i].Sprite, newStr, 4);

					// Now shift the map's entries around so that it stays sorted.
					// This must be done because the map is scanned using a binary search.
					while (i > 0 && strncmp (DehSpriteMappings[i-1].Sprite, newStr, 4) > 0)
					{
						swapvalues (DehSpriteMappings[i-1], DehSpriteMappings[i]);
						--i;
					}
					while ((size_t)i < countof(DehSpriteMappings)-1 &&
						strncmp (DehSpriteMappings[i+1].Sprite, newStr, 4) < 0)
					{
						swapvalues (DehSpriteMappings[i+1], DehSpriteMappings[i]);
						++i;
					}
					break;
				}
			}
			goto donewithtext;
		}
	}

	// [rc4l] uzdoom@6423b2fec -- a Dehacked text replacement has to alter EVERY occurrence of the
	// source string, not just the first. The search now repeats until no match remains, and each
	// matched entry is poisoned in EnglishStrings so the next pass (or a later replacement) cannot
	// find it again. Also no longer gated on !good: a string can appear both in the tables searched
	// above and in the general text list.
	// Search through most other texts
	const char *str;
	// [Doruk-Aksoy] uzdoom@6cb035b7b: "Doom" replaces MUSIC_DOOM only, the one music name clashing with a common word a mod's own strings may hold.
	if (!stricmp(oldStr, "Doom"))
	{
		GStrings.SetString("MUSIC_DOOM", newStr);
		good = true;
	}
	else do
	{
		str = EnglishStrings->MatchString(oldStr);
		if (str != NULL)
		{
			GStrings.SetString(str, newStr);
			EnglishStrings->SetString(str, "~~");	// set to something invalid so that it won't get found again by the next iteration or  by another replacement later
			good = true;
		}
	} 
	while (str != NULL);	// repeat search until the text can no longer be found

	if (!good)
	{
		DPrintf ("   (Unmatched)\n");
	}


donewithtext:
	if (newStr)
		delete[] newStr;
	if (oldStr)
		delete[] oldStr;

	// Fetch next identifier for main loop
	while ((result = GetLine ()) == 1)
		;

	return result;
}

static int PatchStrings (int dummy)
{
	int result;

	DPrintf ("[Strings]\n");

	while ((result = GetLine()) == 1)
	{
		FString holdstring;
		do
		{
			holdstring += skipwhite (Line2);
			holdstring.StripRight();
			if (holdstring.Len() > 0 && holdstring[holdstring.Len()-1] == '\\')
			{
				holdstring.Truncate((long)holdstring.Len()-1);
				Line2 = igets ();
			}
			else
			{
				Line2 = NULL;
			}
		} while (Line2 && *Line2);

		ReplaceSpecialChars (holdstring.LockBuffer());
		holdstring.UnlockBuffer();
		// [rc4l] uzdoom@8a98be00d with its follow-up uzdoom@95bed868d folded in: Boom calls the
		// red skull pickup message GOTREDSKULL, ZDoom calls it GOTREDSKUL. Rewriting through a
		// local keeps Line1 itself untouched, which is what the follow-up corrects.
		const char *ll = Line1;
		if (!stricmp(ll, "GOTREDSKULL")) ll = "GOTREDSKUL";
		GStrings.SetString (ll, holdstring);
		DPrintf ("%s set to:\n%s\n", Line1, holdstring.GetChars());
	}

	return result;
}

static int DoInclude (int dummy)
{
	char *data;
	int savedversion, savepversion, savepatchsize;
	char *savepatchfile, *savepatchpt, *savepatchname;

	if (including)
	{
		Printf ("Sorry, can't nest includes\n");
		return GetLine();
	}

	if (strnicmp (Line2, "notext", 6) == 0 && Line2[6] != 0 && isspace(Line2[6]))
	{
		includenotext = true;
		Line2 = skipwhite (Line2+7);
	}

	stripwhite (Line2);
	if (*Line2 == '\"')
	{
		data = ++Line2;
		while (*data && *data != '\"')
			data++;
		*data = 0;
	}

	if (*Line2 == 0)
	{
		Printf ("Include directive is missing filename\n");
	}
	else
	{
		data = Line2;
		DPrintf ("Including %s\n", data);
		savepatchname = PatchName;
		savepatchfile = PatchFile;
		savepatchpt = PatchPt;
		savepatchsize = PatchSize;
		savedversion = dversion;
		savepversion = pversion;
		including = true;

		// Try looking for the included file in the same directory
		// as the patch before looking in the current file.
		const char *lastSlash = savepatchname ? strrchr (savepatchname, '/') : NULL;
		char *path = data;

		if (lastSlash != NULL)
		{
			size_t pathlen = lastSlash - savepatchname + strlen (data) + 2;
			path = new char[pathlen];
			strncpy (path, savepatchname, (lastSlash - savepatchname) + 1);
			strcpy (path + (lastSlash - savepatchname) + 1, data);
			if (!FileExists (path))
			{
				delete[] path;
				path = data;
			}
		}

		D_LoadDehFile(path);

		if (data != path)
		{
			delete[] path;
		}

		DPrintf ("Done with include\n");
		PatchName = savepatchname;
		PatchFile = savepatchfile;
		PatchPt = savepatchpt;
		PatchSize = savepatchsize;
		dversion = savedversion;
		pversion = savepversion;
	}

	including = false;
	includenotext = false;
	return GetLine();
}

CVAR(Int, dehload, 0, CVAR_ARCHIVE)	// Autoloading of .DEH lumps is disabled by default.

// checks if lump is a .deh or .bex file. Only lumps in the root directory are considered valid.
static bool isDehFile(int lumpnum)
{
	const char* const fullName  = Wads.GetLumpFullName(lumpnum);
	const char* const extension = strrchr(fullName, '.');

	return NULL != extension && strchr(fullName, '/') == NULL
		&& (0 == stricmp(extension, ".deh") || 0 == stricmp(extension, ".bex"));
}

int D_LoadDehLumps()
{
	int lastlump = 0, lumpnum, count = 0;

	while ((lumpnum = Wads.FindLump("DEHACKED", &lastlump)) >= 0)
	{
		count += D_LoadDehLump(lumpnum);
	}

	if (0 == PatchSize && dehload > 0)
	{
		// No DEH/BEX patch is loaded yet, try to find lump(s) with specific extensions

		if (dehload == 1)	// load all .DEH lumps that are found.
		{
			for (lumpnum = 0, lastlump = Wads.GetNumLumps(); lumpnum < lastlump; ++lumpnum)
			{
				if (isDehFile(lumpnum))
				{
					count += D_LoadDehLump(lumpnum);
				}
			}
		}
		else 	// only load the last .DEH lump that is found.
		{
			for (lumpnum = Wads.GetNumLumps()-1; lumpnum >=0; --lumpnum)
			{
				if (isDehFile(lumpnum))
				{
					count += D_LoadDehLump(lumpnum);
					break;
				}
			}
		}
	}

	return count;
}

bool D_LoadDehLump(int lumpnum)
{
	PatchSize = Wads.LumpLength(lumpnum);

	PatchName = copystring(Wads.GetLumpFullPath(lumpnum));
	PatchFile = new char[PatchSize + 1];
	Wads.ReadLump(lumpnum, PatchFile);
	PatchFile[PatchSize] = '\0';		// terminate with a '\0' character
	return DoDehPatch();
}

// [TP]
TArray<FString> D_GetDehFileNames()
{
	TArray<FString> filenames;
	for ( unsigned int i = 0; i < g_LoadedDehFiles.Size( ); ++i )
		filenames.Push( ExtractFileBase( g_LoadedDehFiles[i], true ) );
	return filenames;
}

// [Zalewa]
const TArray<FString>& D_GetDehFiles( )
{
	return g_LoadedDehFiles;
}

bool D_LoadDehFile(const char *patchfile)
{
	FILE *deh;

	deh = fopen(patchfile, "rb");
	if (deh != NULL)
	{
		PatchSize = Q_filelength(deh);

		PatchName = copystring(patchfile);
		PatchFile = new char[PatchSize + 1];
		fread(PatchFile, 1, PatchSize, deh);
		fclose(deh);
		PatchFile[PatchSize] = '\0';		// terminate with a '\0' character
		// return DoDehPatch();
		bool result = DoDehPatch();

		// [TP] If the patching succeeded, write this patch down so we can broadcast it to the
		// launcher (and to "File|Join" in server console ~[Zalewa]).
		if ( result )
			g_LoadedDehFiles.Push( patchfile );

		return result;
	}
	else
	{
		// Couldn't find it in the filesystem; try from a lump instead.
		int lumpnum = Wads.CheckNumForFullName(patchfile, true);
		if (lumpnum < 0)
		{
			// Compatibility fallback. It's just here because
			// some WAD may need it. Should be deleted if it can
			// be confirmed that nothing uses this case.
			FString filebase(ExtractFileBase(patchfile));
			lumpnum = Wads.CheckNumForName(filebase);
		}
		if (lumpnum >= 0)
		{
			return D_LoadDehLump(lumpnum);
		}
	}
	Printf ("Could not open DeHackEd patch \"%s\"\n", patchfile);
	return false;
}

static bool DoDehPatch()
{
	Printf("Adding dehacked patch %s\n", PatchName);

	int cont;

	dversion = pversion = -1;
	cont = 0;
	if (0 == strncmp (PatchFile, "Patch File for DeHackEd v", 25))
	{
		if (PatchFile[25] < '3')
		{
			delete[] PatchName;
			delete[] PatchFile;
			Printf (PRINT_BOLD, "\"%s\" is an old and unsupported DeHackEd patch\n", PatchFile);
			return false;
		}
		// fix for broken WolfenDoom patches which contain \0 characters in some places.
		for (int i = 0; i < PatchSize; i++)
		{
			if (PatchFile[i] == 0) PatchFile[i] = ' ';	
		}

		PatchPt = strchr (PatchFile, '\n');
		while ((cont = GetLine()) == 1)
		{
				 CHECKKEY ("Doom version", dversion)
			else CHECKKEY ("Patch format", pversion)
		}
		if (!cont || dversion == -1 || pversion == -1)
		{
			delete[] PatchName;
			delete[] PatchFile;
			Printf (PRINT_BOLD, "\"%s\" is not a DeHackEd patch file\n", PatchFile);
			return false;
		}
	}
	else
	{
		DPrintf ("Patch does not have DeHackEd signature. Assuming .bex\n");
		dversion = 19;
		pversion = 6;
		PatchPt = PatchFile;
		while ((cont = GetLine()) == 1)
		{}
	}

	if (pversion != 6)
	{
		Printf ("DeHackEd patch version is %d.\nUnexpected results may occur.\n", pversion);
	}

	// [rc4l] Enable DSDHacked's unlimited thing/frame/sprite/sound numbering. It is a Patch-format-6
	// feature: the spec recommends "Doom version = 2021", but real MBF21/DSDHacked wads (e.g. Judgment:
	// version 21, format 6) don't always set it, and dsda-doom grows its tables on demand for any
	// format-6 patch. Compute from the ORIGINAL version/format, before the remap below. See
	// zx::mbf21::ComputeDsdHackedEnabled.
	// [Doruk-Aksoy] Sticky across patches as UZDoom's dsdhacked, since every patch's MBF21 arguments now resolve together in FinishDehPatch; a restart clears it.
	DsdHackedEnabled = DsdHackedEnabled || zx::mbf21::ComputeDsdHackedEnabled(dversion, pversion);

	if (dversion == 16)
		dversion = 0;
	else if (dversion == 17)
		dversion = 2;
	else if (dversion == 19)
		dversion = 3;
	else if (dversion == 20)
		dversion = 1;
	else if (dversion == 21)
		dversion = 4;
	else if (dversion == 2021)	// [rc4l] MBF21 patches identify themselves like this.
	{
		dversion = 3;	// [rc4l] DSDHacked enablement handled above via ComputeDsdHackedEnabled.
	}
	else
	{
		Printf ("Patch created with unknown DOOM version.\nAssuming version 1.9.\n");
		dversion = 3;
	}

	// [Doruk-Aksoy] uzdoom@f1017ef36: the tables load once for every patch and unload in FinishDehPatch, so a later patch keeps an earlier one's [SPRITES] and other changes.
	if (StateMap.Size() == 0 && !LoadDehSupp ())
	{
		Printf ("Could not load DEH support data\n");
		UnloadDehSupp ();
		delete[] PatchName;
		delete[] PatchFile;
		return false;
	}

	do
	{
		if (cont == 1)
		{
			Printf ("Key %s encountered out of context\n", Line1);
			cont = 0;
		}
		else if (cont == 2)
		{
			cont = HandleMode (Line1, atoi (Line2));
		}
	} while (cont);

	delete[] PatchName;
	delete[] PatchFile;
	Printf ("Patch installed\n");
	return true;
}

static inline bool CompareLabel (const char *want, const BYTE *have)
{
	return *(DWORD *)want == *(DWORD *)have;
}

static inline short GetWord (const BYTE *in)
{
	return (in[0] << 8) | (in[1]);
}

static short *GetWordSpace (void *in, size_t size)
{
	short *ptr;
	size_t i;

	ptr = (short *)in;

	for (i = 0; i < size; i++)
	{
		ptr[i] = GetWord ((BYTE *)in + i*2);
	}
	return ptr;
}

// [rc4l] Points every frame a patch gave a "Sprite number" at that sprite, now that all its [SPRITES] names are known.
static void RemapDehFrameSprites ()
{
	TMap<FState *, DehFrameSprite>::Iterator it(DehFrameSprites);
	TMap<FState *, DehFrameSprite>::Pair *pair;
	const zx::mbf21::DehNameAt patchName = [](unsigned i) { return (const char *)OrgSprNames[i].c; };
	const zx::mbf21::DehNameAt spriteName = [](unsigned i) { return (const char *)sprites[i].name; };

	while (it.NextPair(pair))
	{
		const DehFrameSprite &entry = pair->Value;
		int sprite = 0;
		switch (zx::mbf21::ComputeDehSpriteLookup(entry.dehSprite, OrgSprNames.Size(), patchName,
			sprites.Size(), spriteName, &sprite))
		{
		case zx::mbf21::DEHSPRITE_Found:
			pair->Key->sprite = (WORD)sprite;
			break;
		case zx::mbf21::DEHSPRITE_Undefined:
			Printf ("Frame %d: Sprite %d (%s) is undefined\n", entry.frameNum, entry.dehSprite, OrgSprNames[entry.dehSprite].c);
			break;
		case zx::mbf21::DEHSPRITE_OutOfRange:
			Printf ("Frame %d: Sprite %d out of range\n", entry.frameNum, entry.dehSprite);
			break;
		}
	}
	DehFrameSprites.Clear();
}

static void UnloadDehSupp ()
{
	// [Doruk-Aksoy] uzdoom@f1017ef36: once, from FinishDehPatch or a failed load, rather than after every patch.
	{
		RemapDehFrameSprites ();
		// Handle MBF params here, before the required arrays are cleared
		for (unsigned int i=0; i < MBFParamStates.Size(); i++)
		{
			SetDehParams(MBFParamStates[i].state, MBFParamStates[i].pointer);
		}
		MBFParamStates.Clear();
		MBFParamStates.ShrinkToFit();
		// [rc4l] Convert MBF21 codepointer Args into DECORATE parameters, likewise before the arrays
		// they read (states/sounds/things) are cleared.
		for (unsigned int i=0; i < MBF21ParamStates.Size(); i++)
		{
			SetMBF21Params(MBF21ParamStates[i].state, MBF21ParamStates[i].pointer);
		}
		MBF21ParamStates.Clear();
		MBF21ParamStates.ShrinkToFit();
		MBF21StateArgs.Clear();
		MBFCodePointers.Clear();
		MBFCodePointers.ShrinkToFit();
		// StateMap is not freed here, because if you load a second
		// dehacked patch through some means other than including it
		// in the first patch, it won't see the state information
		// that was altered by the first. So we need to keep the
		// StateMap around until all patches have been applied.
		Actions.Clear();
		Actions.ShrinkToFit();
		OrgHeights.Clear();
		OrgHeights.ShrinkToFit();
		CodePConv.Clear();
		CodePConv.ShrinkToFit();
		OrgSprNames.Clear();
		OrgSprNames.ShrinkToFit();
		SoundMap.Clear();
		SoundMap.ShrinkToFit();
		InfoNames.Clear();
		InfoNames.ShrinkToFit();
		BitNames.Clear();
		BitNames.ShrinkToFit();
		StyleNames.Clear();
		StyleNames.ShrinkToFit();
		AmmoNames.Clear();
		AmmoNames.ShrinkToFit();

		if (UnchangedSpriteNames != NULL)
		{
			delete[] UnchangedSpriteNames;
			UnchangedSpriteNames = NULL;
			NumUnchangedSprites = 0;
		}
		if (EnglishStrings != NULL)
		{
			delete EnglishStrings;
			EnglishStrings = NULL;
		}
	}
}

static bool LoadDehSupp ()
{
	try
	{
		// Make sure we only get the DEHSUPP lump from zdoom.pk3
		// User modifications are not supported!
		int lump = Wads.CheckNumForName("DEHSUPP");

		if (lump == -1)
		{
			return false;
		}

		if (Wads.GetLumpFile(lump) > 0)
		{
			Printf("Warning: DEHSUPP no longer supported. DEHACKED patch disabled.\n");
			return false;
		}
		bool gotnames = false;
		int i;



		if (EnglishStrings == NULL)
		{
			EnglishStrings = new FStringTable;
			EnglishStrings->LoadStrings (true);
		}

		if (UnchangedSpriteNames == NULL)
		{
			UnchangedSpriteNames = new char[sprites.Size()*4];
			NumUnchangedSprites = sprites.Size();
			for (i = 0; i < NumUnchangedSprites; ++i)
			{
				memcpy (UnchangedSpriteNames+i*4, &sprites[i].name, 4);
			}
		}

		FScanner sc;

		sc.OpenLumpNum(lump);
		sc.SetCMode(true);

		while (sc.GetString())
		{
			if (sc.Compare("ActionList"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					if (sc.Compare("NULL"))
					{
						Actions.Push(NULL);
					}
					else
					{
						// all relevant code pointers are either defined in AInventory 
						// or AActor so this will find all of them.
						FString name = "A_";
						// [Doruk-Aksoy] uzdoom@f72da434a: CPosAttack runs the variant with vanilla's fixed sound.
						if (sc.Compare("CPosAttack")) name << "CPosAttackDehacked";
						else name << sc.String;
						PSymbol *sym = RUNTIME_CLASS(AInventory)->Symbols.FindSymbol(name, true);
						if (sym == NULL || sym->SymbolType != SYM_ActionFunction)
						{
							sc.ScriptError("Unknown code pointer '%s'", sc.String);
						}
						else
						{
							FString &args = static_cast<PSymbolActionFunction*>(sym)->Arguments;
							if (args.Len()!=0 && (args[0]<'a' || args[0]>'z'))
							{
								sc.ScriptError("Incompatible code pointer '%s'", sc.String);
							}
						}
						Actions.Push(sym);
					}
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("OrgHeights"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetNumber();
					OrgHeights.Push(sc.Number);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("CodePConv"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetNumber();
					CodePConv.Push(sc.Number);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("OrgSprNames"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					DEHSprName s;
					// initialize with zeroes
					memset(&s, 0, sizeof(s));
					if (strlen(sc.String) ==4)
					{
						s.c[0] = sc.String[0];
						s.c[1] = sc.String[1];
						s.c[2] = sc.String[2];
						s.c[3] = sc.String[3];
						s.c[4] = 0;
					}
					else
					{
						sc.ScriptError("Invalid sprite name '%s' (must be 4 characters)", sc.String);
					}
					OrgSprNames.Push(s);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("StateMap"))
			{
				bool addit = StateMap.Size() == 0;

				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					StateMapper s;
					sc.MustGetString();

					const PClass *type = PClass::FindClass (sc.String);
					if (type == NULL)
					{
						sc.ScriptError ("Can't find type %s", sc.String);
					}
					else if (type->ActorInfo == NULL)
					{
						sc.ScriptError ("%s has no ActorInfo", sc.String);
					}

					sc.MustGetStringName(",");
					sc.MustGetString();
					s.State = type->ActorInfo->FindState(sc.String);
					if (s.State == NULL)
					{
						sc.ScriptError("Invalid state '%s' in '%s'", sc.String, type->TypeName.GetChars());
					}

					sc.MustGetStringName(",");
					sc.MustGetNumber();
					if (s.State == NULL || s.State + sc.Number > type->ActorInfo->OwnedStates + type->ActorInfo->NumOwnedStates)
					{
						sc.ScriptError("Invalid state range in '%s'", type->TypeName.GetChars());
					}
					AActor *def = GetDefaultByType(type);
					
					s.StateSpan = sc.Number;
					s.Owner = type;
					s.OwnerIsPickup = def != NULL && (def->flags & MF_SPECIAL) != 0;
					if (addit) StateMap.Push(s);

					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("SoundMap"))
			{
				TArray<FString> names;
				ReadDehSuppNames(sc, names);
				for (unsigned int n = 0; n < names.Size(); n++) SoundMap.Push(S_FindSound(names[n]));
			}
			else if (sc.Compare("InfoNames"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					const PClass *cls = PClass::FindClass(sc.String);
					if (cls == NULL)
					{
						sc.ScriptError("Unknown actor type '%s'", sc.String);
					}
					InfoNames.Push(cls);
					// [Doruk-Aksoy] uzdoom@cf74118d5: with a patch loaded, every DeHackEd thing slams back to idle as vanilla's did (only chargers read it).
					GetDefaultByType (cls)->flags8 |= MF8_RETARGETAFTERSLAM;
					cls->ActorInfo->DehackedThing = true;
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("ThingBits"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					BitName bit;
					sc.MustGetNumber();
					if (sc.Number < 0 || sc.Number > 31)
					{
						sc.ScriptError("Invalid bit value %d", sc.Number);
					}
					bit.Bit = sc.Number;
					sc.MustGetStringName(",");
					sc.MustGetNumber();
					if (sc.Number < 0 || sc.Number > 2)
					{
						sc.ScriptError("Invalid flag word %d", sc.Number);
					}
					bit.WhichFlags = sc.Number;
					sc.MustGetStringName(",");
					sc.MustGetString();
					strncpy(bit.Name, sc.String, 19);
					bit.Name[19]=0;
					BitNames.Push(bit);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("RenderStyles"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					StyleName style;
					sc.MustGetNumber();
					style.Num = sc.Number;
					sc.MustGetStringName(",");
					sc.MustGetString();
					strncpy(style.Name, sc.String, 19);
					style.Name[19]=0;
					StyleNames.Push(style);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("AmmoNames"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					if (sc.Compare("NULL"))
					{
						AmmoNames.Push(NULL);
					}
					else
					{
						const PClass *cls = PClass::FindClass(sc.String);
						if (cls == NULL || cls->ParentClass != RUNTIME_CLASS(AAmmo))
						{
							sc.ScriptError("Unknown ammo type '%s'", sc.String);
						}
						AmmoNames.Push(cls);
					}
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("WeaponNames"))
			{
				WeaponNames.Clear();	// This won't be cleared by UnloadDEHSupp so we need to do it here explicitly
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					const PClass *cls = PClass::FindClass(sc.String);
					if (cls == NULL || !cls->IsDescendantOf(RUNTIME_CLASS(AWeapon)))
					{
						sc.ScriptError("Unknown weapon type '%s'", sc.String);
					}
					WeaponNames.Push(cls);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else if (sc.Compare("Aliases"))
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					CodePointerAlias temp;
					sc.MustGetString();
					strncpy(temp.alias, sc.String, 19);
					temp.alias[19]=0;
					sc.MustGetStringName(",");
					sc.MustGetString();
					strncpy(temp.name, sc.String, 19);
					temp.name[19]=0;
					sc.MustGetStringName(",");
					sc.MustGetNumber();
					temp.params = sc.Number;
					MBFCodePointers.Push(temp);
					if (sc.CheckString("}")) break;
					sc.MustGetStringName(",");
				}
			}
			else
			{
				sc.ScriptError("Unknown section '%s'", sc.String);
			}

			sc.MustGetStringName(";");
		}

		// [rc4l] DEHEXTRA requires its extra frames to loop back to themselves by default, which
		// DECORATE can't express, so fix up the DehExtraStates pool here after it's loaded.
		{
			const PClass *pool = PClass::FindClass("DehExtraStates");
			if (pool != NULL && pool->ActorInfo != NULL)
			{
				FState *states = pool->ActorInfo->OwnedStates;
				for (int i = 0; i < pool->ActorInfo->NumOwnedStates; ++i)
					states[i].NextState = &states[i];
			}
		}
		return true;
	}
	catch(CRecoverableError &err)
	{
		// Don't abort if DEHSUPP loading fails.
		// Just print the message and continue.
		Printf("%s\n", err.GetMessage());
		return false;
	}
}

void FinishDehPatch ()
{
	unsigned int touchedIndex;

	for (touchedIndex = 0; touchedIndex < TouchedActors.Size(); ++touchedIndex)
	{
		PClass *type = TouchedActors[touchedIndex];
		AActor *defaults1 = GetDefaultByType (type);
		if (!(defaults1->flags & MF_SPECIAL))
		{ // We only need to do this for pickups
			continue;
		}

		// [Doruk-Aksoy] An item re-skinned as an engine item, as Legacy of Rust's plasma rifle is the Incinerator, is replaced by it, so the two never both exist.
		const PClass *standIn = DEH_StandIn (type);
		if (standIn != NULL)
		{
			type->ActorInfo->Replacement = standIn->ActorInfo;
			standIn->ActorInfo->Replacee = type->ActorInfo;
			DPrintf ("%s replaces %s\n", standIn->TypeName.GetChars(), type->TypeName.GetChars());
			continue;
		}

		// Create a new class that will serve as the actual pickup
		char typeNameBuilder[32];
		// [Doruk-Aksoy] uzdoom@d819aafcf3: a name a mod's class holds is skipped, stepping past every touched index so saved names stay as they were.
		unsigned int nameIndex = touchedIndex;
		mysnprintf (typeNameBuilder, countof(typeNameBuilder), "DehackedPickup%u", nameIndex);
		while (PClass::FindClass (typeNameBuilder) != NULL)
		{
			nameIndex += TouchedActors.Size();
			mysnprintf (typeNameBuilder, countof(typeNameBuilder), "DehackedPickup%u", nameIndex);
		}
		PClass *subclass = RUNTIME_CLASS(ADehackedPickup)->CreateDerivedClass
			(typeNameBuilder, sizeof(ADehackedPickup));
		AActor *defaults2 = GetDefaultByType (subclass);
		defaults2->CopyClassDefaults (defaults1);
		subclass->ActorInfo->Fields = type->ActorInfo->Fields;	// [Doruk-Aksoy] And the class values its actors read (features/actor-layout).

		// Make a copy of the replaced class's state labels 
		FStateDefinitions statedef;
		statedef.MakeStateDefines(type);

		if (!type->IsDescendantOf(RUNTIME_CLASS(AInventory)))
		{
			// If this is a hacked non-inventory item we must also copy AInventory's special states
			statedef.AddStateDefines(RUNTIME_CLASS(AInventory)->ActorInfo->StateList);
		}
		statedef.InstallStates(subclass->ActorInfo, defaults2);

		// Use the DECORATE replacement feature to redirect all spawns
		// of the original class to the new one.
		FActorInfo *old_replacement = type->ActorInfo->Replacement;

		type->ActorInfo->Replacement = subclass->ActorInfo;
		subclass->ActorInfo->Replacee = type->ActorInfo;
		// If this actor was already replaced by another actor, copy that
		// replacement over to this item.
		if (old_replacement != NULL)
		{
			subclass->ActorInfo->Replacement = old_replacement;
		}

		DPrintf ("%s replaces %s\n", subclass->TypeName.GetChars(), type->TypeName.GetChars());
	}

	DehGivenPickupMessages.Clear();
	// [Doruk-Aksoy] uzdoom@f1017ef36: every patch's MBF parameters and sprite names resolved, and the tables freed, once all patches are in.
	UnloadDehSupp ();

	// [Doruk-Aksoy] The frames by number, from StateMap's spans and DSDHacked's own, before StateMap goes.
	DehFrames.Clear();
	DehFrameNumbers.Clear();
	if (StateMap.Size() > 0)
	{
		int number = 1;
		for (unsigned int i = 0; i < StateMap.Size(); ++i)
		{
			for (int k = 0; k < StateMap[i].StateSpan; ++k, ++number)
			{
				if (StateMap[i].State == NULL)
					continue;
				DehFrames[number] = StateMap[i].State + k;
				DehFrameNumbers[StateMap[i].State + k] = number;
			}
		}
	}
	{
		TMap<int, FState *>::Iterator it(DsdStates);
		TMap<int, FState *>::Pair *pair;
		while (it.NextPair(pair))
		{
			DehFrames[pair->Key] = pair->Value;
			DehFrameNumbers[pair->Value] = pair->Key;
		}
	}

	// Now that all Dehacked patches have been processed, it's okay to free StateMap.
	StateMap.Clear();
	StateMap.ShrinkToFit();
	TouchedActors.Clear();
	TouchedActors.ShrinkToFit();

	// Now it gets nasty: We have to fiddle around with the weapons' ammo use info to make Doom's original
	// ammo consumption work as intended.

	for(unsigned i = 0; i < WeaponNames.Size(); i++)
	{
		AWeapon *weap = (AWeapon*)GetDefaultByType(WeaponNames[i]);
		bool found = false;
		if (weap->flags6 & MF6_INTRYMOVE)
		{
			// Weapon sets an explicit amount of ammo to use so we won't need any special processing here
			weap->flags6 &= ~MF6_INTRYMOVE;
		}
		else
		{
			weap->WeaponFlags |= WIF_DEHAMMO;
			// to allow proper checks in CheckAmmo we have to find the first attack pointer in the Fire sequence
			// and set its default ammo use as the weapon's AmmoUse1.
			// [Doruk-Aksoy] uzdoom@1c4d48f5f: MBF21's A_ConsumeAmmo keeps the class's own, which zeroing first lost (free fire).
			int kind = zx::mbf21::kFireNone, attackUse = 0;

			TMap<FState*, bool> StateVisited;

			FState *state = WeaponNames[i]->ActorInfo->FindState(NAME_Fire);
			while (state != NULL)
			{
				bool *check = StateVisited.CheckKey(state);
				if (check != NULL && *check)
				{
					break;	// State has already been checked so we reached a loop
				}
				StateVisited[state] = true;
				if (state->ActionFunc == AFP_A_ConsumeAmmo)
				{
					kind = zx::mbf21::kFireConsumeAmmo;
					break;
				}
				for(unsigned j = 0; AmmoPerAttacks[j].func != NULL; j++)
				{
					if (state->ActionFunc == AmmoPerAttacks[j].func)
					{
						found = true;
						kind = zx::mbf21::kFireAttack;
						attackUse = AmmoPerAttacks[j].ammocount;
						break;
					}
				}
				if (found) break;
				state = state->GetNextState();
			}
			weap->AmmoUse1 = zx::mbf21::ComputeDehAmmoUse (kind, weap->AmmoUse1, attackUse, deh.BFGCells);
		}
	}
	WeaponNames.Clear();
	WeaponNames.ShrinkToFit();
}

void ModifyDropAmount(AInventory *inv, int dropamount);

bool ADehackedPickup::TryPickup (AActor *&toucher)
{
	const PClass *type = DetermineType ();
	if (type == NULL)
	{
		return false;
	}
	RealPickup = static_cast<AInventory *>(Spawn (type, x, y, z, NO_REPLACE));
	if (RealPickup != NULL)
	{
		// The internally spawned item should never count towards statistics.
		RealPickup->ClearCounters();
		if (!(flags & MF_DROPPED))
		{
			RealPickup->flags &= ~MF_DROPPED;
		}
		// If this item has been dropped by a monster the
		// amount of ammo this gives must be adjusted.
		if (droppedbymonster)
		{
			ModifyDropAmount(RealPickup, 0);
		}
		if (!RealPickup->CallTryPickup (toucher))
		{
			RealPickup->Destroy ();
			RealPickup = NULL;
			return false;
		}

		// [BC] Tell the client that he successfully picked up the item.
		if (( NETWORK_GetState( ) == NETSTATE_SERVER ) &&
			( toucher->player ))
		{
			// [BB] Since SERVERCOMMANDS_GiveInventory overwrites the RealPickup amount
			// of the client with RealPickup->Amount, we have have to set this to the
			// correct amount the player has.
			AInventory *pInventory = NULL;
			if ( toucher->player->mo )
				pInventory = toucher->player->mo->FindInventory( type );

			if ( pInventory != NULL )
				RealPickup->Amount = pInventory->Amount;

			SERVERCOMMANDS_GiveInventory( ULONG( toucher->player - players ), RealPickup );

			if (( ItemFlags & IF_QUIET ) == false )
				SERVERCOMMANDS_DoInventoryPickup( ULONG( toucher->player - players ), RealPickup->GetClass( )->TypeName.GetChars( ), RealPickup->PickupMessage( ));
		}

		GoAwayAndDie ();
		return true;
	}
	return false;
}

const char *ADehackedPickup::PickupMessage ()
{
	return RealPickup->PickupMessage ();
}

bool ADehackedPickup::ShouldStay ()
{
	return RealPickup->ShouldStay ();
}

bool ADehackedPickup::ShouldRespawn ()
{
	return RealPickup->ShouldRespawn ();
}

void ADehackedPickup::PlayPickupSound (AActor *toucher)
{
	RealPickup->PlayPickupSound (toucher);
}

void ADehackedPickup::DoPickupSpecial (AActor *toucher)
{
	Super::DoPickupSpecial (toucher);
	// If the real pickup hasn't joined the toucher's inventory, make sure it
	// doesn't stick around.
	if (RealPickup->Owner != toucher)
	{
		RealPickup->Destroy ();
	}
	RealPickup = NULL;
}

void ADehackedPickup::Destroy ()
{
	if (RealPickup != NULL)
	{
		RealPickup->Destroy ();
		RealPickup = NULL;
	}
	Super::Destroy ();
}

const PClass *ADehackedPickup::DetermineType ()
{
	// Look at the actor's current sprite to determine what kind of
	// item to pretend to me.
	int min = 0;
	int max = countof(DehSpriteMappings) - 1;

	while (min <= max)
	{
		int mid = (min + max) / 2;
		int lex = memcmp (DehSpriteMappings[mid].Sprite, sprites[sprite].name, 4);
		if (lex == 0)
		{
			return PClass::FindClass (DehSpriteMappings[mid].ClassName);
		}
		else if (lex < 0)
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

void ADehackedPickup::Serialize(FArchive &arc)
{
	Super::Serialize(arc);
	arc << droppedbymonster;
}

AInventory* ADehackedPickup::GetRealPickup() // [RK] Returns the real pickup of the DEHACKED item.
{
		return RealPickup;
}
int DEH_FrameNumber (const FState *state)
{
	const int *number = DehFrameNumbers.CheckKey (state);
	return number != NULL ? *number : -1;
}

FState *DEH_FrameByNumber (int number)
{
	FState **state = DehFrames.CheckKey (number);
	return state != NULL ? *state : NULL;
}

// [Doruk-Aksoy] Dev tool: the console player's weapon and flash layers by DeHackEd frame number (-1 for one no patch numbers, none for an empty layer).
DIAG_ONLY_CCMD (fua_dev_dehframes)
{
	if (consoleplayer < 0 || consoleplayer >= MAXPLAYERS || players[consoleplayer].mo == NULL)
		return;
	player_t &player = players[consoleplayer];
	const FState *layers[2] = { player.psprites[ps_weapon].state, player.psprites[ps_flash].state };
	FString shown[2];
	for (int i = 0; i < 2; ++i)
	{
		if (layers[i] != NULL)
			shown[i].Format ("%d", DEH_FrameNumber (layers[i]));
		else
			shown[i] = "none";
	}
	Printf ("dehframes weapon %s flash %s\n", shown[0].GetChars (), shown[1].GetChars ());
}

void DEH_ClearDsdTables ()
{
	// [Doruk-Aksoy] The frames were allocated one by one and point into class states the restart frees, so they go too.
	TMap<int, FState *>::Iterator it (DsdStates);
	TMap<int, FState *>::Pair *pair;
	while (it.NextPair (pair))
		delete pair->Value;
	DsdStates.Clear ();
	DsdActors.Clear ();
	DsdHackedEnabled = false;
	DehFrames.Clear ();
	DehFrameNumbers.Clear ();
}
