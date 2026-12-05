/*
** g_doomedmap.cpp
**
**---------------------------------------------------------------------------
** Copyright 1998-2015 Randy Heit
** Copyright 2015 Christoph Oelckers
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
**
*/

#include "info.h"
#include "p_lnspec.h"
#include "m_fixed.h"
#include "c_dispatch.h"
#include "templates.h"
#include "cmdlib.h"
#include "g_level.h"

// [rc4l] uzdoom@ccd9fb9c2 moved FDoomEdMap here out of info.cpp; uzdoom@15dbbc913 then turned it
// into a TMap of FDoomEdEntry and made MAPINFO able to define editor numbers. A DECORATE doomed
// number still overrides the MAPINFO one, which is what keeps Zandronum's own actors working.
#include "v_text.h"
#include "i_system.h"
#include "features/mapinfo-mapthings/computation/mapthings_compute.h"

#include <string>
#include <cstring>
#include <vector>

// [rc4l] uzdoom@9e5bf3812 -- the names MAPINFO uses for the special mapthings; the index into
// this table plus one is the ESpecialMapthings code.
const char *SpecialMapthingNames[] = {
	"$Player1Start",
	"$Player2Start",
	"$Player3Start",
	"$Player4Start",
	"$Player5Start",
	"$Player6Start",
	"$Player7Start",
	"$Player8Start",
	"$DeathmatchStart",
	"$SSeqOverride",
	"$PolyAnchor",
	"$PolySpawn",
	"$PolySpawnCrush",
	"$PolySpawnHurt",
	"$SlopeFloorPointLine",
	"$SlopeCeilingPointLine",
	"$SetFloorSlope",
	"$SetCeilingSlope",
	"$VavoomFloor",
	"$VavoomCeiling",
	"$CopyFloorPlane",
	"$CopyCeilingPlane",
	"$VertexFloorZ",
	"$VertexCeilingZ",
	// [rc4l] FScanner::MatchString walks this until it hits a NULL, so the sentinel is required.
	// Upstream has never had one -- it reads past the array there, which happens not to bite them.
	NULL
};

//==========================================================================
//
// Stuff that's only valid during definition time
//
//==========================================================================

struct MapinfoEdMapItem
{
	FName classname;	// DECORATE is read after MAPINFO so we do not have the actual classes available here yet.
	short special;
	int argsdefined;	// [Doruk-Aksoy] how many args replace the map thing's, as UZDoom counts them
	bool noskillflags;
	int args[5];
	// These are for error reporting. We must store the file information because it's no longer available when these items get resolved.
	FString filename;
	int linenum;
};

typedef TMap<int, MapinfoEdMapItem> IdMap;

static IdMap DoomEdFromMapinfo;

//==========================================================================
//
//
//==========================================================================

FDoomEdMap DoomEdMap;

static int STACK_ARGS sortnums (const void *a, const void *b)
{
	return (*(const FDoomEdMap::Pair**)a)->Key - (*(const FDoomEdMap::Pair**)b)->Key;
}

CCMD (dumpmapthings)
{
	TArray<FDoomEdMap::Pair*> infos(DoomEdMap.CountUsed());
	FDoomEdMap::Iterator it(DoomEdMap);
	FDoomEdMap::Pair *pair;

	while (it.NextPair(pair))
	{
		infos.Push(pair);
	}

	if (infos.Size () == 0)
	{
		Printf ("No map things registered\n");
	}
	else
	{
		qsort (&infos[0], infos.Size (), sizeof(FDoomEdMap::Pair*), sortnums);

		for (unsigned i = 0; i < infos.Size (); ++i)
		{
			// [rc4l] uzdoom@4f7ec3ad8 -- a MAPINFO entry can name a special rather than a class, so
			// Type is legitimately NULL now and dereferencing it here crashed the command outright.
			if (infos[i]->Value.Type != NULL)
			{
				Printf("%6d %s\n", infos[i]->Key, infos[i]->Value.Type->TypeName.GetChars());
			}
			else if (infos[i]->Value.Special > 0)
			{
				Printf("%6d %s\n", infos[i]->Key, SpecialMapthingNames[infos[i]->Value.Special - 1]);
			}
			else
			{
				Printf("%6d none\n", infos[i]->Key);
			}
		}
	}
}


