// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mapinfo-id24-interlevel/interlevel.h"

#include <cstddef>
#include <string>
#include <vector>

#include "features/mapinfo-id24-interlevel/computation/interlevel_compute.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "doomdef.h"
#include "g_level.h"
#include "m_random.h"
#include "textures/textures.h"
#include "v_text.h"
#include "v_video.h"
#include "w_wad.h"

namespace zx { namespace interlevel {

namespace {

struct LoadedAnim
{
	std::vector<FTexture *> frames;
	AnimRun run;
};

InterlevelDef g_def;
std::vector<std::vector<LoadedAnim>> g_anims;	// [Doruk-Aksoy] one list per layer of g_def
FTexture *g_background = NULL;
bool g_active = false;
std::string g_lumpName;
std::vector<std::vector<int>> g_shown;	// [Doruk-Aksoy] each anim's frame the last draw showed, or -1, for fua_interlevel

FTexture *FindPicture(const std::string &name)
{
	FTextureID id = TexMan.CheckForTexture(name.c_str(), FTexture::TEX_MiscPatch, FTextureManager::TEXMAN_TryAny);
	return id.isValid() ? TexMan[id] : NULL;
}

// [Doruk-Aksoy] Reads the lump and finds its music and pictures, or names what is missing.
bool Read(const char *lumpname, std::string &error)
{
	const int lump = Wads.CheckNumForFullName(lumpname, true);
	if (lump < 0)
	{
		error = std::string("Intermission animation lump ") + lumpname + " not found!";
		return false;
	}
	const FString text = Wads.ReadLump(lump).GetString();
	// [Doruk-Aksoy] The lump's own length, since a lump string counts its terminating zero.
	if (!ComputeInterlevelRead(std::string(text.GetChars(), size_t(Wads.LumpLength(lump))), Wads.GetLumpFullPath(lump).GetChars(), TICRATE, g_def, error))
		return false;
	if (Wads.CheckNumForFullName(g_def.music.c_str(), true, ns_music) < 0)
	{
		error = "Music lump " + g_def.music + " not found!";
		return false;
	}
	g_background = FindPicture(g_def.background);
	if (g_background == NULL)
	{
		error = "Texture " + g_def.background + " not found!";
		return false;
	}
	g_anims.resize(g_def.layers.size());
	for (size_t l = 0; l < g_def.layers.size(); l++)
	{
		for (const Anim &anim : g_def.layers[l].anims)
		{
			LoadedAnim loaded;
			for (const Frame &frame : anim.frames)
			{
				FTexture *pic = FindPicture(frame.image);
				if (pic == NULL)
				{
					error = "Texture '" + frame.image + "' not found!";
					return false;
				}
				loaded.frames.push_back(pic);
			}
			loaded.run = ComputeInterAnimStart(anim, M_Random.GenRand32());
			g_anims[l].push_back(loaded);
		}
	}
	return true;
}

// [Doruk-Aksoy] What the conditions ask of this screen's map, which is the next one when entering.
ConditionState StateFor(bool tally, const char *current, const char *next)
{
	ConditionState s;
	s.tally = tally;
	const char *mapname = tally ? current : next;
	const level_info_t *li = FindLevelInfo(mapname);
	if (li != NULL)
	{
		s.haveLevel = true;
		s.levelNum = li->id24_levelnum ? li->id24_levelnum : li->levelnum;
		s.levelSecret = (li->flags3 & LEVEL3_SECRET) != 0;
	}
	s.secretVisited = SecretLevelVisited();
	for (unsigned i = 0; i < wadlevelinfos.Size(); i++)
	{
		const level_info_t &other = wadlevelinfos[i];
		if (!ComputeInterSameEpisode(mapname, other.MapName)) continue;
		LevelVisit visit;
		visit.levelNum = other.id24_levelnum ? other.id24_levelnum : other.levelnum;
		visit.visited = (other.flags & LEVEL_VISITED) != 0;
		s.levels.push_back(visit);
	}
	return s;
}

} // namespace

void ClearScreen()
{
	g_def = InterlevelDef();
	g_anims.clear();
	g_background = NULL;
	g_active = false;
	g_lumpName.clear();
	g_shown.clear();
}

bool LoadScreen(level_info_t *info, bool entering)
{
	ClearScreen();
	if (info == NULL) return false;
	FString &lumpname = entering ? info->EnterAnim : info->ExitAnim;
	if (lumpname.IsEmpty()) return false;
	std::string error;
	if (!Read(lumpname, error))
	{
		Printf(TEXTCOLOR_RED "Failed to parse intermission anim definition %s: %s.\nFalling back to non-anim definitions.\n",
			lumpname.GetChars(), error.c_str());
		lumpname = "";
		ClearScreen();
		return false;
	}
	g_active = true;
	g_lumpName = lumpname.GetChars();
	return true;
}

bool ScreenActive()
{
	return g_active;
}

FTexture *ScreenBackground()
{
	return g_background;
}

const char *ScreenMusic()
{
	return g_def.music.c_str();
}

void TickScreen(int bcnt)
{
	if (!g_active) return;
	for (size_t l = 0; l < g_anims.size(); l++)
		for (size_t a = 0; a < g_anims[l].size(); a++)
			ComputeInterAnimTick(g_def.layers[l].anims[a], g_anims[l][a].run, bcnt, M_Random.GenRand32());
}

void DrawScreen(bool tally, const char *current, const char *next, double width, double height)
{
	if (!g_active) return;
	const ConditionState state = StateFor(tally, current, next);
	g_shown.assign(g_anims.size(), std::vector<int>());
	for (size_t l = 0; l < g_anims.size(); l++)
	{
		g_shown[l].assign(g_anims[l].size(), -1);
		if (!ComputeInterConditionsMet(g_def.layers[l].conditions, state)) continue;
		for (size_t a = 0; a < g_anims[l].size(); a++)
		{
			const Anim &anim = g_def.layers[l].anims[a];
			if (!ComputeInterConditionsMet(anim.conditions, state)) continue;
			g_shown[l][a] = g_anims[l][a].run.ctr;
			screen->DrawTexture(g_anims[l][a].frames[g_anims[l][a].run.ctr], anim.x, anim.y,
				DTA_VirtualWidthF, width, DTA_VirtualHeightF, height, TAG_DONE);
		}
	}
}

}} // namespace zx::interlevel

// [Doruk-Aksoy] The interlevel on screen and what its last drawn frame showed of each anim, for tests.
DIAG_ONLY_CCMD(fua_interlevel)
{
	using namespace zx::interlevel;
	if (!g_active)
	{
		Printf("interlevel none\n");
		return;
	}
	Printf("interlevel \"%s\" background \"%s\" music \"%s\"\n", g_lumpName.c_str(), g_def.background.c_str(), g_def.music.c_str());
	for (size_t l = 0; l < g_shown.size(); l++)
		for (size_t a = 0; a < g_shown[l].size(); a++)
		{
			if (g_shown[l][a] < 0) Printf("anim %d.%d hidden\n", int(l + 1), int(a + 1));
			else Printf("anim %d.%d frame %d \"%s\"\n", int(l + 1), int(a + 1), g_shown[l][a],
				g_def.layers[l].anims[a].frames[g_shown[l][a]].image.c_str());
		}
}
