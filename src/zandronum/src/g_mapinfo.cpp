/*
** g_level.cpp
** Parses MAPINFO
**
**---------------------------------------------------------------------------
** Copyright 1998-2006 Randy Heit
** Copyright 2009 Christoph Oelckers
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

#include <assert.h>
#include <cstddef>	// [rc4l] size_t for the COMPLVL lump length
#include <cstring>	// [Doruk-Aksoy] strlen for the default levelnums
#include "templates.h"
#include "g_level.h"
#include "sc_man.h"
#include "w_wad.h"
#include "cmdlib.h"
#include "v_video.h"
#include "p_lnspec.h"
#include "p_setup.h"
#include "i_system.h"
#include "gi.h"
#include "gstrings.h"
#include "farchive.h"
#include "p_acs.h"
#include "doomstat.h"
#include "d_player.h"
#include "autosegs.h"
#include "version.h"
#include "v_text.h"
// [AK] New #includes.
#include "campaign.h"
#include "c_cvars.h"
#include "features/event-scripts/eventscripts.h"
#include "features/monster-stairs/monsterstairs.h"	// [Doruk-Aksoy] ResetGameInfo
#include "computation/musicspec_compute.h"	// [rc4l] ComputeMusicSpec
#include "features/acs-handles/acshandles.h"	// [Doruk-Aksoy] ReleaseParked
#include "network.h"	// [Doruk-Aksoy] NETWORK_AddLumpForAuthentication
#include "features/mapinfo-auth/computation/mapinfoauth_compute.h"	// [Doruk-Aksoy] ComputeIncludeCompared
#include "features/umapinfo/umapinfo.h"	// [rc4l] ParseUMapInfo, CommitUMapInfo
#include "features/umapinfo/computation/umapinfo_compute.h"	// [rc4l] ComputeUMapLumpUsed
#include "features/mapinfo-id24-interlevel/computation/interlevel_compute.h"	// [Doruk-Aksoy] ComputeId24LevelNum
#include "features/mbf21/computation/complvl_compute.h"	// [rc4l] ComputeComplevel
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] startup step timing
#include "features/materials/materials.h"	// [Doruk-Aksoy] LoadTranslationReference

TArray<cluster_info_t> wadclusterinfos;
TArray<level_info_t> wadlevelinfos;

level_info_t TheDefaultLevelInfo;
static cluster_info_t TheDefaultClusterInfo;

TArray<FEpisode> AllEpisodes;

extern TMap<int, FString> HexenMusic;

//==========================================================================
//
//
//==========================================================================

static int FindWadLevelInfo (const char *name)
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
	{
		if (!wadlevelinfos[i].MapName.CompareNoCase(name))
			return i;
	}
	return -1;
}

//==========================================================================
//
//
//==========================================================================

level_info_t *FindLevelInfo (const char *mapname, bool allowdefault)
{
	int i;

	if ((i = FindWadLevelInfo (mapname)) > -1)
	{
		return &wadlevelinfos[i];
	}
	else if (allowdefault)
	{
		if (TheDefaultLevelInfo.LevelName.IsEmpty())
		{
			TheDefaultLevelInfo.SkyPic2 = TheDefaultLevelInfo.SkyPic1 = "SKY1";
			TheDefaultLevelInfo.LevelName = "Unnamed";
		}
		return &TheDefaultLevelInfo;
	}
	return NULL;
}
//==========================================================================
//
// [RC] Finds a level given its name.
// Like FindLevelInfo but returns NULL if the level wasn't found.
//
//==========================================================================

level_info_t *FindLevelByName( const char *mapname )
{
	int i = FindWadLevelInfo( mapname );
	if ( i > -1 )
		return &wadlevelinfos[i];
	else
		return NULL;
}

//==========================================================================
//
//
//==========================================================================

level_info_t *FindLevelByNum (int num)
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
		if (wadlevelinfos[i].levelnum == num)
			return &wadlevelinfos[i];

	return NULL;
}

// [Doruk-Aksoy] uzdoom@e88d91289: whether any secret map was visited, for ID24 interlevels.
bool SecretLevelVisited()
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
		if ((wadlevelinfos[i].flags3 & LEVEL3_SECRET) && (wadlevelinfos[i].flags & LEVEL_VISITED))
			return true;
	return false;
}


//==========================================================================
//
//
//==========================================================================

static level_info_t *FindLevelByWarpTrans (int num)
{
	for (unsigned i = wadlevelinfos.Size(); i-- != 0; )
		if (wadlevelinfos[i].WarpTrans == num)
			return &wadlevelinfos[i];

	return NULL;
}

//==========================================================================
//
//
//==========================================================================

bool CheckWarpTransMap (FString &mapname, bool substitute)
{
	if (mapname[0] == '&' && (mapname[1] & 0xDF) == 'W' &&
		(mapname[2] & 0xDF) == 'T' && mapname[3] == '@')
	{
		level_info_t *lev = FindLevelByWarpTrans (atoi (&mapname[4]));
		if (lev != NULL)
		{
			mapname = lev->MapName;
			return true;
		}
		else if (substitute)
		{
			char a = mapname[4], b = mapname[5];
			mapname = "MAP";
			mapname << a << b;
		}
	}
	return false;
}

//==========================================================================
//
//
//==========================================================================

static int FindWadClusterInfo (int cluster)
{
	for (unsigned int i = 0; i < wadclusterinfos.Size(); i++)
		if (wadclusterinfos[i].cluster == cluster)
			return i;
		
	return -1;
}

//==========================================================================
//
//
//==========================================================================

cluster_info_t *FindClusterInfo (int cluster)
{
	int i;

	if ((i = FindWadClusterInfo (cluster)) > -1)
		return &wadclusterinfos[i];
	else
		return &TheDefaultClusterInfo;
}

//==========================================================================
//
//
//==========================================================================

void G_ClearSnapshots (void)
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
	{
		wadlevelinfos[i].ClearSnapshot();
	}
	// Since strings are only locked when snapshotting a level, unlock them
	// all now, since we got rid of all the snapshots that cared about them.
	GlobalACSStrings.UnlockAll();
	// [Doruk-Aksoy] features/acs-handles: so are the handles the hub's maps kept for their actors.
	zx::acshandles::ReleaseParked();
}

//==========================================================================
//
// Remove any existing defereds
//
//==========================================================================

void P_RemoveDefereds (void)
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
	{
		wadlevelinfos[i].ClearDefered();
	}
}


//==========================================================================
//
//
//==========================================================================

void level_info_t::Reset()
{
	MapName = "";
	MapBackground = "";
	levelnum = 0;
	id24_levelnum = 0;	// [Doruk-Aksoy]
	NextMapFinale = NAME_None;	// [Doruk-Aksoy]
	PName = "";
	NextMap = "";
	NextSecretMap = "";
	SkyPic1 = SkyPic2 = "-NOFLAT-";
	cluster = 0;
	partime = 0;
	sucktime = 0;
	flags = 0;
	flags3 = 0;	// [rc4l]
	if (gameinfo.gametype == GAME_Hexen)
		flags2 = 0;
	else
		flags2 = LEVEL2_LAXMONSTERACTIVATION;
	// [BB]
	flagsZA = 0;
	Music = "";
	LevelName = "";
	AuthorName = "";
	FadeTable = "COLORMAP";
	WallHorizLight = -8;
	WallVertLight = +8;
	F1Pic = "";
	musicorder = 0;
	snapshot = NULL;
	snapshotVer = 0;
	defered = 0;
	skyspeed1 = skyspeed2 = 0.f;
	fadeto = 0;
	outsidefog = 0xff000000;
	cdtrack = 0;
	cdid = 0;
	gravity = 0.f;
	aircontrol = 0.f;
	WarpTrans = 0;
	airsupply = 20;
	compatflags = compatflags2 = 0;
	compatmask = compatmask2 = 0;
	Translator = "";
	RedirectType = 0;
	RedirectMapName = "";
	RedirectCVAR = 0;
	RedirectCVARMap = "";
	fua_monsterStairs = zx::monsterstairs::Setting::Unset;	// [Doruk-Aksoy] features/monster-stairs
	fua_smartChase = zx::smartchase::Who::Unset;	// [Doruk-Aksoy] features/smart-chase
	EnterPic = "";
	ExitPic = "";
	EnterAnim = "";	// [Doruk-Aksoy]
	ExitAnim = "";
	InterMusic = "";
	intermusicorder = 0;
	SoundInfo = "";
	// [AK] By default, the map can be played in any game mode.
	GameMode = NUM_GAMEMODES;
	// [rc4l] Ported from zandronum@59b494f63d585a9c5067c77ff228bb7fe2994cc0: Skulltag's own winner and loser pictures and music unless MAPINFO names others.
	WinnerPic = "WINERPIC";
	LoserPic = "LOSERPIC";
	WinnerMusic = "d_stwin";
	LoserMusic = "d_stlose";
	winnermusicorder = 0;
	losermusicorder = 0;
	SndSeq = "";
	LightningSound = "";
	HazardColor = -1;
	HazardFlash = -1;
	ExitMapTexts.Clear();
	MapLabel = "";
	BorderTexture = "";
	teamdamage = 0.f;
	specialactions.Clear();
	DefaultEnvironment = 0;
	PrecacheSounds.Clear();
	ACSLibraries.Clear();
	PrecacheClasses.Clear();
	PrecacheTextures.Clear();
	MapInterMusic.Clear();
}


//==========================================================================
//
//
//==========================================================================

FString level_info_t::LookupLevelName()
{
	if (flags & LEVEL_LOOKUPLEVELNAME)
	{
		const char *thename;
		const char *lookedup;

		lookedup = GStrings[LevelName];
		if (lookedup == NULL)
		{
			thename = LevelName;
		}
		else
		{
			char checkstring[32];

			// Strip out the header from the localized string
			if (MapName.Len() > 3 && MapName[0] == 'E' && MapName[2] == 'M')
			{
				mysnprintf (checkstring, countof(checkstring), "%s: ", MapName.GetChars());
			}
			else if (MapName.Len() > 3 && MapName[0] == 'M' && MapName[1] == 'A' && MapName[2] == 'P')
			{
				mysnprintf (checkstring, countof(checkstring), "%d: ", atoi(&MapName[3]));
			}
			else if (MapName.Len() > 5 && MapName[0] == 'L' && MapName[1] == 'E' && MapName[2] == 'V' && MapName[3] == 'E' && MapName[4] == 'L')
			{
				mysnprintf (checkstring, countof(checkstring), "%d: ", atoi(&MapName[5]));
			}
			else
			{
				checkstring[0] = '\0';
			}
			thename = strstr (lookedup, checkstring);
			if (thename == NULL)
			{
				thename = lookedup;
			}
			else
			{
				thename += strlen (checkstring);
			}
		}
		return thename;
	}
	else return LevelName;
}


//==========================================================================
//
//
//==========================================================================

void level_info_t::ClearSnapshot()
{
	if (snapshot != NULL) delete snapshot;
	snapshot = NULL;
}

//==========================================================================
//
//
//==========================================================================

void level_info_t::ClearDefered()
{
	acsdefered_t *def = defered;
	while (def)
	{
		acsdefered_t *next = def->next;
		delete def;
		def = next;
	}
	defered = NULL;
}

//==========================================================================
//
//
//==========================================================================

level_info_t *level_info_t::CheckLevelRedirect ()
{
	if (RedirectType != NAME_None)
	{
		const PClass *type = PClass::FindClass(RedirectType);
		if (type != NULL)
		{
			for (int i = 0; i < MAXPLAYERS; ++i)
			{
				if (playeringame[i] && players[i].mo->FindInventory (type))
				{
					// check for actual presence of the map.
					if (P_CheckMapData(RedirectMapName))
					{
						return FindLevelInfo(RedirectMapName);
					}
					break;
				}
			}
		}
	}
	// [ZandroX] cvar_redirect: redirect if the named CVAR is non-zero.
	// Ported from uzdoom@04ea28def.
	if (RedirectCVAR != NAME_None)
	{
		FBaseCVar *cvar = FindCVar(RedirectCVAR, NULL);
		if (cvar != NULL)
		{
			UCVarValue val = cvar->GetGenericRep(CVAR_Int);
			if (val.Int != 0)
			{
				// check for actual presence of the map.
				if (P_CheckMapData(RedirectCVARMap))
				{
					return FindLevelInfo(RedirectCVARMap);
				}
			}
		}
	}
	return NULL;
}

//==========================================================================
//
//
//==========================================================================

bool level_info_t::isValid()
{
	return MapName.Len() != 0 || this == &TheDefaultLevelInfo;
}

//==========================================================================
//
//
//==========================================================================

void cluster_info_t::Reset()
{
	cluster = 0;
	FinaleFlat = "";
	ExitText = "";
	EnterText = "";
	MessageMusic = "";
	musicorder = 0;
	flags = 0;
	cdtrack = 0;
	ClusterName = "";
	cdid = 0;
}



//==========================================================================
//
//
//==========================================================================

void FMapInfoParser::ParseOpenBrace()
{
	switch(format_type)
	{
	default:
		format_type = sc.CheckString("{") ? FMT_New : FMT_Old;
		if (format_type == FMT_New) 
			sc.SetCMode(true);
		break;

	case FMT_Old:
		break;

	case FMT_New:
		sc.MustGetStringName("{");
		sc.SetCMode(true);
		break;
	}
}

//==========================================================================
//
//
//==========================================================================

bool FMapInfoParser::ParseCloseBrace()
{
	if (format_type == FMT_New)
	{
		return sc.Compare("}");
	}
	else
	{
		// We have to assume that the next keyword
		// starts a new top level block
		sc.UnGet();
		return true;
	}
}

//==========================================================================
//
//
//==========================================================================

bool FMapInfoParser::CheckAssign()
{
	if (format_type == FMT_New) return sc.CheckString("=");
	else return false;	// force explicit handling
}

//==========================================================================
//
//
//==========================================================================

void FMapInfoParser::ParseAssign()
{
	if (format_type == FMT_New) sc.MustGetStringName("=");
}

//==========================================================================
//
//
//==========================================================================

void FMapInfoParser::MustParseAssign()
{
	if (format_type == FMT_New) sc.MustGetStringName("=");
	else sc.ScriptError(NULL);
}

//==========================================================================
//
//
//==========================================================================

void FMapInfoParser::ParseComma()
{
	if (format_type == FMT_New) sc.MustGetStringName(",");
}

//==========================================================================
//
//
//==========================================================================

bool FMapInfoParser::CheckNumber()
{
	if (format_type == FMT_New) 
	{
		if (sc.CheckString(","))
		{
			sc.MustGetNumber();
			return true;
		}
		return false;
	}
	else return sc.CheckNumber();
}

//==========================================================================
//
//
//==========================================================================

bool FMapInfoParser::CheckFloat()
{
	if (format_type == FMT_New) 
	{
		if (sc.CheckString(","))
		{
			sc.MustGetFloat();
			return true;
		}
		return false;
	}
	else return sc.CheckFloat();
}

//==========================================================================
//
// skips an entire parameter list that's separated by commas
//
//==========================================================================

void FMapInfoParser::SkipToNext()
{
	if (sc.CheckString("="))
	{
		do
		{
			sc.MustGetString();
		}
		while (sc.CheckString(","));
	}
}


//==========================================================================
//
// checks if the current block was properly terminated
//
//==========================================================================

void FMapInfoParser::CheckEndOfFile(const char *block)
{
	if (format_type == FMT_New && !sc.Compare("}"))
	{
		sc.ScriptError("Unexpected end of file in %s definition", block);
	}
}

//==========================================================================
//
// ParseLookupname
// Parses a string that may reference the string table
//
//==========================================================================

bool FMapInfoParser::ParseLookupName(FString &dest)
{
	sc.MustGetString();
	if (sc.Compare("lookup"))
	{
		ParseComma();
		sc.MustGetString();
		dest = sc.String;
		return true;
	}
	else if (sc.String[0] == '$')
	{
		dest = sc.String+1;
		return true;
	}
	else if (format_type == FMT_Old)
	{
		dest = sc.String;
		return false;
	}
	else
	{
		sc.UnGet();
		dest = "";
		do
		{
			sc.MustGetString();
			dest << sc.String << '\n';
		}
		while (sc.CheckString(","));
		// strip off the last newline
		dest.Truncate(long(dest.Len()-1));
		return false;
	}
}

//==========================================================================
//
//
//==========================================================================

/*
void FMapInfoParser::ParseLumpOrTextureName(char *name)
{
	sc.MustGetString();
	uppercopy(name, sc.String);
	name[8]=0;
}
*/