void FMapInfoParser::ParseDoomEdNums()
{
	TMap<int, bool> defined;
	int error = 0;

	MapinfoEdMapItem editem;

	editem.filename = sc.ScriptName;

	// [rc4l] uzdoom@9e5bf3812 switched this from MustGetStringName("{") to ParseOpenBrace, which
	// also puts the scanner in C mode. That matters: without it "AmbientSound," scans as a single
	// token and every entry carrying arguments desynchronises the stream.
	ParseOpenBrace();
	while (true)
	{
		if (sc.CheckString("}")) return;
		else if (sc.CheckNumber())
		{
			int ednum = sc.Number;
			sc.MustGetStringName("=");
			sc.MustGetString();

			bool *def = defined.CheckKey(ednum);
			if (def != NULL)
			{
				sc.ScriptMessage("Editor Number %d defined more than once", ednum);
				error++;
			}
			defined[ednum] = true;
			if (sc.String[0] == '$')
			{
				editem.classname = NAME_None;
				editem.special = sc.MustMatchString(SpecialMapthingNames) + 1;
			}
			else
			{
				editem.classname = sc.String;
				editem.special = -1;
			}
			editem.linenum = sc.Line;

			// [Doruk-Aksoy] The comma-separated items after the class, read by ComputeDoomEdTail as UZDoom reads them (features/mapinfo-mapthings).
			std::vector<zx::mapthings::Token> tokens;
			while (sc.CheckString(","))
			{
				if (sc.CheckNumber()) tokens.push_back(zx::mapthings::Token{ true, sc.Number, std::string() });
				else
				{
					sc.MustGetString();
					tokens.push_back(zx::mapthings::Token{ false, 0, std::string(sc.String) });
				}
			}
			const zx::mapthings::Tail tail = zx::mapthings::ComputeDoomEdTail(tokens);
			if (!tail.error.empty())
			{
				sc.ScriptMessage("%s for Editor Number %d", tail.error.c_str(), ednum);
				error++;
			}
			memcpy(editem.args, tail.args, sizeof(editem.args));
			editem.argsdefined = tail.argsDefined;
			editem.noskillflags = tail.noSkillFlags;
			// mark args as used - if this is done we need to prevent assignment of map args in P_SpawnMapThing.
			if (tail.argsDefined > 0 && editem.special < 0) editem.special = 0;
			if (!tail.specialName.empty())
			{
				int minargs = 0;
				int maxargs = 5;
				editem.special = P_FindLineSpecial(tail.specialName.c_str(), &minargs, &maxargs);
				if (editem.special == 0 || minargs == -1)
				{
					sc.ScriptMessage("Invalid special %s for Editor Number %d", tail.specialName.c_str(), ednum);
					error++;
				}
				else if (tail.argCount < minargs || tail.argCount > maxargs)
				{
					sc.ScriptMessage("Incorrect number of args for special %s, min = %d, max = %d, found = %d", tail.specialName.c_str(), minargs, maxargs, tail.argCount);
					error++;
				}
			}
			DoomEdFromMapinfo.Insert(ednum, editem);
		}
		else
		{
			sc.ScriptError("Number expected");
		}
	}
	if (error > 0)
	{
		sc.ScriptError("%d errors encountered in DoomEdNum definition", error);
	}
}

void InitActorNumsFromMapinfo()
{
	DoomEdMap.Clear();
	IdMap::Iterator it(DoomEdFromMapinfo);
	IdMap::Pair *pair;
	int error = 0;

	while (it.NextPair(pair))
	{
		const PClass *cls = NULL;
		if (pair->Value.classname != NAME_None)
		{
			cls = PClass::FindClass(pair->Value.classname);
			if (cls == NULL)
			{
				Printf(TEXTCOLOR_RED "Script error, \"%s\" line %d:\nUnknown actor class %s\n",
					pair->Value.filename.GetChars(), pair->Value.linenum, pair->Value.classname.GetChars());
				error++;
			}
		}
		FDoomEdEntry ent;
		ent.Type = cls;
		ent.Special = pair->Value.special;
		ent.ArgsDefined = pair->Value.argsdefined;
		ent.NoSkillFlags = pair->Value.noskillflags;
		memcpy(ent.Args, pair->Value.args, sizeof(ent.Args));
		DoomEdMap.Insert(pair->Key, ent);
	}
	if (error > 0)
	{
		I_Error("%d unknown actor classes found", error);
	}
	DoomEdFromMapinfo.Clear();	// we do not need this any longer
}
