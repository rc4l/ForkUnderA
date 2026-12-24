// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which stock extras (lights.pk3, brightmaps.pk3) load, and the Doom filter names they are filed under, as UZDoom decides both.

#ifndef ZX_STOCKEXTRAS_COMPUTE_H
#define ZX_STOCKEXTRAS_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace stockextras {

// [Doruk-Aksoy] What one stock extra's loading turns on: a mod's GAMEINFO (-1 unset, 0 off, 1 on), the player's autoload setting, its own -no switch, -noextras, a shareware IWAD, a dedicated server and a client starting up to join one.
struct StockExtraIn
{
	int gameInfoSays;
	bool autoload;
	bool switchedOff;
	bool noExtras;
	bool shareware;
	bool dedicated;
	bool connecting;
};

// [Doruk-Aksoy] Whether the extra loads: never for shareware, always for a dedicated server that checks clients' copies against its own, never for a joining client (it loads only the server's files), -noextras or its own switch, else as GAMEINFO says, else as the player's setting says.
bool ComputeLoadStockExtra(const StockExtraIn &in);

// [Doruk-Aksoy] The pre-doom.id filter a Doom IWAD's falls back to (doom.id.doom2.tnt to doom.doom2.tnt), empty for any other (uzdoom@8b0dd1376).
std::string ComputeLegacyDoomFilter(const std::string &filter);

// [Doruk-Aksoy] How many stock extras there are, lights.pk3 then brightmaps.pk3.
const int kStockExtraCount = 2;

// [Doruk-Aksoy] Which stock extra a loaded file is by its name, 0 lights.pk3, 1 brightmaps.pk3, -1 neither.
int ComputeStockExtraIndex(const std::string &path);

// [Doruk-Aksoy] The protected-lump strings a join may hash to: the main lumps followed by every subset of the extras' own, all of them first.
std::vector<std::string> ComputeStockExtraAuthStrings(const std::string &main, const std::vector<std::string> &extras);

}} // namespace zx::stockextras

#endif // ZX_STOCKEXTRAS_COMPUTE_H