void FMapInfoParser::ParseLumpOrTextureName(FString &name)
{
	sc.MustGetString();
	name = sc.String;
}

//==========================================================================
//
// [rc4l] uzdoom@49b77f3a1: the parts of a keyed exit text, each added to the entry for its key.
//
//==========================================================================

void FMapInfoParser::ParseExitText(FName formap, level_info_t *info)
{
	FString nexttext;
	bool nextlookup = ParseLookupName(nexttext);

	FExitText *def = info->ExitMapTexts.CheckKey(formap);
	if (def == NULL) def = &info->ExitMapTexts.Insert(formap, FExitText());
	def->mText = nexttext;
	if (nextlookup) def->mDefined |= FExitText::DEF_LOOKUP;
	else def->mDefined &= ~FExitText::DEF_LOOKUP;
	def->mDefined |= FExitText::DEF_TEXT;
}

void FMapInfoParser::ParseExitMusic(FName formap, level_info_t *info)
{
	FString music;
	int order;
	ParseMusic(music, order);

	FExitText *def = info->ExitMapTexts.CheckKey(formap);
	if (def == NULL) def = &info->ExitMapTexts.Insert(formap, FExitText());
	def->mMusic = music;
	def->mOrder = SWORD(order);
	def->mDefined |= FExitText::DEF_MUSIC;
}

void FMapInfoParser::ParseExitBackdrop(FName formap, level_info_t *info, bool ispic)
{
	FString drop;
	ParseLumpOrTextureName(drop);

	FExitText *def = info->ExitMapTexts.CheckKey(formap);
	if (def == NULL)
	{
		// [rc4l] A new entry made by its backdrop also counts its (empty) music as given, as UZDoom has it.
		def = &info->ExitMapTexts.Insert(formap, FExitText(FExitText::DEF_MUSIC));
	}
	def->mBackdrop = drop;
	def->mDefined |= FExitText::DEF_BACKDROP;
	if (ispic) def->mDefined |= FExitText::DEF_PIC;
	else def->mDefined &= ~FExitText::DEF_PIC;
}


//==========================================================================
//
//
//==========================================================================

void FMapInfoParser::ParseMusic(FString &name, int &order)
{
	sc.MustGetString();

	// [rc4l] The "name:order" split is ComputeMusicSpec, shared with TEAMINFO's themes.
	const zx::MusicSpec spec = zx::ComputeMusicSpec(sc.String);
	name = spec.name.c_str();
	order = spec.order;
	if (!spec.hasOrder && CheckNumber())
	{
		order = sc.Number;
	}
}

//==========================================================================
//
// [rc4l] Known-but-unhandled CLUSTER keywords (UZDoom cutscene engine). Classified at the cluster
// "Unknown property" fallback; SkipToNext() consumes them as before. NOT-PORTABLE.
//
//==========================================================================

static bool ZX_ReportUnhandledCluster(FScanner &sc, const char *keyword)
{
	static const char *const notPortable[] = { "intro", "outro", "gameover" };	// uzdoom@cda6394a9
	for (const char *n : notPortable)
	{
		if (stricmp(keyword, n) != 0) continue;
		static TArray<FName> logged;
		FName fn(keyword);
		for (unsigned i = 0; i < logged.Size(); i++) if (logged[i] == fn) return true;
		logged.Push(fn);
		sc.ScriptMessage("cluster '%s' cutscene not supported in this port (uzdoom@cda6394a9)\n", n);
		return true;
	}
	return false;
}

//==========================================================================
//
// ParseCluster
// Parses a cluster definition
//
//==========================================================================

void FMapInfoParser::ParseCluster()
{
	sc.MustGetNumber ();
	int clusterindex = FindWadClusterInfo (sc.Number);
	if (clusterindex == -1)
	{
		clusterindex = wadclusterinfos.Reserve(1);
	}

	cluster_info_t *clusterinfo = &wadclusterinfos[clusterindex];
	clusterinfo->Reset();
	clusterinfo->cluster = sc.Number;

	ParseOpenBrace();

	while (sc.GetString())
	{
		if (sc.Compare("name"))
		{
			ParseAssign();
			if (ParseLookupName(clusterinfo->ClusterName))
				clusterinfo->flags |= CLUSTER_LOOKUPCLUSTERNAME;
		}
		else if (sc.Compare("entertext"))
		{
			ParseAssign();
			if (ParseLookupName(clusterinfo->EnterText))
				clusterinfo->flags |= CLUSTER_LOOKUPENTERTEXT;
		}
		else if (sc.Compare("exittext"))
		{
			ParseAssign();
			if (ParseLookupName(clusterinfo->ExitText))
				clusterinfo->flags |= CLUSTER_LOOKUPEXITTEXT;
		}
		else if (sc.Compare("music"))
		{
			int order = 0;

			ParseAssign();
			ParseMusic(clusterinfo->MessageMusic, clusterinfo->musicorder);
		}
		else if (sc.Compare("flat"))
		{
			ParseAssign();
			ParseLumpOrTextureName(clusterinfo->FinaleFlat);
		}
		else if (sc.Compare("pic"))
		{
			ParseAssign();
			ParseLumpOrTextureName(clusterinfo->FinaleFlat);
			clusterinfo->flags |= CLUSTER_FINALEPIC;
		}
		else if (sc.Compare("hub"))
		{
			clusterinfo->flags |= CLUSTER_HUB;
		}
		// [ZandroX] uzdoom@ed2b73833: show the intermission even within a hub.
		else if (sc.Compare("allowintermission"))
		{
			clusterinfo->flags |= CLUSTER_ALLOWINTERMISSION;
		}
		else if (sc.Compare("cdtrack"))
		{
			ParseAssign();
			sc.MustGetNumber();
			clusterinfo->cdtrack = sc.Number;
		}
		else if (sc.Compare("cdid"))
		{
			ParseAssign();
			sc.MustGetString();
			clusterinfo->cdid = strtoul (sc.String, NULL, 16);
		}
		else if (sc.Compare("entertextislump"))
		{
			clusterinfo->flags |= CLUSTER_ENTERTEXTINLUMP;
		}
		else if (sc.Compare("exittextislump"))
		{
			clusterinfo->flags |= CLUSTER_EXITTEXTINLUMP;
		}
		else if (!ParseCloseBrace())
		{
			// [rc4l] Classify the UZDoom cluster cutscene keywords (intro/outro/gameover) before
			// the generic "Unknown" fallback.
			if (!ZX_ReportUnhandledCluster(sc, sc.String))
				sc.ScriptMessage("Unknown property '%s' found in cluster definition\n", sc.String);
			SkipToNext();
		}
		else
		{
			break;
		}
	}
	CheckEndOfFile("cluster");
}


//==========================================================================
//
// ParseNextMap
// Parses a next map field
//
//==========================================================================

void FMapInfoParser::ParseNextMap(FString &mapname)
{
	if (sc.CheckNumber())
	{
		if (HexenHack)
		{
			mapname.Format("&wt@%02d", sc.Number);
		}
		else
		{
			mapname.Format("MAP%02d", sc.Number);
		}
	}
	else
	{
		sc.MustGetString();
		mapname = sc.String;
		FName seq = CheckEndSequence();
		if (seq != NAME_None)
		{
			mapname.Format("enDSeQ%04x", int(seq));
		}
		// [BB] If we're in a multiplayer game, don't do the finale, just go back to the
		// beginning.
		else if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			// [rc4l] uzdoom@a37545447 made this parameter an FString (that is what lifts the
			// 8-character map-name limit), so these become assignments rather than strcpy into a
			// fixed buffer. Guard the [7] index too: with a variable-length name "EndGame" itself
			// is a legal 7-character value and indexing past it would read the NUL at best.
			if ( strnicmp( mapname.GetChars(), "EndGame", 7 ) == 0 )
			{
				switch ( mapname.Len() > 7 ? mapname[7] : '\0' )
				{
				case '1':	mapname = "E1M1";	break;
				case '2':	mapname = "E2M1";	break;
				case '3':	mapname = "E3M1";	break;
				case '4':	mapname = "E4M1";	break;
				case 'C':	mapname = "MAP01";	break;
//				case 'W':	type = END_Underwater;	break;
//				case 'S':	type = END_Strife;		break;
				default:	mapname = "MAP01";	break;
				}
			}

			// [BB] In a multiplayer game, we can't go to the title either.
			// [rc4l] Assignment, not a truncating strncpy: mapname is an FString now, and the
			// 8-character clamp was only ever the fixed buffer's limit. An episode's start map may
			// legitimately have a longer name after uzdoom@a37545447.
			if ( ( stricmp (mapname.GetChars(), "EndTitle") == 0 ) && ( AllEpisodes.Size() > 0 ) )
				mapname = AllEpisodes[0].mEpisodeMap;
		}
	}
}

