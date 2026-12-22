// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ported from uzdoom@6d6196388e33 (FTextureManager::AdjustSpriteOffsets); FUA has one renderer kind, so r_spriteadjust's hardware bit decides.

#include <cstdint>
#include <set>

#include "doomtype.h"
#include "c_cvars.h"
#include "sc_man.h"
#include "w_wad.h"
#include "textures/textures.h"
#include "features/materials/material.h"
#include "features/sprite-offsets/spriteoffsets.h"
#include "features/sprite-offsets/computation/sprofs_compute.h"

CUSTOM_CVAR(Int, r_spriteadjust, 2, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	FMaterial::RelayoutAll();
}

namespace zx { namespace spriteoffsets {

namespace {

// [Doruk-Aksoy] The sprites whose IWAD frames a later file replaces some of, which "iwad" entries leave alone.
std::set<uint32_t> PartlyReplacedSprites(int iwad)
{
	std::set<uint32_t> replaced;
	const int last = Wads.GetLastLump(iwad);
	for (int i = Wads.GetFirstLump(iwad); i <= last; i++)
	{
		if (Wads.GetLumpNamespace(i) != ns_sprites) continue;
		char name[9];
		Wads.GetLumpName(name, i);
		name[8] = 0;
		const FTextureID texid = TexMan.CheckForTexture(name, FTexture::TEX_Sprite, 0);
		if (texid.isValid() && Wads.GetLumpFile(TexMan.ByIndex(texid.GetIndex())->GetSourceLump()) > iwad)
		{
			replaced.insert(ComputeSpriteKey(name));
		}
	}
	return replaced;
}

} // namespace

void Apply()
{
	const int iwad = FWadCollection::IWAD_FILENUM;
	const std::set<uint32_t> replaced = PartlyReplacedSprites(iwad);
	int lump, lastlump = 0;
	while ((lump = Wads.FindLump("SPROFS", &lastlump, false)) != -1)
	{
		FScanner sc;
		sc.OpenLumpNum(lump);
		sc.SetCMode(true);
		const int sprofsFile = Wads.GetLumpFile(lump);
		while (sc.GetString())
		{
			const FTextureID texno = TexMan.CheckForTexture(sc.String, FTexture::TEX_Sprite);
			sc.MustGetStringName(",");
			sc.MustGetNumber();
			const int x = sc.Number;
			sc.MustGetStringName(",");
			sc.MustGetNumber();
			const int y = sc.Number;
			SprofsScope scope = ComputeSprofsScope(nullptr);
			if (sc.CheckString(","))
			{
				sc.MustGetString();
				scope = ComputeSprofsScope(sc.String);
			}
			if (!texno.isValid()) continue;
			FTexture *tex = TexMan.ByIndex(texno.GetIndex());
			const int source = tex->GetSourceLump();
			if (source < 0 || source >= Wads.GetNumLumps()) continue;
			const bool partly = replaced.count(ComputeSpriteKey(tex->Name.GetChars())) != 0;
			if (!ComputeSprofsApplies(scope, Wads.GetLumpFile(source), sprofsFile, iwad, iwad, partly)) continue;
			tex->SpriteLeftOffset = (SWORD)x;
			tex->SpriteTopOffset = (SWORD)y;
			tex->bSpriteOffsets = true;
		}
	}
}

}} // namespace zx::spriteoffsets
