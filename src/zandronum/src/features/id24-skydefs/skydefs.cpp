// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-skydefs/skydefs.h"

#include "doomdef.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "r_defs.h"
#include "r_sky.h"
#include "r_state.h"
#include "v_palette.h"
#include "v_text.h"
#include "w_wad.h"
#include "textures/textures.h"
#include "features/hwrender/computation/skylook_compute.h"   // [Doruk-Aksoy] kSkyDefFlag, the sector sky a mapped flat gets

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace skydefs {

namespace {

// [Doruk-Aksoy] How many steps a fire catches up at once after a long frame.
const int kFireCatchUp = 8;

// [Doruk-Aksoy] A fire sky's texture: the fire's pixels in place of its own, so every surface naming the texture burns, as the spec has it.
class FFireSkyTexture : public FTexture
{
public:
	FFireSkyTexture(FTexture *source, const SkyDef &sky)
		: Source(source), Spans(NULL), Palette(sky.firePalette), UpdateTics(ComputeFireUpdateTics(sky.fireUpdateTime, TICRATE)), Next(0)
	{
		CopyInfo(source);
		bNoRemap0 = source->bNoRemap0;
		gl_info.Material[0] = gl_info.Material[1] = gl_info.Material[2] = NULL;
		gl_info.SystemTexture[0] = gl_info.SystemTexture[1] = NULL;
		ComputeFireInit(Fire, Width, Height, (int)Palette.size());
		Pixels.resize(size_t(Width) * Height);
		Fill();
	}

	~FFireSkyTexture()
	{
		if (Spans != NULL) FreeSpans(Spans);
		delete Source;
	}

	const BYTE *GetPixels() { return Pixels.data(); }

	const BYTE *GetColumn(unsigned int column, const Span **spans_out)
	{
		column %= Width;
		if (spans_out != NULL)
		{
			if (Spans == NULL) Spans = CreateSpans(Pixels.data());
			*spans_out = Spans[column];
		}
		return Pixels.data() + column * Height;
	}

	// [Doruk-Aksoy] The fire is the texture's only copy, so it is never let go.
	void Unload() {}

	// [Doruk-Aksoy] True when steps ran.
	bool Step(int now)
	{
		const int steps = ComputeFireStepsDue(now, Next, UpdateTics, kFireCatchUp);
		for (int i = 0; i < steps; i++) ComputeFireStep(Fire);
		if (steps > 0) Fill();
		Steps += steps;
		return steps > 0;
	}

	// [Doruk-Aksoy] Its steps since it was lit, a hash of its pixels, and how many pixels are none of its palette's colours.
	void Report() const
	{
		uint32_t hash = 2166136261u;
		int stray = 0;
		for (BYTE p : Pixels)
		{
			hash = (hash ^ p) * 16777619u;
			bool known = false;
			for (int c : Palette) known = known || p == c || p == GPalette.Remap[c];
			stray += known ? 0 : 1;
		}
		Printf("skyfire %s: %dx%d steps %d hash %08x stray %d\n", Name.GetChars(), Width, Height, Steps, hash, stray);
	}

private:
	// [Doruk-Aksoy] The fire's palette indices, colour 0 remapped as every opaque texture's is unless the texture is a foreground's.
	void Fill()
	{
		ComputeFirePixels(Fire, Palette, Pixels.data());
		if (!bNoRemap0) for (BYTE &p : Pixels) p = GPalette.Remap[p];
		if (Spans != NULL) { FreeSpans(Spans); Spans = NULL; }
	}

	FTexture *Source;
	Span **Spans;
	std::vector<int> Palette;
	int UpdateTics, Next;
	int Steps = 0;
	FireState Fire;
	std::vector<BYTE> Pixels;
};

SkyDefs g_defs;
std::vector<int> g_skyOfTexture;      // [Doruk-Aksoy] each texture index's sky entry, -1 for none
std::vector<int> g_foreground;        // [Doruk-Aksoy] each sky entry's foreground texture index
std::vector<int> g_flatSky;           // [Doruk-Aksoy] each flat mapping's sky texture index
std::vector<FFireSkyTexture *> g_fires;
int g_lastFireTic = 0;                // [Doruk-Aksoy] the level clock the fires last stepped to

FTextureID WallTexture(const std::string &name)
{
	return TexMan.CheckForTexture(name.c_str(), FTexture::TEX_Wall);
}

int IndexOf(FTextureID id)
{
	return id.isValid() ? id.GetIndex() : -1;
}

} // namespace

void Load()
{
	// [Doruk-Aksoy] TexMan.Init frees its textures, the fires among them, before running again.
	g_defs = SkyDefs();
	g_skyOfTexture.assign(TexMan.NumTextures(), -1);
	g_foreground.clear();
	g_flatSky.clear();
	g_fires.clear();
	const int lump = Wads.CheckNumForName("SKYDEFS");
	if (lump < 0) return;
	std::string error;
	if (!ComputeSkyDefsRead(Wads.ReadLump(lump).GetString().GetChars(), g_defs, error))
	{
		Printf(TEXTCOLOR_RED "%s\n", error.c_str());
		return;
	}
	std::vector<FTextureID> fires;
	for (size_t i = 0; i < g_defs.skies.size(); i++)
	{
		const SkyDef &sky = g_defs.skies[i];
		const FTextureID texture = WallTexture(sky.background.name);
		const FTextureID foreground = sky.type == kSkyWithForeground ? WallTexture(sky.foreground.name) : FNullTextureID();
		g_foreground.push_back(IndexOf(foreground));
		if (!texture.isValid())
		{
			Printf(TEXTCOLOR_ORANGE "SKYDEFS: no texture %s\n", sky.background.name.c_str());
			continue;
		}
		// [Doruk-Aksoy] The first entry for a texture is its sky.
		if (g_skyOfTexture[texture.GetIndex()] >= 0) continue;
		g_skyOfTexture[texture.GetIndex()] = (int)i;
		if (foreground.isValid()) TexMan[foreground]->SetFrontSkyLayer();
		if (sky.type == kSkyFire) fires.push_back(texture);
	}
	// [Doruk-Aksoy] Fires after every foreground is marked, so a fire shown as a foreground keeps its colour 0 clear.
	for (FTextureID texture : fires)
	{
		FFireSkyTexture *fire = new FFireSkyTexture(TexMan[texture], g_defs.skies[g_skyOfTexture[texture.GetIndex()]]);
		TexMan.ReplaceTexture(texture, fire, false);
		g_fires.push_back(fire);
	}
	for (const FlatMapDef &map : g_defs.flatMaps) g_flatSky.push_back(IndexOf(WallTexture(map.sky)));
}

const SkyDef *SkyOf(int texture)
{
	if (texture < 0 || texture >= (int)g_skyOfTexture.size() || g_skyOfTexture[texture] < 0) return nullptr;
	return &g_defs.skies[g_skyOfTexture[texture]];
}

int ForegroundTextureOf(const SkyDef &sky)
{
	const size_t at = size_t(&sky - g_defs.skies.data());
	return at < g_foreground.size() ? g_foreground[at] : -1;
}

int FlatMapSky(int mapping)
{
	return mapping >= 0 && mapping < (int)g_flatSky.size() ? g_flatSky[mapping] : -1;
}

void ApplyFlatMaps()
{
	for (size_t m = 0; m < g_defs.flatMaps.size(); m++)
	{
		const FTextureID flat = TexMan.CheckForTexture(g_defs.flatMaps[m].flat.c_str(), FTexture::TEX_Flat);
		if (!flat.isValid() || g_flatSky[m] < 0) continue;
		for (int i = 0; i < numsectors; i++)
		{
			sector_t &sec = sectors[i];
			bool mapped = false;
			for (int pos = sector_t::floor; pos <= sector_t::ceiling; pos++)
			{
				if (sec.GetTexture(pos) != flat) continue;
				sec.SetTexture(pos, skyflatnum);
				mapped = true;
			}
			// [Doruk-Aksoy] A sector has one sky, so a floor and ceiling mapped apart show the later mapping's.
			if (mapped) sec.sky = zx::hwrender::kSkyDefFlag | (int)m;
		}
	}
}

void StepFires(int now, void (*changed)(FTexture *texture))
{
	for (FFireSkyTexture *fire : g_fires)
		if (fire->Step(now) && changed != nullptr) changed(fire);
	g_lastFireTic = now;
}

}} // namespace zx::skydefs

// [Doruk-Aksoy] Each fire sky's steps, pixel hash and colours outside its palette, which the id24skydefs scenario reads.
DIAG_ONLY_CCMD(fua_skyfires)
{
	for (const zx::skydefs::FFireSkyTexture *fire : zx::skydefs::g_fires) fire->Report();
	Printf("skyfires: %d at tic %d\n", (int)zx::skydefs::g_fires.size(), zx::skydefs::g_lastFireTic);
}