//==========================================================================
//
// Map options
//
//==========================================================================

DEFINE_MAP_OPTION(levelnum, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->levelnum = parse.sc.Number;
	info->id24_levelnum = 0;	// [Doruk-Aksoy] uzdoom@61123d8cd: an explicit levelnum is the ID24 number too.
}

DEFINE_MAP_OPTION(next, true)
{
	parse.ParseAssign();
	parse.ParseNextMap(info->NextMap);
}

DEFINE_MAP_OPTION(secretnext, true)
{
	parse.ParseAssign();
	parse.ParseNextMap(info->NextSecretMap);
}

DEFINE_MAP_OPTION(secret, true) // Just an alias for secretnext, for Vavoom compatibility
{
	parse.ParseAssign();
	parse.ParseNextMap(info->NextSecretMap);
}

DEFINE_MAP_OPTION(cluster, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->cluster = parse.sc.Number;

	// If this cluster hasn't been defined yet, add it. This is especially needed
	// for Hexen, because it doesn't have clusterdefs. If we don't do this, every
	// level on Hexen will sometimes be considered as being on the same hub,
	// depending on the check done.
	if (FindWadClusterInfo (parse.sc.Number) == -1)
	{
		unsigned int clusterindex = wadclusterinfos.Reserve(1);
		cluster_info_t *clusterinfo = &wadclusterinfos[clusterindex];
		clusterinfo->Reset();
		clusterinfo->cluster = parse.sc.Number;
		if (parse.HexenHack)
		{
			clusterinfo->flags |= CLUSTER_HUB;
		}
	}
}

DEFINE_MAP_OPTION(sky1, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->SkyPic1);
	if (parse.CheckFloat())
	{
		if (parse.HexenHack)
		{
			parse.sc.Float /= 256;
		}
		info->skyspeed1 = float(parse.sc.Float * (35. / 1000.));
	}
}

DEFINE_MAP_OPTION(sky2, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->SkyPic2);
	if (parse.CheckFloat())
	{
		if (parse.HexenHack)
		{
			parse.sc.Float /= 256;
		}
		info->skyspeed2 = float(parse.sc.Float * (35. / 1000.));
	}
}

// Vavoom compatibility
DEFINE_MAP_OPTION(skybox, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->SkyPic1);
	info->skyspeed1 = 0;
}

DEFINE_MAP_OPTION(fade, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->fadeto = V_GetColor(NULL, parse.sc.String);
}

DEFINE_MAP_OPTION(outsidefog, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->outsidefog = V_GetColor(NULL, parse.sc.String);
}

DEFINE_MAP_OPTION(titlepatch, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->PName);
}

DEFINE_MAP_OPTION(partime, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->partime = parse.sc.Number;
}

DEFINE_MAP_OPTION(par, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->partime = parse.sc.Number;
}

DEFINE_MAP_OPTION(sucktime, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->sucktime = parse.sc.Number;
}

DEFINE_MAP_OPTION(music, true)
{
	parse.ParseAssign();
	parse.ParseMusic(info->Music, info->musicorder);
}

DEFINE_MAP_OPTION(intermusic, true)
{
	parse.ParseAssign();
	parse.ParseMusic(info->InterMusic, info->intermusicorder);
}

// [rc4l] Ported from zandronum@59b494f63d585a9c5067c77ff228bb7fe2994cc0: the map's Skulltag winner and loser intermission pictures and music.
DEFINE_MAP_OPTION(winnerpic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->WinnerPic = parse.sc.String;
}

DEFINE_MAP_OPTION(loserpic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->LoserPic = parse.sc.String;
}

DEFINE_MAP_OPTION(winnermusic, true)
{
	parse.ParseAssign();
	parse.ParseMusic(info->WinnerMusic, info->winnermusicorder);
}

DEFINE_MAP_OPTION(losermusic, true)
{
	parse.ParseAssign();
	parse.ParseMusic(info->LoserMusic, info->losermusicorder);
}

DEFINE_MAP_OPTION(fadetable, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->FadeTable);
}

DEFINE_MAP_OPTION(evenlighting, true)
{
	info->WallVertLight = info->WallHorizLight = 0;
}

DEFINE_MAP_OPTION(cdtrack, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->cdtrack = parse.sc.Number;
}

DEFINE_MAP_OPTION(cdid, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->cdid = strtoul (parse.sc.String, NULL, 16);
}

DEFINE_MAP_OPTION(warptrans, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->WarpTrans = parse.sc.Number;
}

DEFINE_MAP_OPTION(vertwallshade, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->WallVertLight = (SBYTE)clamp (parse.sc.Number / 2, -128, 127);
}

DEFINE_MAP_OPTION(horizwallshade, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->WallHorizLight = (SBYTE)clamp (parse.sc.Number / 2, -128, 127);
}

DEFINE_MAP_OPTION(gravity, true)
{
	parse.ParseAssign();
	parse.sc.MustGetFloat();
	info->gravity = float(parse.sc.Float);
}

DEFINE_MAP_OPTION(aircontrol, true)
{
	parse.ParseAssign();
	parse.sc.MustGetFloat();
	info->aircontrol = float(parse.sc.Float);
}

DEFINE_MAP_OPTION(airsupply, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	info->airsupply = parse.sc.Number;
}

DEFINE_MAP_OPTION(interpic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->ExitPic = parse.sc.String;
}

DEFINE_MAP_OPTION(exitpic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->ExitPic = parse.sc.String;
}

DEFINE_MAP_OPTION(enterpic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->EnterPic = parse.sc.String;
}

// [Doruk-Aksoy] uzdoom@e88d91289: an ID24 interlevel lump for the tally screen.
DEFINE_MAP_OPTION(exitanim, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->ExitAnim = parse.sc.String;
}

// [Doruk-Aksoy] uzdoom@e88d91289: an ID24 interlevel lump for the entering screen.
DEFINE_MAP_OPTION(enteranim, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->EnterAnim = parse.sc.String;
}

DEFINE_MAP_OPTION(specialaction, true)
{
	parse.ParseAssign();

	FSpecialAction *sa = &info->specialactions[info->specialactions.Reserve(1)];
	int min_arg, max_arg;
	if (parse.format_type == parse.FMT_Old) parse.sc.SetCMode(true);
	parse.sc.MustGetString();
	sa->Type = FName(parse.sc.String);
	parse.sc.CheckString(",");
	parse.sc.MustGetString();
	sa->Action = P_FindLineSpecial(parse.sc.String, &min_arg, &max_arg);
	if (sa->Action == 0 || min_arg < 0)
	{
		parse.sc.ScriptError("Unknown specialaction '%s'", parse.sc.String);
	}
	int j = 0;
	while (j < 5 && parse.sc.CheckString(","))
	{
		parse.sc.MustGetNumber();
		sa->Args[j++] = parse.sc.Number;
	}
	if (parse.format_type == parse.FMT_Old) parse.sc.SetCMode(false);
}

DEFINE_MAP_OPTION(PrecacheSounds, true)
{
	parse.ParseAssign();

	do
	{
		parse.sc.MustGetString();
		FSoundID snd = parse.sc.String;
		if (snd == 0)
		{
			parse.sc.ScriptMessage("Unknown sound \"%s\"", parse.sc.String);
		}
		else
		{
			info->PrecacheSounds.Push(snd);
		}
	} while (parse.sc.CheckString(","));
}

// [ZandroX] loadacs: load extra ACS library lumps for this level.
// Ported from uzdoom@6ae417725.
DEFINE_MAP_OPTION(loadacs, true)
{
	parse.ParseAssign();

	do
	{
		parse.sc.MustGetString();
		info->ACSLibraries.Push(FName(parse.sc.String));
	} while (parse.sc.CheckString(","));
}

// [rc4l] uzdoom@49b77f3a1: reads an exit-text option's key ("normal", "secret" or the map it leads to) and its comma.
static FName ParseExitKey(FMapInfoParser &parse)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	FName key = parse.sc.String;
	parse.ParseComma();
	return key;
}

DEFINE_MAP_OPTION(exittext, false)
{
	parse.ParseExitText(ParseExitKey(parse), info);
}

DEFINE_MAP_OPTION(textmusic, false)
{
	parse.ParseExitMusic(ParseExitKey(parse), info);
}

DEFINE_MAP_OPTION(textflat, false)
{
	parse.ParseExitBackdrop(ParseExitKey(parse), info, false);
}

DEFINE_MAP_OPTION(textpic, false)
{
	parse.ParseExitBackdrop(ParseExitKey(parse), info, true);
}

// [rc4l] uzdoom@6389b6b91: the text shown before the level name, "*" (UMAPINFO's 'clear') for none.
DEFINE_MAP_OPTION(label, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->MapLabel = parse.sc.String;
}

// [ZandroX] hazardcolor / hazardflash: Strife hazard screen-blend colors.
// Ported from uzdoom@b4079b991.
DEFINE_MAP_OPTION(hazardcolor, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->HazardColor = V_GetColor(NULL, parse.sc.String);
}

DEFINE_MAP_OPTION(hazardflash, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->HazardFlash = V_GetColor(NULL, parse.sc.String);
}

// [ZandroX] mapintermusic: intermission music keyed to the destination map.
// Ported from uzdoom@bb7e19120.
DEFINE_MAP_OPTION(mapintermusic, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	FName mapname = parse.sc.String;
	parse.ParseComma();
	FInterMusicEntry entry;
	entry.order = 0;
	parse.ParseMusic(entry.music, entry.order);
	info->MapInterMusic[mapname] = entry;
}

// [ZandroX] lightningsound: overrides the thunder sound on lightning levels.
// Ported from uzdoom@ce2a0c929.
DEFINE_MAP_OPTION(lightningsound, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->LightningSound = parse.sc.String;
}

// [ZandroX] author: map author string, shown on the intermission summary.
// Ported from uzdoom@3e9921696.
DEFINE_MAP_OPTION(author, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->AuthorName = parse.sc.String;
}

// [ZandroX] PrecacheClasses: force-precache the sprites of named actor
// classes. Ported from uzdoom@65e158954.
DEFINE_MAP_OPTION(PrecacheClasses, true)
{
	parse.ParseAssign();

	do
	{
		parse.sc.MustGetString();
		info->PrecacheClasses.Push(FName(parse.sc.String));
	} while (parse.sc.CheckString(","));
}

// [ZandroX] PrecacheTextures: force-precache the named textures.
// Ported from uzdoom@3849cb862.
DEFINE_MAP_OPTION(PrecacheTextures, true)
{
	parse.ParseAssign();

	do
	{
		parse.sc.MustGetString();
		// MAPINFO is parsed before TexMan.Init(), so store the name and
		// resolve it at precache time (FTextureManager::PrecacheLevel).
		info->PrecacheTextures.Push(FName(parse.sc.String));
	} while (parse.sc.CheckString(","));
}

DEFINE_MAP_OPTION(redirect, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->RedirectType = parse.sc.String;
	parse.ParseComma();
	parse.ParseNextMap(info->RedirectMapName);
}

// [ZandroX] cvar_redirect: redirect to another map when a CVAR is non-zero.
// Ported from uzdoom@04ea28def.
DEFINE_MAP_OPTION(cvar_redirect, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->RedirectCVAR = parse.sc.String;
	parse.ParseComma();
	parse.ParseLumpOrTextureName(info->RedirectCVARMap);
}

// [Doruk-Aksoy] Walkers on this map climb and descend stairs narrower than themselves, whatever GAMEINFO and sv_fua_monsterstairs say (features/monster-stairs).
DEFINE_MAP_OPTION(fua_monsterstairs, false)
{
	info->fua_monsterStairs = zx::monsterstairs::Setting::On;
}

