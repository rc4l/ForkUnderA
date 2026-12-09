// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] Ported from uzdoom@6389b6b91 (gamedata/umapinfo.cpp at uzdoom@62afe5f0a9), the reading itself in umapinfo_compute.

#include "features/umapinfo/umapinfo.h"

#include <cstddef>
#include <string>
#include <vector>

#include "features/umapinfo/computation/umapinfo_compute.h"
#include "features/mapinfo-id24-interlevel/computation/interlevel_compute.h"
#include "g_level.h"
#include "gi.h"
#include "i_system.h"
#include "intermission/intermission.h"
#include "features/net-session/netrole.h"
#include "features/id24-finale/finale.h"
#include "c_console.h"
#include "v_text.h"
#include "w_wad.h"

namespace zx { namespace umapinfo {

namespace {

// [rc4l] Map blocks read since the last MAPINFO, in the order they will be applied.
std::vector<MapEntry> g_pending;

void ApplyEpisode(const MapEntry &entry, const EpisodeLine &line)
{
	if (line.clear)
	{
		AllEpisodes.Clear();
		return;
	}
	FEpisode epi;
	epi.mEpisodeName = line.name.c_str();
	epi.mEpisodeMap = entry.mapName.c_str();
	epi.mPicName = line.pic.c_str();
	epi.mShortcut = line.key;
	epi.mNoSkill = false;
	epi.bBotEpisode = false;
	epi.bBotSkillFullText = true;

	for (unsigned i = 0; i < AllEpisodes.Size(); i++)
	{
		if (AllEpisodes[i].mEpisodeMap.CompareNoCase(epi.mEpisodeMap) == 0)
		{
			AllEpisodes[i] = epi;
			return;
		}
	}
	AllEpisodes.Push(epi);
}

// [rc4l] The level an ending leads to: its end sequence, or on a server (which plays none) the first episode's map.
void SetEnding(level_info_t *levelinfo, const MapEntry &map, FName finale)
{
	if (zx::net::IsServer())
	{
		if (AllEpisodes.Size() > 0) levelinfo->NextMap = AllEpisodes[0].mEpisodeMap;
		return;
	}
	FName name = finale;
	if (name == NAME_None) switch (ComputeUMapEndKind(map.endPic))
	{
	case EndKind::Cast: name = "Inter_Cast"; break;
	case EndKind::Bunny: name = "Inter_Bunny"; break;
	default: name = MakeEndPic(map.endPic.c_str()); break;
	}
	levelinfo->NextMap.Format("enDSeQ%04x", int(name));
}

// [Doruk-Aksoy] Registers the map's ID24 finale, if it names one, as an intermission called name.
FinaleLoad LoadFinale(const MapEntry &map, FName &name)
{
	if (map.endFinale.empty()) return FinaleLoad::None;
	bool doNextMap = false;
	FString error;
	name = zx::id24finale::RegisterFinale(map.endFinale.c_str(), doNextMap, error);
	if (name == NAME_None)
	{
		Printf(TEXTCOLOR_RED "UMAPINFO %s endfinale: %s\n", map.mapName.c_str(), error.GetChars());
		return FinaleLoad::Failed;
	}
	return doNextMap ? FinaleLoad::NextMap : FinaleLoad::Ending;
}

void SetInterText(level_info_t *levelinfo, FName exit, const std::string &text, const MapEntry &map)
{
	switch (ComputeUMapInterText(text))
	{
	case InterText::Clear:
		levelinfo->ExitMapTexts.Insert(exit, FExitText(0, 0));
		break;
	case InterText::Text:
		// [rc4l] UMAPINFO's intermusic plays on the text screen, the game's finale music when it gives none.
		levelinfo->ExitMapTexts.Insert(exit, FExitText(FExitText::DEF_TEXT | FExitText::DEF_BACKDROP | FExitText::DEF_MUSIC, 0,
			text.c_str(), map.interBackdrop.c_str(), map.interMusic.empty() ? gameinfo.finaleMusic : FString(map.interMusic.c_str())));
		break;
	default:
		break;
	}
}

void Apply(level_info_t *levelinfo, const MapEntry &map)
{
	levelinfo->MapName = map.mapName.c_str();
	if (!map.levelName.empty())
	{
		levelinfo->LevelName = map.levelName.c_str();
		levelinfo->PName = "";
	}
	if (!map.author.empty()) levelinfo->AuthorName = map.author.c_str();
	if (!map.label.empty()) levelinfo->MapLabel = map.label.c_str();
	if (!map.levelPic.empty()) levelinfo->PName = map.levelPic.c_str();
	FName finale = NAME_None;
	switch (ComputeUMapExit(!map.nextMap.empty(), !map.endPic.empty(), LoadFinale(map, finale)))
	{
	case UMapExit::NextMap:
		levelinfo->NextMap = map.nextMap.c_str();
		break;
	case UMapExit::EndPic:
		SetEnding(levelinfo, map, NAME_None);
		break;
	case UMapExit::FinaleEnding:
		SetEnding(levelinfo, map, finale);
		break;
	case UMapExit::FinaleThenNextMap:
		if (!map.finaleNextMap.empty()) levelinfo->NextMap = map.finaleNextMap.c_str();
		levelinfo->NextMapFinale = finale;
		break;
	default:
		break;
	}
	if (!map.nextSecret.empty()) levelinfo->NextSecretMap = map.nextSecret.c_str();
	if (!map.music.empty())
	{
		levelinfo->Music = map.music.c_str();
		levelinfo->musicorder = 0;
	}
	if (!map.skyTexture.empty())
	{
		levelinfo->SkyPic1 = map.skyTexture.c_str();
		levelinfo->skyspeed1 = 0;
		levelinfo->SkyPic2 = "";
		levelinfo->skyspeed2 = 0;
	}
	if (map.parTime > 0) levelinfo->partime = map.parTime;
	if (!map.enterPic.empty()) levelinfo->EnterPic = map.enterPic.c_str();
	if (!map.exitPic.empty()) levelinfo->ExitPic = map.exitPic.c_str();
	if (!map.enterAnim.empty()) levelinfo->EnterAnim = map.enterAnim.c_str();	// [Doruk-Aksoy] uzdoom@e88d91289
	if (!map.exitAnim.empty()) levelinfo->ExitAnim = map.exitAnim.c_str();

	if (!map.bossActions.empty() || map.bossCleared)
	{
		// [rc4l] Boss actions replace the flag-driven ones; the Doom-format special is translated when it runs (A_BossDeath).
		levelinfo->specialactions.Clear();
		for (const BossAction &action : map.bossActions)
		{
			FSpecialAction special = { FName(action.type.c_str()), action.special | 0x40000000, { action.tag, 0, 0, 0, 0 } };
			levelinfo->specialactions.Push(special);
		}
		levelinfo->flags &= ~(LEVEL_BRUISERSPECIAL | LEVEL_CYBORGSPECIAL | LEVEL_SPIDERSPECIAL | LEVEL_MAP07SPECIAL | LEVEL_MINOTAURSPECIAL
			| LEVEL_HEADSPECIAL | LEVEL_SORCERER2SPECIAL | LEVEL_SPECACTIONSMASK | LEVEL_SPECKILLMONSTERS);
		levelinfo->flags3 &= ~(LEVEL3_E1M8SPECIAL | LEVEL3_E2M8SPECIAL | LEVEL3_E3M8SPECIAL | LEVEL3_E4M8SPECIAL | LEVEL3_E4M6SPECIAL);
	}

	SetInterText(levelinfo, NAME_Normal, map.interText, map);
	SetInterText(levelinfo, NAME_Secret, map.interTextSecret, map);

	if (map.noIntermission) levelinfo->flags |= LEVEL_NOINTERMISSION;
	// [rc4l] UMAPINFO maps ignore the clusters' texts unless the map asks for them.
	if (!(levelinfo->flags3 & LEVEL3_FORCECLUSTERTEXT)) levelinfo->flags3 |= LEVEL3_NOCLUSTERTEXT;
	const PlayerActionBits bits = { LEVEL_JUMP_NO, LEVEL_CROUCH_NO, LEVEL_FREELOOK_NO, LEVEL_FREELOOK_YES };
	levelinfo->flags = ComputeUMapPlayerActionFlags(levelinfo->flags, map.jumping, map.crouching, map.freeAim, bits);
}

} // namespace

void ParseUMapInfo(int lump)
{
	FMemLump data = Wads.ReadLump(lump);
	std::vector<MapEntry> parsed;
	ParseError error;
	if (!ComputeParseUMapInfo((const char *)data.GetMem(), size_t(Wads.LumpLength(lump)), parsed, error))
	{
		I_Error("Script error, \"%s\" line %d:\n%s\n", Wads.GetLumpFullPath(lump).GetChars(), error.line, error.message.c_str());
	}
	for (const MapEntry &entry : parsed)
		for (const EpisodeLine &line : entry.episodes) ApplyEpisode(entry, line);
	ComputeMergeUMapEntries(g_pending, parsed);
}

void CommitUMapInfo(level_info_t *defaultinfo)
{
	for (const MapEntry &map : g_pending)
	{
		level_info_t *levelinfo = FindLevelInfo(map.mapName.c_str(), false);
		if (levelinfo == NULL)
		{
			levelinfo = &wadlevelinfos[wadlevelinfos.Reserve(1)];
			*levelinfo = *defaultinfo;
			levelinfo->id24_levelnum = zx::interlevel::ComputeId24LevelNum(map.mapName.c_str());	// [Doruk-Aksoy] a map UMAPINFO alone defines keeps its name's ID24 number
		}
		Apply(levelinfo, map);
	}
	g_pending.clear();
	g_pending.shrink_to_fit();
}

}} // namespace zx::umapinfo