// [Doruk-Aksoy] Walkers on this map keep Doom's whole-box dropoff rule, whatever GAMEINFO and sv_fua_monsterstairs say.
DEFINE_MAP_OPTION(fua_nomonsterstairs, false)
{
	info->fua_monsterStairs = zx::monsterstairs::Setting::Off;
}

// [Doruk-Aksoy] Who follows the flow maps on this map, whatever GAMEINFO and sv_fua_smartchase say (features/smart-chase).
DEFINE_MAP_OPTION(fua_smartchase, true)
{
	parse.ParseAssign();
	parse.sc.MustGetNumber();
	if (!zx::smartchase::ComputeWhoFromKey(parse.sc.Number, info->fua_smartChase))
		parse.sc.ScriptError("fua_smartchase is 0, 1 or 2, not %d", parse.sc.Number);
}

DEFINE_MAP_OPTION(sndseq, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->SndSeq = parse.sc.String;
}

DEFINE_MAP_OPTION(sndinfo, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->SoundInfo = parse.sc.String;
}

DEFINE_MAP_OPTION(soundinfo, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->SoundInfo = parse.sc.String;
}

DEFINE_MAP_OPTION(translator, true)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->Translator = parse.sc.String;
}

DEFINE_MAP_OPTION(deathsequence, false)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->deathsequence = parse.sc.String;
}

DEFINE_MAP_OPTION(slideshow, false)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->slideshow = parse.sc.String;
}

DEFINE_MAP_OPTION(bordertexture, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->BorderTexture);
}

DEFINE_MAP_OPTION(f1, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->F1Pic);
}

DEFINE_MAP_OPTION(teamdamage, true)
{
	parse.ParseAssign();
	parse.sc.MustGetFloat();
	info->teamdamage = float(parse.sc.Float);
}

DEFINE_MAP_OPTION(mapbackground, true)
{
	parse.ParseAssign();
	parse.ParseLumpOrTextureName(info->MapBackground);
}

DEFINE_MAP_OPTION(defaultenvironment, false)
{
	int id;

	parse.ParseAssign();
	if (parse.sc.CheckNumber())
	{ // Numeric ID XXX [, YYY]
		id = parse.sc.Number << 8;
		if (parse.CheckNumber())
		{
			id |= parse.sc.Number;
		}
	}
	else
	{ // Named environment
		parse.sc.MustGetString();
		ReverbContainer *reverb = S_FindEnvironment(parse.sc.String);
		if (reverb == NULL)
		{
			parse.sc.ScriptMessage("Unknown sound environment '%s'\n", parse.sc.String);
			id = 0;
		}
		else
		{
			id = reverb->ID;
		}
	}
	info->DefaultEnvironment = id;
}

// [rc4l] Ported from zandronum@3bee6855464c6aa9a0e31dae6e373416bb17b701: the gamemode MAPINFO property, on our FString MapName.
// [AK] Determines which game mode the map is locked into.
DEFINE_MAP_OPTION(gamemode, false)
{
	parse.ParseAssign();
	parse.sc.MustGetString();
	info->GameMode = static_cast<GAMEMODE_e>(parse.sc.MustGetEnumName("game mode", "GAMEMODE_", GetValueGAMEMODE_e, true));

	const CAMPAIGNINFO_s *campaignInfo = CAMPAIGN_GetCampaignInfo(const_cast<char *>(info->MapName.GetChars()));

	// [AK] Maps with campaign information means that the game mode can't
	// be forced to anything other than what's chosen for the campaign.
	if (campaignInfo != nullptr && campaignInfo->GameMode != info->GameMode)
	{
		parse.sc.ScriptError("%s has campaign information that forces the game mode to something other than '%s'.", info->MapName.GetChars(), parse.sc.String);
	}
}


//==========================================================================
//
// All flag based map options 
//
//==========================================================================

enum EMIType
{
	MITYPE_IGNORE,
	MITYPE_EATNEXT,
	MITYPE_SETFLAG,
	MITYPE_CLRFLAG,
	MITYPE_SCFLAGS,
	MITYPE_SETFLAG2,
	MITYPE_CLRFLAG2,
	MITYPE_SCFLAGS2,
	MITYPE_SETFLAG3,	// [rc4l] third level-flag word
	MITYPE_CLRFLAG3,	// [rc4l]
	MITYPE_SCFLAGS3,	// [rc4l]
	MITYPE_COMPATFLAG,
	MITYPE_CLRCOMPATFLAG,	// [ZandroX] force-clear a compat bit (e.g. passover)
	MITYPE_SETFLAGZA, // [BB]
};

struct MapInfoFlagHandler
{
	const char *name;
	EMIType type;
	DWORD data1, data2;
}
MapFlagHandlers[] =
{
	{ "nointermission",					MITYPE_SETFLAG,	LEVEL_NOINTERMISSION, 0 },
	{ "intermission",					MITYPE_CLRFLAG,	LEVEL_NOINTERMISSION, 0 },
	{ "doublesky",						MITYPE_SETFLAG,	LEVEL_DOUBLESKY, 0 },
	{ "nosoundclipping",				MITYPE_IGNORE,	0, 0 },	// was nosoundclipping
	{ "allowmonstertelefrags",			MITYPE_SETFLAG,	LEVEL_MONSTERSTELEFRAG, 0 },
	{ "map07special",					MITYPE_SETFLAG,	LEVEL_MAP07SPECIAL, 0 },
	{ "baronspecial",					MITYPE_SETFLAG,	LEVEL_BRUISERSPECIAL, 0 },
	{ "cyberdemonspecial",				MITYPE_SETFLAG,	LEVEL_CYBORGSPECIAL, 0 },
	{ "spidermastermindspecial",		MITYPE_SETFLAG,	LEVEL_SPIDERSPECIAL, 0 },
	{ "minotaurspecial",				MITYPE_SETFLAG,	LEVEL_MINOTAURSPECIAL, 0 },
	{ "dsparilspecial",					MITYPE_SETFLAG,	LEVEL_SORCERER2SPECIAL, 0 },
	{ "e1m8special",					MITYPE_SETFLAG3, LEVEL3_E1M8SPECIAL, 0 },	// [rc4l] uzdoom@e2e8ec8b3
	{ "e2m8special",					MITYPE_SETFLAG3, LEVEL3_E2M8SPECIAL, 0 },	// [rc4l]
	{ "e3m8special",					MITYPE_SETFLAG3, LEVEL3_E3M8SPECIAL, 0 },	// [rc4l]
	{ "e4m6special",					MITYPE_SETFLAG3, LEVEL3_E4M6SPECIAL, 0 },	// [rc4l]
	{ "e4m8special",					MITYPE_SETFLAG3, LEVEL3_E4M8SPECIAL, 0 },	// [rc4l]
	{ "avoidmelee",						MITYPE_SETFLAG3, LEVEL3_AVOIDMELEE, 0 },	// [rc4l] uzdoom@ff497996a
	{ "noclustertext",					MITYPE_SETFLAG3, LEVEL3_NOCLUSTERTEXT, 0 },		// [rc4l] uzdoom@20b6395cf
	{ "needclustertext",				MITYPE_SETFLAG3, LEVEL3_FORCECLUSTERTEXT, 0 },	// [rc4l] uzdoom@20b6395cf
	{ "nogravity",						MITYPE_SETFLAG3, LEVEL3_NOGRAVITY, 0 },			// [rc4l] uzdoom@3781c43ae
	{ "attenuatelights",				MITYPE_SETFLAG3, LEVEL3_ATTENUATE, 0 },			// [Doruk-Aksoy] uzdoom@63bba40d7
	{ "propermonsterfallingdamage",	MITYPE_SETFLAG3, LEVEL3_PROPERMONSTERFALLDMG, 0 },	// [rc4l] uzdoom@e74b9f195
	{ "passover",						MITYPE_CLRCOMPATFLAG, COMPATF_NO_PASSMOBJ, 0 },	// [rc4l] uzdoom@be2f9c866
	{ "nopassover",						MITYPE_COMPATFLAG, COMPATF_NO_PASSMOBJ, 0 },	// [rc4l] uzdoom@be2f9c866
	{ "ironlichspecial",				MITYPE_SETFLAG,	LEVEL_HEADSPECIAL, 0 },
	{ "specialaction_exitlevel",		MITYPE_SCFLAGS,	0, ~LEVEL_SPECACTIONSMASK },
	{ "specialaction_opendoor",			MITYPE_SCFLAGS,	LEVEL_SPECOPENDOOR, ~LEVEL_SPECACTIONSMASK },
	{ "specialaction_lowerfloor",		MITYPE_SCFLAGS,	LEVEL_SPECLOWERFLOOR, ~LEVEL_SPECACTIONSMASK },
	{ "specialaction_lowerfloortohighest",MITYPE_SCFLAGS,LEVEL_SPECLOWERFLOORTOHIGHEST, ~LEVEL_SPECACTIONSMASK },
	{ "specialaction_killmonsters",		MITYPE_SETFLAG,	LEVEL_SPECKILLMONSTERS, 0 },
	{ "lightning",						MITYPE_SETFLAG,	LEVEL_STARTLIGHTNING, 0 },
	{ "smoothlighting",					MITYPE_SETFLAG2,	LEVEL2_SMOOTHLIGHTING, 0 },
	{ "noautosequences",				MITYPE_SETFLAG,	LEVEL_SNDSEQTOTALCTRL, 0 },
	{ "autosequences",					MITYPE_CLRFLAG,	LEVEL_SNDSEQTOTALCTRL, 0 },
	{ "forcenoskystretch",				MITYPE_SETFLAG,	LEVEL_FORCENOSKYSTRETCH, 0 },
	{ "skystretch",						MITYPE_CLRFLAG,	LEVEL_FORCENOSKYSTRETCH, 0 },
	{ "allowfreelook",					MITYPE_SCFLAGS,	LEVEL_FREELOOK_YES, ~LEVEL_FREELOOK_NO },
	{ "nofreelook",						MITYPE_SCFLAGS,	LEVEL_FREELOOK_NO, ~LEVEL_FREELOOK_YES },
	{ "allowjump",						MITYPE_CLRFLAG,	LEVEL_JUMP_NO, 0 },
	{ "nojump",							MITYPE_SETFLAG,	LEVEL_JUMP_NO, 0 },
	{ "fallingdamage",					MITYPE_SCFLAGS,	LEVEL_FALLDMG_HX, ~LEVEL_FALLDMG_ZD },
	{ "oldfallingdamage",				MITYPE_SCFLAGS,	LEVEL_FALLDMG_ZD, ~LEVEL_FALLDMG_HX },
	{ "forcefallingdamage",				MITYPE_SCFLAGS,	LEVEL_FALLDMG_ZD, ~LEVEL_FALLDMG_HX },
	{ "strifefallingdamage",			MITYPE_SETFLAG,	LEVEL_FALLDMG_ZD|LEVEL_FALLDMG_HX, 0 },
	{ "nofallingdamage",				MITYPE_SCFLAGS,	0, ~(LEVEL_FALLDMG_ZD|LEVEL_FALLDMG_HX) },
	{ "noallies",						MITYPE_SETFLAG,	LEVEL_NOALLIES, 0 },
	{ "filterstarts",					MITYPE_SETFLAG,	LEVEL_FILTERSTARTS, 0 },
	{ "useplayerstartz",				MITYPE_SETFLAG, LEVEL_USEPLAYERSTARTZ, 0 },
	{ "randomplayerstarts",				MITYPE_SETFLAG2, LEVEL2_RANDOMPLAYERSTARTS, 0 },
	{ "activateowndeathspecials",		MITYPE_SETFLAG,	LEVEL_ACTOWNSPECIAL, 0 },
	{ "killeractivatesdeathspecials",	MITYPE_CLRFLAG,	LEVEL_ACTOWNSPECIAL, 0 },
	{ "missilesactivateimpactlines",	MITYPE_SETFLAG2,	LEVEL2_MISSILESACTIVATEIMPACT, 0 },
	{ "missileshootersactivetimpactlines",MITYPE_CLRFLAG2,	LEVEL2_MISSILESACTIVATEIMPACT, 0 },
	{ "noinventorybar",					MITYPE_SETFLAG,	LEVEL_NOINVENTORYBAR, 0 },
	{ "deathslideshow",					MITYPE_IGNORE,		0, 0 },
	{ "strictmonsteractivation",		MITYPE_CLRFLAG2,	LEVEL2_LAXMONSTERACTIVATION, LEVEL2_LAXACTIVATIONMAPINFO },
	{ "laxmonsteractivation",			MITYPE_SETFLAG2,	LEVEL2_LAXMONSTERACTIVATION, LEVEL2_LAXACTIVATIONMAPINFO },
	{ "additive_scrollers",				MITYPE_COMPATFLAG, COMPATF_BOOMSCROLL, 0 },
	{ "keepfullinventory",				MITYPE_SETFLAG2,	LEVEL2_KEEPFULLINVENTORY, 0 },
	{ "monsterfallingdamage",			MITYPE_SETFLAG2,	LEVEL2_MONSTERFALLINGDAMAGE, 0 },
	{ "nomonsterfallingdamage",			MITYPE_CLRFLAG2,	LEVEL2_MONSTERFALLINGDAMAGE, 0 },
	{ "clipmidtextures",				MITYPE_SETFLAG2,	LEVEL2_CLIPMIDTEX, 0 },
	{ "wrapmidtextures",				MITYPE_SETFLAG2,	LEVEL2_WRAPMIDTEX, 0 },
	{ "allowcrouch",					MITYPE_CLRFLAG,	LEVEL_CROUCH_NO, 0 },
	{ "nocrouch",						MITYPE_SETFLAG,	LEVEL_CROUCH_NO, 0 },
	{ "pausemusicinmenus",				MITYPE_SCFLAGS2,	LEVEL2_PAUSE_MUSIC_IN_MENUS, 0 },
	{ "noinfighting",					MITYPE_SCFLAGS2,	LEVEL2_NOINFIGHTING, ~LEVEL2_TOTALINFIGHTING },
	{ "normalinfighting",				MITYPE_SCFLAGS2,	0, ~(LEVEL2_NOINFIGHTING|LEVEL2_TOTALINFIGHTING)},
	{ "totalinfighting",				MITYPE_SCFLAGS2,	LEVEL2_TOTALINFIGHTING, ~LEVEL2_NOINFIGHTING },
	{ "infiniteflightpowerup",			MITYPE_SETFLAG2,	LEVEL2_INFINITE_FLIGHT, 0 },
	{ "noinfiniteflightpowerup",		MITYPE_CLRFLAG2,	LEVEL2_INFINITE_FLIGHT, 0 },
	{ "allowrespawn",					MITYPE_SETFLAG2,	LEVEL2_ALLOWRESPAWN, 0 },
	{ "teamplayon",						MITYPE_SCFLAGS2,	LEVEL2_FORCETEAMPLAYON, ~LEVEL2_FORCETEAMPLAYOFF },
	{ "teamplayoff",					MITYPE_SCFLAGS2,	LEVEL2_FORCETEAMPLAYOFF, ~LEVEL2_FORCETEAMPLAYON },
	{ "checkswitchrange",				MITYPE_SETFLAG2,	LEVEL2_CHECKSWITCHRANGE, 0 },
	{ "nocheckswitchrange",				MITYPE_CLRFLAG2,	LEVEL2_CHECKSWITCHRANGE, 0 },
	{ "grinding_polyobj",				MITYPE_SETFLAG2,	LEVEL2_POLYGRIND, 0 },
	{ "no_grinding_polyobj",			MITYPE_CLRFLAG2,	LEVEL2_POLYGRIND, 0 },
	{ "resetinventory",					MITYPE_SETFLAG2,	LEVEL2_RESETINVENTORY, 0 },
	{ "resethealth",					MITYPE_SETFLAG2,	LEVEL2_RESETHEALTH, 0 },
	{ "endofgame",						MITYPE_SETFLAG2,	LEVEL2_ENDGAME, 0 },
	{ "nostatistics",					MITYPE_SETFLAG2,	LEVEL2_NOSTATISTICS, 0 },
	{ "noautosavehint",					MITYPE_SETFLAG2,	LEVEL2_NOAUTOSAVEHINT, 0 },
	{ "forgetstate",					MITYPE_SETFLAG2,	LEVEL2_FORGETSTATE, 0 },
	{ "rememberstate",					MITYPE_CLRFLAG2,	LEVEL2_FORGETSTATE, 0 },
	{ "unfreezesingleplayerconversations",MITYPE_SETFLAG2,	LEVEL2_CONV_SINGLE_UNFREEZE, 0 },
	{ "spawnwithweaponraised",			MITYPE_SETFLAG2,	LEVEL2_PRERAISEWEAPON, 0 },
	{ "nobotnodes",						MITYPE_SETFLAGZA,	LEVEL_ZA_NOBOTNODES, 0 },// [BC] Allow the prevention of spawning bot nodes (helpful for very large maps).
	{ "lobby",							MITYPE_SETFLAGZA,	LEVEL_ZA_ISLOBBY, 0 },	// [AM] Prefer this.
	{ "islobby",						MITYPE_SETFLAGZA,	LEVEL_ZA_ISLOBBY, 0 },	// [BB]
	{ "noskirmish",						MITYPE_SETFLAGZA,	LEVEL_ZA_NOSKIRMISH, 0 },	// [TRSR]
	{ "compat_shorttex",				MITYPE_COMPATFLAG, COMPATF_SHORTTEX, 0 },
	{ "compat_stairs",					MITYPE_COMPATFLAG, COMPATF_STAIRINDEX, 0 },
	{ "compat_limitpain",				MITYPE_COMPATFLAG, COMPATF_LIMITPAIN, 0 },
	{ "compat_nopassover",				MITYPE_COMPATFLAG, COMPATF_NO_PASSMOBJ, 0 },
	{ "compat_notossdrops",				MITYPE_COMPATFLAG, COMPATF_NOTOSSDROPS, 0 },
	{ "compat_useblocking", 			MITYPE_COMPATFLAG, COMPATF_USEBLOCKING, 0 },
	{ "compat_nodoorlight",				MITYPE_COMPATFLAG, COMPATF_NODOORLIGHT, 0 },
	{ "compat_ravenscroll",				MITYPE_COMPATFLAG, COMPATF_RAVENSCROLL, 0 },
	{ "compat_soundtarget",				MITYPE_COMPATFLAG, COMPATF_SOUNDTARGET, 0 },
	{ "compat_dehhealth",				MITYPE_COMPATFLAG, COMPATF_DEHHEALTH, 0 },
	{ "compat_trace",					MITYPE_COMPATFLAG, COMPATF_TRACE, 0 },
	{ "compat_dropoff",					MITYPE_COMPATFLAG, COMPATF_DROPOFF, 0 },
	{ "compat_boomscroll",				MITYPE_COMPATFLAG, COMPATF_BOOMSCROLL, 0 },
	{ "compat_invisibility",			MITYPE_COMPATFLAG, COMPATF_INVISIBILITY, 0 },
	{ "compat_silent_instant_floors",	MITYPE_COMPATFLAG, COMPATF_SILENT_INSTANT_FLOORS, 0 },
	{ "compat_sectorsounds",			MITYPE_COMPATFLAG, COMPATF_SECTORSOUNDS, 0 },
	{ "compat_missileclip",				MITYPE_COMPATFLAG, COMPATF_MISSILECLIP, 0 },
	{ "compat_crossdropoff",			MITYPE_COMPATFLAG, COMPATF_CROSSDROPOFF, 0 },
	{ "compat_anybossdeath",			MITYPE_COMPATFLAG, COMPATF_ANYBOSSDEATH, 0 },
	{ "compat_minotaur",				MITYPE_COMPATFLAG, COMPATF_MINOTAUR, 0 },
	{ "compat_mushroom",				MITYPE_COMPATFLAG, COMPATF_MUSHROOM, 0 },
	{ "compat_mbfmonstermove",			MITYPE_COMPATFLAG, COMPATF_MBFMONSTERMOVE, 0 },
	{ "compat_corpsegibs",				MITYPE_COMPATFLAG, COMPATF_CORPSEGIBS, 0 },
	{ "compat_noblockfriends",			MITYPE_COMPATFLAG, COMPATF_NOBLOCKFRIENDS, 0 },
	{ "compat_spritesort",				MITYPE_COMPATFLAG, COMPATF_SPRITESORT, 0 },
	{ "compat_light",					MITYPE_COMPATFLAG, COMPATF_LIGHT, 0 },
	{ "compat_polyobj",					MITYPE_COMPATFLAG, COMPATF_POLYOBJ, 0 },
	{ "compat_maskedmidtex",			MITYPE_COMPATFLAG, COMPATF_MASKEDMIDTEX, 0 },
	{ "compat_badangles",				MITYPE_COMPATFLAG, 0, COMPATF2_BADANGLES },
	{ "compat_floormove",				MITYPE_COMPATFLAG, 0, COMPATF2_FLOORMOVE },
	{ "compat_pushwindow",				MITYPE_COMPATFLAG, 0, COMPATF2_PUSHWINDOW },
	{ "compat_explode1",				MITYPE_COMPATFLAG, 0, COMPATF2_EXPLODE1 },	// [rc4l] no vertical explosion thrust
	{ "compat_explode2",				MITYPE_COMPATFLAG, 0, COMPATF2_EXPLODE2 },	// [rc4l] uzdoom@dc67355e9
	{ "compat_nombf21",					MITYPE_COMPATFLAG, 0, COMPATF2_NOMBF21 },	// [rc4l] parse-only (unused, as upstream)
	{ "compat_soundcutoff",				MITYPE_COMPATFLAG, 0, COMPATF2_SOUNDCUTOFF },		// [rc4l] uzdoom@ef5707d73
	{ "compat_pointonline",				MITYPE_COMPATFLAG, 0, COMPATF2_POINTONLINE },		// [rc4l] uzdoom@ee7eb3253
	{ "compat_multiexit",				MITYPE_COMPATFLAG, 0, COMPATF2_MULTIEXIT },			// [rc4l] uzdoom@51da78ba2
	{ "compat_teleport",				MITYPE_COMPATFLAG, 0, COMPATF2_TELEPORT },			// [rc4l] uzdoom@ab837b608
	{ "compat_checkswitchrange",		MITYPE_COMPATFLAG, 0, COMPATF2_CHECKSWITCHRANGE },	// [rc4l] uzdoom@d4d010ac3
	{ "compat_railing",					MITYPE_COMPATFLAG, 0, COMPATF2_RAILING },			// [rc4l] uzdoom@0341a3d75
	{ "compat_scriptwait",				MITYPE_COMPATFLAG, 0, COMPATF2_SCRIPTWAIT },		// [rc4l] uzdoom@cbd447962
	{ "compat_avoidhazards",			MITYPE_COMPATFLAG, 0, COMPATF2_AVOIDHAZARDS },		// [rc4l] uzdoom@d15f450fe
	{ "compat_stayonlift",				MITYPE_COMPATFLAG, 0, COMPATF2_STAYONLIFT },		// [rc4l] uzdoom@196a4c0b3
	{ "compat_voodoozombies",			MITYPE_COMPATFLAG, 0, COMPATF2_VOODOOZOMBIES },		// [rc4l] uzdoom@1589afb46
	{ "compat_vileghosts",				MITYPE_COMPATFLAG, COMPATF_CORPSEGIBS, 0 },		// [rc4l] uzdoom@c83344f5c: UZDoom's name for the corpsegibs bit
	{ "compat_noacsargcheck",			MITYPE_COMPATFLAG, 0, COMPATF2_NOACSARGCHECK },		// [rc4l] uzdoom@35f66c5cc
	{ "compat_novdolllockmsg",			MITYPE_COMPATFLAG, 0, COMPATF2_NOVDOLLLOCKMSG },	// [rc4l] uzdoom@7d2d874af
	{ "compat_reservedlineflag",		MITYPE_COMPATFLAG, 0, COMPATF2_RESERVEDLINEFLAG },	// [rc4l] uzdoom@e38d46f3d
	{ "compat_emulatemikoportals",		MITYPE_COMPATFLAG, 0, COMPATF2_EMULATEMIKOPORTALS },	// [rc4l] uzdoom@70ec7b64a
	{ "compat_nosoulceilbounce",		MITYPE_COMPATFLAG, 0, COMPATF2_NOSOULCEILBOUNCE },	// [Doruk-Aksoy] uzdoom@51d3520eb3
	{ "compat_hitscanswitches",			MITYPE_COMPATFLAG, 0, COMPATF2_HITSCANSWITCHES },	// [Doruk-Aksoy] uzdoom@6a91a4320b
	{ "compat_monsterprojlines",		MITYPE_COMPATFLAG, 0, COMPATF2_MONSTERPROJLINES },	// [Doruk-Aksoy] uzdoom@39f01620e9
	{ "compat_infinitemelee",			MITYPE_COMPATFLAG, 0, COMPATF2_INFINITEMELEE },	// [Doruk-Aksoy] uzdoom@9bd0ab2d8a
	{ "compat_boomuseblocking",			MITYPE_COMPATFLAG, 0, COMPATF2_BOOMUSEBLOCKING },	// [Doruk-Aksoy] uzdoom@4776da4b70
	{ "compat_boomscrollstrict",		MITYPE_COMPATFLAG, 0, COMPATF2_BOOMSCROLLSTRICT },	// [Doruk-Aksoy] uzdoom@7c9ffd69e5
	{ "compat_nocountlost",				MITYPE_COMPATFLAG, 0, COMPATF2_NOCOUNTLOST },	// [Doruk-Aksoy] uzdoom@4b3f20bdab
	{ "compat_fua_voodoocarry",			MITYPE_COMPATFLAG, 0, COMPATF2_FUA_VOODOOCARRY },	// [Doruk-Aksoy] MBF21's voodoo doll carry
	{ "cd_start_track",					MITYPE_EATNEXT,	0, 0 },
	{ "cd_end1_track",					MITYPE_EATNEXT,	0, 0 },
	{ "cd_end2_track",					MITYPE_EATNEXT,	0, 0 },
	{ "cd_end3_track",					MITYPE_EATNEXT,	0, 0 },
	{ "cd_intermission_track",			MITYPE_EATNEXT,	0, 0 },
	{ "cd_title_track",					MITYPE_EATNEXT,	0, 0 },
	{ NULL, MITYPE_IGNORE, 0, 0}
};

//==========================================================================
//
// [rc4l] Known-but-unhandled MAPINFO keyword manifest.
//
// These are UZDoom MAPINFO properties ZandroX recognises but does not act on. Rather than add a
// value-parser for each (which risks mis-consuming vector/string values and desyncing the parser),
// they fall through to the "Unknown property" site and are classified here, then SkipToNext()
// consumes them exactly as before -- no parse regression. The table doubles as the machine-readable
// provenance manifest for the upstream-commit tracker (keyword -> uzdoom SHA).
//
//   ZXUH_PARSEONLY  = benign value we could wire later once the feature exists (mostly GL renderer
//                     state); logged "parsed but not yet wired".
//   ZXUH_UNSUPPORTED = needs a subsystem this base lacks (cutscene engine, ID24, ZScript VM);
//                     logged "not supported in this port".
//
//==========================================================================

enum ZXUnhandledClass { ZXUH_PARSEONLY, ZXUH_UNSUPPORTED };

struct ZXUnhandledMapInfoKey
{
	const char *name;
	ZXUnhandledClass cls;
	const char *sha;	// uzdoom commit that introduced it
};

static const ZXUnhandledMapInfoKey ZXUnhandledMapKeys[] =
{
	// --- map flags: GL-renderer / portal state (parse-only) ---
	{ "forceworldpanning",		ZXUH_PARSEONLY,   "74ea9143e" },	// our GL caches bWorldPanning in the per-texture material (no per-wall read); true per-level forcing needs a render-path refactor
	{ "disableshadowmap",		ZXUH_PARSEONLY,   "0cffeef2c" },
	{ "enableshadowmap",		ZXUH_PARSEONLY,   "0cffeef2c" },
	{ "disableskyboxao",		ZXUH_PARSEONLY,   "df4f41f4e" },
	{ "enableskyboxao",			ZXUH_PARSEONLY,   "df4f41f4e" },
	{ "noambientocclusion",		ZXUH_PARSEONLY,   "29b5fe903" },
	{ "forcefakecontrast",		ZXUH_PARSEONLY,   "4f383e5aa" },
	{ "nofogofwar",				ZXUH_PARSEONLY,   "95b264bdb" },
	{ "nolightfade",			ZXUH_PARSEONLY,   "d86bd470e" },
	{ "useskymist",				ZXUH_PARSEONLY,   "e9a067dd6" },
	// --- map value-options: GL-renderer state (parse-only) ---
	{ "skymist",				ZXUH_PARSEONLY,   "e9a067dd6" },
	{ "skymistyscale",			ZXUH_PARSEONLY,   "091432532" },
	{ "lightadditivesurfaces",	ZXUH_PARSEONLY,   "65e7b6dfa" },
	{ "lightblendmode",			ZXUH_PARSEONLY,   "8e7897233" },
	{ "thickfogdistance",		ZXUH_PARSEONLY,   "c6a6ae23a" },
	{ "thickfogmultiplier",		ZXUH_PARSEONLY,   "c6a6ae23a" },
	// --- map value-options: no display consumer in this base (parse-only) ---
	{ "colormap",				ZXUH_PARSEONLY,   "e12f2ce0f" },	// Boom whole-level fixed colormap; the GL renderer applies per-sector Colormap fades, not a global Boom COLORMAP index
	{ "fs_nocheckposition",		ZXUH_PARSEONLY,   "6ae417725" },	// FraggleScript compat flag; FraggleScript is not implemented in this base
	// --- map flags: deep savegame/hub-snapshot hook, flagged divergence (parse-only) ---
	{ "resetitems",				ZXUH_PARSEONLY,   "d80dc098b" },	// re-placing items on hub re-entry means mixing fresh spawns into the savegamerestore snapshot path (p_setup.cpp savegamerestore gate); regression-prone save-adjacent change, no target content uses it
	// --- map value-options: needs a subsystem we lack (not-portable) ---
	{ "intro",					ZXUH_UNSUPPORTED, "cda6394a9" },	// cutscene engine
	{ "outro",					ZXUH_UNSUPPORTED, "cda6394a9" },	// cutscene engine
	{ "eventhandlers",			ZXUH_UNSUPPORTED, "9b3b21c73" },	// per-map ZScript event handlers
	{ "edata",					ZXUH_UNSUPPORTED, "6ae417725" },	// Eternity EDF extradata
};

// Returns true if the keyword is a known-unhandled MAPINFO property (and emits a classified,
// once-per-keyword message). The caller still SkipToNext()s to consume the value.
static bool ZX_ReportUnhandledMapInfo(FScanner &sc, const char *keyword)
{
	for (const ZXUnhandledMapInfoKey &k : ZXUnhandledMapKeys)
	{
		if (stricmp(keyword, k.name) != 0)
			continue;

		static TArray<FName> logged;	// dedupe: one line per keyword per session
		FName fn(keyword);
		for (unsigned i = 0; i < logged.Size(); i++)
			if (logged[i] == fn) return true;
		logged.Push(fn);

		if (k.cls == ZXUH_PARSEONLY)
			sc.ScriptMessage("MAPINFO '%s' parsed but not yet wired in this port (uzdoom@%s)\n", k.name, k.sha);
		else
			sc.ScriptMessage("MAPINFO '%s' not supported in this port (uzdoom@%s)\n", k.name, k.sha);
		return true;
	}
	return false;
}

//==========================================================================
//
// ParseMapDefinition
// Parses the body of a map definition, including defaultmap etc.
//
//==========================================================================

void FMapInfoParser::ParseMapDefinition(level_info_t &info)
{
	int index;

	ParseOpenBrace();

	while (sc.GetString())
	{
		if ((index = sc.MatchString(&MapFlagHandlers->name, sizeof(*MapFlagHandlers))) >= 0)
		{
			MapInfoFlagHandler *handler = &MapFlagHandlers[index];
			switch (handler->type)
			{
			case MITYPE_EATNEXT:
				ParseAssign();
				sc.MustGetString();
				break;

			case MITYPE_IGNORE:
				break;

			case MITYPE_SETFLAG:
				info.flags |= handler->data1;
				info.flags |= handler->data2;
				break;

			case MITYPE_CLRFLAG:
				info.flags &= ~handler->data1;
				info.flags |= handler->data2;
				break;

			case MITYPE_SCFLAGS:
				info.flags = (info.flags & handler->data2) | handler->data1;
				break;

			case MITYPE_SETFLAG2:
				info.flags2 |= handler->data1;
				info.flags2 |= handler->data2;
				break;

			case MITYPE_CLRFLAG2:
				info.flags2 &= ~handler->data1;
				info.flags2 |= handler->data2;
				break;

			case MITYPE_SCFLAGS2:
				info.flags2 = (info.flags2 & handler->data2) | handler->data1;
				break;

			case MITYPE_SETFLAG3:	// [rc4l]
				info.flags3 |= handler->data1;
				info.flags3 |= handler->data2;
				break;

			case MITYPE_CLRFLAG3:	// [rc4l]
				info.flags3 &= ~handler->data1;
				info.flags3 |= handler->data2;
				break;

			case MITYPE_SCFLAGS3:	// [rc4l]
				info.flags3 = (info.flags3 & handler->data2) | handler->data1;
				break;

			case MITYPE_COMPATFLAG:
			{
				int set = 1;
				if (format_type == FMT_New)
				{
					if (CheckAssign())
					{
						sc.MustGetNumber();
						set = sc.Number;
					}
				}
				else
				{
					if (sc.CheckNumber()) set = sc.Number;
				}

				if (set)
				{
					info.compatflags |= handler->data1;
					info.compatflags2 |= handler->data2;
				}
				else
				{
					info.compatflags &= ~handler->data1;
					info.compatflags2 &= ~handler->data2;
				}
				info.compatmask |= handler->data1;
				info.compatmask2 |= handler->data2;
			}
			break;

			// [ZandroX] uzdoom@be2f9c866: 'passover' force-clears a compat bit
			// (COMPATF_NO_PASSMOBJ) so things pass over/under each other.
			case MITYPE_CLRCOMPATFLAG:
			{
				info.compatflags &= ~handler->data1;
				info.compatflags2 &= ~handler->data2;
				info.compatmask |= handler->data1;
				info.compatmask2 |= handler->data2;
			}
			break;

			// [BB]
			case MITYPE_SETFLAGZA:
				info.flagsZA |= handler->data1;
				info.flagsZA |= handler->data2;
				break;

			default:
				// should never happen
				assert(false);
				break;
			}
		}
		else
		{
			FAutoSegIterator probe(YRegHead, YRegTail);
			bool success = false;

			while (*++probe != NULL)
			{
				if (sc.Compare(((FMapOptInfo *)(*probe))->name))
				{
					if (!((FMapOptInfo *)(*probe))->old && format_type != FMT_New)
					{
						sc.ScriptError("MAPINFO option '%s' requires the new MAPINFO format", sc.String);
					}
					((FMapOptInfo *)(*probe))->handler(*this, &info);
					success = true;
					break;
				}
			}

			if (!success)
			{
				if (!ParseCloseBrace())
				{
					// [rc4l] Classify known-but-unhandled UZDoom properties (parse-only / not
					// supported) with their provenance SHA before falling back to "Unknown".
					if (!ZX_ReportUnhandledMapInfo(sc, sc.String))
						sc.ScriptMessage("Unknown property '%s' found in map definition\n", sc.String);
					SkipToNext();
				}
				else
				{
					break;
				}
			}
		}
	}
	CheckEndOfFile("map");
}


//==========================================================================
//
// GetDefaultLevelNum
// Gets a default level num from a map name.
//
//==========================================================================

static int GetDefaultLevelNum(const char *mapname)
{
	if (!strnicmp (mapname, "MAP", 3) && strlen(mapname) <= 5)
	{
		int mapnum = atoi (mapname + 3);

		if (mapnum >= 1 && mapnum <= 99)
			return mapnum;
	}
	else if (mapname[0] == 'E' &&
			mapname[1] >= '0' && mapname[1] <= '9' &&
			mapname[2] == 'M' &&
			mapname[3] >= '0' && mapname[3] <= '9' &&
			strlen(mapname) == 4)	// [Doruk-Aksoy] uzdoom@61123d8cd: E1M10 and up have no default number.
	{
		int epinum = mapname[1] - '1';
		int mapnum = mapname[3] - '0';
		return epinum*10 + mapnum;
	}
	return 0;
}

//==========================================================================
//
// ParseMapHeader
// Parses the header of a map definition ('map mapxx mapname')
//
//==========================================================================

level_info_t *FMapInfoParser::ParseMapHeader(level_info_t &defaultinfo)
{
	FName mapname;

	if (sc.CheckNumber())
	{	// MAPNAME is a number; assume a Hexen wad
		char maptemp[8];
		mysnprintf (maptemp, countof(maptemp), "MAP%02d", sc.Number);
		mapname = maptemp;
		HexenHack = true;
	}
	else 
	{
		sc.MustGetString();
		mapname = sc.String;
	}
	int levelindex = FindWadLevelInfo (mapname);
	if (levelindex == -1)
	{
		levelindex = wadlevelinfos.Reserve(1);
	}
	level_info_t *levelinfo = &wadlevelinfos[levelindex];
	*levelinfo = defaultinfo;
	if (HexenHack)
	{
		levelinfo->WallHorizLight = levelinfo->WallVertLight = 0;

		// Hexen levels are automatically nointermission,
		// no auto sound sequences, falling damage,
		// monsters activate their own specials, and missiles
		// are always the activators of impact lines.
		levelinfo->flags |= LEVEL_NOINTERMISSION
						 | LEVEL_SNDSEQTOTALCTRL
						 | LEVEL_FALLDMG_HX
						 | LEVEL_ACTOWNSPECIAL;
		levelinfo->flags2|= LEVEL2_HEXENHACK
						 | LEVEL2_INFINITE_FLIGHT
						 | LEVEL2_MISSILESACTIVATEIMPACT
						 | LEVEL2_MONSTERFALLINGDAMAGE;

	}

	levelinfo->MapName = mapname;
	levelinfo->MapName.ToUpper();
	sc.MustGetString ();
	if (sc.String[0] == '$')
	{
		// For consistency with other definitions allow $Stringtablename here, too.
		levelinfo->flags |= LEVEL_LOOKUPLEVELNAME;
		levelinfo->LevelName = sc.String + 1;
	}
	else
	{
		if (sc.Compare ("lookup"))
		{
			sc.MustGetString ();
			levelinfo->flags |= LEVEL_LOOKUPLEVELNAME;
		}
		levelinfo->LevelName = sc.String;
	}

	// Set up levelnum now so that you can use Teleport_NewMap specials
	// to teleport to maps with standard names without needing a levelnum.
	levelinfo->levelnum = GetDefaultLevelNum(levelinfo->MapName);
	levelinfo->id24_levelnum = zx::interlevel::ComputeId24LevelNum(levelinfo->MapName);	// [Doruk-Aksoy] uzdoom@61123d8cd

	// Does this map have a song defined via SNDINFO's $map command?
	// Set that as this map's default music if it does.
	FString *song;
	if ((song = HexenMusic.CheckKey(levelinfo->levelnum)) != NULL)
	{
		levelinfo->Music = *song;
	}

	return levelinfo;
}


//==========================================================================
//
// Episode definitions start with the header "episode <start-map>"
// and then can be followed by any of the following:
//
// name "Episode name as text"
// picname "Picture to display the episode name"
// key "Shortcut key for the menu"
// noskillmenu
// remove
// [BC] botepisode
// [BC] botskillname "Title at botskill menu"
// [BC] botskillpicname "Picture to display as botskill menu title"
//
//==========================================================================

void FMapInfoParser::ParseEpisodeInfo ()
{
	unsigned int i;
	FString map;
	FString pic;
	FString name;
	bool remove = false;
	char key = 0;
	bool noskill = false;
	bool optional = false;
	bool extended = false;
	//[BC]
	bool	bBotEpisode = false;
	FString botskilltitle;
	bool	bBotSkillPicIsGFX = false;

	// Get map name
	sc.MustGetString ();
	map = sc.String;

	if (sc.CheckString ("teaser"))
	{
		sc.MustGetString ();
		if (gameinfo.flags & GI_SHAREWARE)
		{
			map = sc.String;
		}
	}

	ParseOpenBrace();

	while (sc.GetString())
	{
		if (sc.Compare ("optional"))
		{
			// For M4 in Doom
			optional = true;
		}
		else if (sc.Compare ("extended"))
		{
			// For M4 and M5 in Heretic
			extended = true;
		}
		else if (sc.Compare ("name"))
		{
			ParseAssign();
			sc.MustGetString ();
			name = sc.String;
		}
		else if (sc.Compare ("picname"))
		{
			ParseAssign();
			sc.MustGetString ();
			pic = sc.String;
		}
		else if (sc.Compare ("remove"))
		{
			remove = true;
		}
		else if (sc.Compare ("key"))
		{
			ParseAssign();
			sc.MustGetString ();
			key = sc.String[0];
		}
		else if (sc.Compare("noskillmenu"))
		{
			noskill = true;
		}
		// [BC]
		else if ( sc.Compare( "botepisode" ))
		{
			bBotEpisode = true;
		}
		else if ( sc.Compare( "botskillname" ))
		{
			sc.MustGetString( );
			botskilltitle = sc.String;
			bBotSkillPicIsGFX = false;
		}
		else if ( sc.Compare( "botskillpicname" ))
		{
			sc.MustGetString( );
			botskilltitle = sc.String;
			bBotSkillPicIsGFX = true;
		}
		else if (!ParseCloseBrace())
		{
			// Unknown
			sc.ScriptMessage("Unknown property '%s' found in episode definition\n", sc.String);
			SkipToNext();
		}
		else
		{
			break;
		}
	}
	CheckEndOfFile("episode");

	if (extended && !(gameinfo.flags & GI_MENUHACK_EXTENDED))
	{ // If the episode is for the extended Heretic, but this is
	  // not the extended Heretic, ignore it.
		return;
	}

	if (optional && !remove)
	{
		if (!P_CheckMapData(map))
		{
			// If the episode is optional and the map does not exist
			// just ignore this episode definition.
			return;
		}
	}


	for (i = 0; i < AllEpisodes.Size(); i++)
	{
		if (AllEpisodes[i].mEpisodeMap.CompareNoCase(map) == 0)
		{
			break;
		}
	}

	if (remove)
	{
		// If the remove property is given for an episode, remove it.
		AllEpisodes.Delete(i);
	}
	else
	{
		// Only allocate a new entry if this doesn't replace an existing episode.
		if (i >= AllEpisodes.Size())
		{
			i = AllEpisodes.Reserve(1);
		}

		FEpisode *epi = &AllEpisodes[i];

		epi->mEpisodeMap = map;
		epi->mEpisodeName = name;
		epi->mPicName = pic;
		epi->mShortcut = tolower(key);
		epi->mNoSkill = noskill;
		// [BB] Support for Skulltag's bot episodes
		if ( botskilltitle.IsNotEmpty() && ( bBotEpisode == false ))
			sc.ScriptMessage("'%s' used without 'botepisode' in the episode definition. It will be ignored.\n", bBotSkillPicIsGFX ? "botskillpicname" : "botskillname");
		epi->bBotEpisode = bBotEpisode;
		epi->bBotSkillFullText = !bBotSkillPicIsGFX;
		epi->BotSkillTitle = botskilltitle;
	}
}


//==========================================================================
//
// Clears episode definitions
//
//==========================================================================

void ClearEpisodes()
{
	AllEpisodes.Clear();
}

//==========================================================================
//
// SetLevelNum
// Avoid duplicate levelnums. The level being set always has precedence.
//
//==========================================================================

static void SetLevelNum (level_info_t *info, int num)
{
	for (unsigned int i = 0; i < wadlevelinfos.Size(); ++i)
	{
		if (wadlevelinfos[i].levelnum == num)
			wadlevelinfos[i].levelnum = 0;
	}
	info->levelnum = num;
}

//==========================================================================
//
// [ZandroX] uzdoom@9e2830a3d: MAPINFO "DamageType <name> { ... }" block.
// Defines global damage-type properties (factor, noarmor, replacefactor),
// stored in the engine's existing GlobalDamageDefinitions table.
//
//==========================================================================

void FMapInfoParser::ParseDamageDefinition()
{
	sc.MustGetString();
	FName damageType = sc.String;

	DamageTypeDefinition dtd;
	ParseOpenBrace();
	while (sc.GetString())
	{
		if (ParseCloseBrace())
		{
			break;
		}
		else if (sc.Compare("FACTOR"))
		{
			CheckAssign();		// '=' is optional
			sc.MustGetFloat();
			dtd.DefaultFactor = FLOAT2FIXED(sc.Float);
			// A factor of 0 with no explicit replace still means "immune".
			if (dtd.DefaultFactor == 0)
				dtd.ReplaceFactor = true;
		}
		else if (sc.Compare("REPLACEFACTOR"))
		{
			dtd.ReplaceFactor = true;
		}
		else if (sc.Compare("NOARMOR"))
		{
			dtd.NoArmor = true;
		}
		else
		{
			sc.ScriptError("Unexpected data (%s) in damagetype definition.", sc.String);
		}
	}
	dtd.Apply(damageType);
}

//==========================================================================
//
// G_DoParseMapInfo
// Parses a single MAPINFO lump
// data for wadlevelinfos and wadclusterinfos.
//
//==========================================================================

void FMapInfoParser::ParseMapInfo (int lump, level_info_t &gamedefaults, level_info_t &defaultinfo)
{
	sc.OpenLumpNum(lump);

	defaultinfo = gamedefaults;
	HexenHack = false;

	while (sc.GetString ())
	{
		if (sc.Compare("include"))
		{
			sc.MustGetString();
			int inclump = Wads.CheckNumForFullName(sc.String, true);
			if (inclump < 0)
			{
				sc.ScriptError("include file '%s' not found", sc.String);
			}
			if (Wads.GetLumpFile(sc.LumpNum) != Wads.GetLumpFile(inclump))
			{
				// Do not allow overriding includes from the default MAPINFO
				if (Wads.GetLumpFile(sc.LumpNum) == 0)
				{
					I_FatalError("File %s is overriding core lump %s.",
						Wads.GetWadFullName(Wads.GetLumpFile(inclump)), sc.String);
				}
			}
			// [Doruk-Aksoy] features/mapinfo-auth -- compared at a join, as DECORATE's includes are.
			if (zx::mapinfoauth::ComputeIncludeCompared(Wads.GetLumpFile(inclump)))
				NETWORK_AddLumpForAuthentication(inclump);
			FScanner saved_sc = sc;
			ParseMapInfo(inclump, gamedefaults, defaultinfo);
			sc = saved_sc;
		}
		else if (sc.Compare("gamedefaults"))
		{
			gamedefaults.Reset();
			ParseMapDefinition(gamedefaults);
			defaultinfo = gamedefaults;
		}
		else if (sc.Compare("defaultmap"))
		{
			defaultinfo = gamedefaults;
			ParseMapDefinition(defaultinfo);
		}
		else if (sc.Compare("adddefaultmap"))
		{
			// Same as above but adds to the existing definitions instead of replacing them completely
			ParseMapDefinition(defaultinfo);
		}
		else if (sc.Compare("map"))
		{
			level_info_t *levelinfo = ParseMapHeader(defaultinfo);

			ParseMapDefinition(*levelinfo);

			// When the second sky is -NOFLAT-, make it a copy of the first sky
			if (!levelinfo->SkyPic2.CompareNoCase("-NOFLAT-"))
			{
				levelinfo->SkyPic2 = levelinfo->SkyPic1;
			}
			SetLevelNum (levelinfo, levelinfo->levelnum);	// Wipe out matching levelnums from other maps.
		}
		// clusterdef is the old keyword but the new format has enough 
		// structuring that 'cluster' can be handled, too. The old format does not.
		else if (sc.Compare("clusterdef") || (format_type != FMT_Old && sc.Compare("cluster")))
		{
			ParseCluster();
		}
		else if (sc.Compare("episode"))
		{
			ParseEpisodeInfo();
		}
		else if (sc.Compare("clearepisodes"))
		{
			ClearEpisodes();
		}
		else if (sc.Compare("skill"))
		{
			ParseSkill();
		}
		else if (sc.Compare("clearskills"))
		{
			AllSkills.Clear();
			DefaultSkill = -1;
		}
		else if (sc.Compare("gameinfo"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseGameInfo();
			}
			else
			{
				sc.ScriptError("gameinfo definitions not supported with old MAPINFO syntax");
			}
		}
		else if (sc.Compare("intermission"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseIntermission();
			}
			else
			{
				sc.ScriptError("intermission definitions not supported with old MAPINFO syntax");
			}
		}
		else if (sc.Compare("conversationids"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseConversationIDs();
			}
			else
			{
				sc.ScriptError("conversationids definitions not supported with old MAPINFO syntax");
			}
		}
		else if (sc.Compare("spawnnums"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseSpawnNums();
			}
			else
			{
				sc.ScriptError("spawnnums definitions not supported with old MAPINFO syntax");
			}
		}
		else if (sc.Compare("doomednums"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseDoomEdNums();
			}
			else
			{
				sc.ScriptError("doomednums definitions not supported with old MAPINFO syntax");
			}
		}
		else if (sc.Compare("automap") || sc.Compare("automap_overlay"))
		{
			if (format_type != FMT_Old)
			{
				format_type = FMT_New;
				ParseAMColors(sc.Compare("automap_overlay"));
			}
			else
			{
				sc.ScriptError("automap colorset definitions not supported with old MAPINFO syntax");
			}
		}
		// [ZandroX] uzdoom@9e2830a3d: DamageType global definitions (real port).
		else if (sc.Compare("damagetype"))
		{
			format_type = FMT_New;
			ParseDamageDefinition();
		}
		else
		{
			sc.ScriptError("%s: Unknown top level keyword", sc.String);
		}
	}
}

//==========================================================================
//
//
//
//==========================================================================

void DeinitIntermissions();

static void ClearMapinfo()
{
	wadclusterinfos.Clear();
	wadlevelinfos.Clear();
	ClearEpisodes();
	AllSkills.Clear();
	DefaultSkill = -1;
	DeinitIntermissions();
	level.info = NULL;
}

//==========================================================================
//
// [rc4l] uzdoom@fb6e4beca: COMPLVL's compat flags join the defaults after the base MAPINFO, and reach the base MAPINFO's maps too (uzdoom@a241ab97f8).
//
//==========================================================================

// [Doruk-Aksoy] Flags every map takes, the defaults' and, after uzdoom@a241ab97f8, those the base MAPINFO already defined.
static void G_AddLevelCompat(level_info_t &gamedefaults, DWORD flags1, DWORD flags2)
{
	gamedefaults.compatflags |= flags1;
	gamedefaults.compatmask |= flags1;
	gamedefaults.compatflags2 |= flags2;
	gamedefaults.compatmask2 |= flags2;
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
	{
		wadlevelinfos[i].compatflags |= flags1;
		wadlevelinfos[i].compatmask |= flags1;
		wadlevelinfos[i].compatflags2 |= flags2;
		wadlevelinfos[i].compatmask2 |= flags2;
	}
}

static void G_ApplyComplevel(level_info_t &gamedefaults)
{
	if (gameinfo.gametype != GAME_Doom) return;
	const int lump = Wads.CheckNumForName("COMPLVL");
	if (lump < 0)
	{
		// [Doruk-Aksoy] An ID24 GAMECONF naming an MBF21 executable lends only MBF21's voodoo doll carry, since UZDoom reads no GAMECONF.
		const int conf = Wads.CheckNumForName("GAMECONF");
		if (conf < 0) return;
		FMemLump text = Wads.ReadLump(conf);
		if (!zx::mbf21::ComputeGameconfMbf21((const char *)text.GetMem(), size_t(Wads.LumpLength(conf)))) return;
		G_AddLevelCompat(gamedefaults, 0, COMPATF2_FUA_VOODOOCARRY);
		return;
	}

	FMemLump data = Wads.ReadLump(lump);
	DWORD flags1 = 0, flags2 = 0;
	switch (zx::mbf21::ComputeComplevel((const char *)data.GetMem(), size_t(Wads.LumpLength(lump))))
	{
	case zx::mbf21::Complevel::Vanilla:
		flags1 = COMPATF_SHORTTEX | COMPATF_STAIRINDEX | COMPATF_USEBLOCKING | COMPATF_NODOORLIGHT | COMPATF_SPRITESORT |
			COMPATF_TRACE | COMPATF_MISSILECLIP | COMPATF_SOUNDTARGET | COMPATF_DEHHEALTH | COMPATF_CROSSDROPOFF |
			COMPATF_LIGHT | COMPATF_MASKEDMIDTEX | COMPATF_LIMITPAIN | COMPATF_INVISIBILITY | COMPATF_CORPSEGIBS;
		flags2 = COMPATF2_FLOORMOVE | COMPATF2_EXPLODE1 | COMPATF2_POINTONLINE | COMPATF2_RESERVEDLINEFLAG |
			COMPATF2_EMULATEMIKOPORTALS |	// [rc4l] uzdoom@cedc14d1d
			COMPATF2_HITSCANSWITCHES | COMPATF2_MONSTERPROJLINES | COMPATF2_INFINITEMELEE | COMPATF2_NOSOULCEILBOUNCE;
		break;
	case zx::mbf21::Complevel::Boom:
		flags1 = COMPATF_TRACE | COMPATF_SOUNDTARGET | COMPATF_BOOMSCROLL | COMPATF_MISSILECLIP | COMPATF_MASKEDMIDTEX |
			COMPATF_INVISIBILITY;
		flags2 = COMPATF2_EXPLODE1 | COMPATF2_POINTONLINE | COMPATF2_RESERVEDLINEFLAG | COMPATF2_EMULATEMIKOPORTALS |
			COMPATF2_TRANSFERSECRET | COMPATF2_HITSCANSWITCHES | COMPATF2_MONSTERPROJLINES | COMPATF2_INFINITEMELEE |
			COMPATF2_BOOMUSEBLOCKING | COMPATF2_BOOMSCROLLSTRICT | COMPATF2_NOSOULCEILBOUNCE;
		break;
	case zx::mbf21::Complevel::Mbf:
		flags1 = COMPATF_TRACE | COMPATF_SOUNDTARGET | COMPATF_BOOMSCROLL | COMPATF_MISSILECLIP | COMPATF_MUSHROOM |
			COMPATF_MBFMONSTERMOVE | COMPATF_NOBLOCKFRIENDS | COMPATF_MASKEDMIDTEX | COMPATF_INVISIBILITY;
		flags2 = COMPATF2_EXPLODE1 | COMPATF2_AVOIDHAZARDS | COMPATF2_STAYONLIFT | COMPATF2_POINTONLINE | COMPATF2_RESERVEDLINEFLAG |
			COMPATF2_TRANSFERSECRET | COMPATF2_HITSCANSWITCHES | COMPATF2_MONSTERPROJLINES | COMPATF2_INFINITEMELEE |
			COMPATF2_BOOMUSEBLOCKING | COMPATF2_BOOMSCROLLSTRICT | COMPATF2_NOSOULCEILBOUNCE | COMPATF2_EMULATEMIKOPORTALS;
		break;
	case zx::mbf21::Complevel::Mbf21:
		flags1 = COMPATF_TRACE | COMPATF_SOUNDTARGET | COMPATF_BOOMSCROLL | COMPATF_MISSILECLIP | COMPATF_CROSSDROPOFF |
			COMPATF_MUSHROOM | COMPATF_MBFMONSTERMOVE | COMPATF_NOBLOCKFRIENDS | COMPATF_MASKEDMIDTEX | COMPATF_INVISIBILITY;
		flags2 = COMPATF2_EXPLODE1 | COMPATF2_AVOIDHAZARDS | COMPATF2_STAYONLIFT | COMPATF2_POINTONLINE | COMPATF2_RESERVEDLINEFLAG |
			COMPATF2_TRANSFERSECRET | COMPATF2_HITSCANSWITCHES | COMPATF2_MONSTERPROJLINES | COMPATF2_INFINITEMELEE |
			COMPATF2_BOOMUSEBLOCKING | COMPATF2_BOOMSCROLLSTRICT | COMPATF2_EMULATEMIKOPORTALS |
			COMPATF2_FUA_VOODOOCARRY;	// [Doruk-Aksoy] MBF21's voodoo doll carry, ours alone
		break;
	default:
		return;
	}
	G_AddLevelCompat(gamedefaults, flags1, flags2);
}

//==========================================================================
//
// G_ParseMapInfo
// Parses the MAPINFO lumps of all loaded WADs and generates
// data for wadlevelinfos and wadclusterinfos.
//
//==========================================================================

void G_ParseMapInfo (FString basemapinfo)
{
	ZX_ZONE("load/startup_mapinfo");   // [Doruk-Aksoy] MAPINFO read.
	int lump, lastlump = 0;
	level_info_t gamedefaults;

	ClearMapinfo();
	atterm(ClearMapinfo);
	zx::monsterstairs::ResetGameInfo();	// [Doruk-Aksoy] GAMEINFO's choice is read again below, never inherited from the last wad set
	gameinfo.fua_smartChase = zx::smartchase::Who::Unset;	// [Doruk-Aksoy] likewise read again below
	gameinfo.fua_duplicateClasses = zx::decorateuzdoom::kDuplicateFirstWins;	// [Doruk-Aksoy] likewise read again below
	gameinfo.fua_partialTranslations = false;	// [Doruk-Aksoy] likewise read again below
	gameinfo.fua_translationPalette = "";	// [Doruk-Aksoy] likewise read again below
	zx::eventscripts::ResetGameInfo();	// [Doruk-Aksoy] likewise read again below
	GI_ResetMoveSpeeds();

	// Parse the default MAPINFO for the current game. This lump *MUST* come from zdoom.pk3.
	if (basemapinfo.IsNotEmpty())
	{
		FMapInfoParser parse;
		level_info_t defaultinfo;
		int baselump = Wads.GetNumForFullName(basemapinfo);
		if (Wads.GetLumpFile(baselump) > 0)
		{
			I_FatalError("File %s is overriding core lump %s.", 
				Wads.GetWadFullName(Wads.GetLumpFile(baselump)), basemapinfo.GetChars());
		}
		parse.ParseMapInfo(baselump, gamedefaults, defaultinfo);
	}
	G_ApplyComplevel(gamedefaults);

	// [rc4l] uzdoom@6389b6b91: UMAPINFO is read beside the other two (features/umapinfo).
	static const char *mapinfonames[] = { "MAPINFO", "ZMAPINFO", "UMAPINFO", NULL };
	int nindex;

	// Parse any extra MAPINFOs.
	while ((lump = Wads.FindLumpMulti (mapinfonames, &lastlump, false, &nindex)) != -1)
	{
		int wad = Wads.GetLumpFile(lump);
		if (nindex == 0)
		{
			// If this lump is named MAPINFO we need to check if the same WAD contains a ZMAPINFO lump.
			// If that exists we need to skip this one.

			int altlump = Wads.CheckNumForName("ZMAPINFO", ns_global, wad, true);

			if (altlump >= 0) continue;
		}
		else if (nindex == 2)
		{
			if (!zx::umapinfo::ComputeUMapLumpUsed(Wads.CheckNumForName("MAPINFO", ns_global, wad, true) >= 0,
				Wads.CheckNumForName("ZMAPINFO", ns_global, wad, true) >= 0)) continue;
			zx::umapinfo::ParseUMapInfo(lump);
			continue;
		}
		// [rc4l] UMAPINFO blocks wait for the next MAPINFO so they build on the base settings, as UZDoom has it.
		zx::umapinfo::CommitUMapInfo(&gamedefaults);
		FMapInfoParser parse(nindex == 1? FMapInfoParser::FMT_New : FMapInfoParser::FMT_Unknown);
		level_info_t defaultinfo;
		parse.ParseMapInfo(lump, gamedefaults, defaultinfo);
	}
	zx::umapinfo::CommitUMapInfo(&gamedefaults);
	zx::materials::LoadTranslationReference();	// [Doruk-Aksoy] GAMEINFO's fua_translationpalette, now read

	// [Doruk-Aksoy] uzdoom@e88d91289: a map some other map's secret exit leads to is a secret map.
	for (unsigned int i = 0; i < wadlevelinfos.Size(); i++)
	{
		const level_info_t &from = wadlevelinfos[i];
		if (from.NextSecretMap.IsEmpty() || from.NextSecretMap.Compare(from.NextMap) == 0) continue;
		level_info_t *secret = FindLevelInfo(from.NextSecretMap, false);
		if (secret != NULL) secret->flags3 |= LEVEL3_SECRET;
	}

	if (AllEpisodes.Size() == 0)
	{
		I_FatalError ("You cannot use clearepisodes in a MAPINFO if you do not define any new episodes after it.");
	}
	if (AllSkills.Size() == 0)
	{
		I_FatalError ("You cannot use clearskills in a MAPINFO if you do not define any new skills after it.");
	}
}

