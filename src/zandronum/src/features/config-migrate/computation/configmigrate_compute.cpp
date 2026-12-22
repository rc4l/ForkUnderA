// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] See configmigrate_compute.h.

#include "features/config-migrate/computation/configmigrate_compute.h"

#include <cstdlib>
#include <cstring>

namespace zx { namespace configmigrate {

namespace
{
	// [Doruk-Aksoy] One row per reset; a new row takes the next version.
	const ConfigReset kResets[] =
	{
		{ 1, "cl_fua_replay" },   // [Doruk-Aksoy] Instant replay turned default off, so configs that saved it on go back off.
		{ 2, "net_zstd_level" },   // [Doruk-Aksoy] Packet compression dropped from 12 to 1, so configs that saved 12 take the cheaper level.
		{ 4, "opl_core" },         // [Doruk-Aksoy] The OPL synth turned default to Nuked OPL3, so configs that saved the MAME OPL2 core take it.
		{ 4, "snd_mididevice" },   // [Doruk-Aksoy] MIDI turned default to FluidSynth, so configs that picked OPL by hand hear it once.
		{ 5, "fluid_reverb" },     // [Doruk-Aksoy] FluidSynth's reverb turned default off with ZMusic, as in UZDoom.
		{ 5, "fluid_chorus" },     // [Doruk-Aksoy] FluidSynth's chorus turned default off with ZMusic, as in UZDoom.
		{ 6, "r_seamless" },       // [Doruk-Aksoy] Seamless walls turned default on, so configs that saved the old off take it.
		{ 7, "sv_autocompat" },    // [Doruk-Aksoy] Autocompat turned default on, as in UZDoom, so configs that saved the old off take it.
		{ 8, "r_lightmode" },        // [Doruk-Aksoy] Software lighting (8) turned default, as UZDoom's gl_lightmode 1 is.
		{ 8, "r_fogmode" },          // [Doruk-Aksoy] Radial fog turned default, as UZDoom's gl_fogmode is.
		{ 8, "con_scaletext" },      // [Doruk-Aksoy] Text scaling turned default on, as UZDoom's con_scaletext 0 scales by the screen.
		{ 8, "con_virtualwidth" },   // [Doruk-Aksoy] The virtual text screen turned default automatic (0), UZDoom's uiscale.
		{ 8, "con_virtualheight" },  // [Doruk-Aksoy] The same for its height.
	};
	const size_t kResetCount = sizeof(kResets) / sizeof(kResets[0]);

	// [Doruk-Aksoy] One row per renamed section; a new row takes the next version.
	const ConfigRename kRenames[] =
	{
		// [Doruk-Aksoy] uzdoom@8b0dd1376 -- Doom's IWADs file under doom.id, so their autoload sections move there.
		{ 3, "doom.doom1.bfg.Autoload", "doom.id.doom1.bfg.Autoload" },
		{ 3, "doom.doom1.ultimate.Autoload", "doom.id.doom1.ultimate.Autoload" },
		{ 3, "doom.doom1.registered.Autoload", "doom.id.doom1.registered.Autoload" },
		{ 3, "doom.doom2.tnt.Autoload", "doom.id.doom2.tnt.Autoload" },
		{ 3, "doom.doom2.plutonia.Autoload", "doom.id.doom2.plutonia.Autoload" },
		{ 3, "doom.doom2.bfg.Autoload", "doom.id.doom2.bfg.Autoload" },
		{ 3, "doom.doom2.commercial.Autoload", "doom.id.doom2.commercial.Autoload" },
	};
	const size_t kRenameCount = sizeof(kRenames) / sizeof(kRenames[0]);

	// [Doruk-Aksoy] The highest version among a table's rows.
	template <class Row> int MaxVersion(const Row *table, size_t count)
	{
		int version = 0;
		for (size_t i = 0; i < count; i++)
		{
			if (table[i].version > version) version = table[i].version;
		}
		return version;
	}
}

int ComputeConfigVersion()
{
	const int resets = ComputeConfigVersion(kResets, kResetCount);
	const int renames = ComputeConfigVersion(kRenames, kRenameCount);
	return resets > renames ? resets : renames;
}

int ComputeConfigVersion(const ConfigReset *table, size_t count)
{
	return MaxVersion(table, count);
}

int ComputeConfigVersion(const ConfigRename *table, size_t count)
{
	return MaxVersion(table, count);
}

int ComputeConfigLastVersion(const char *saved)
{
	if (saved == NULL) return 0;
	char *end = NULL;
	const long value = strtol(saved, &end, 10);
	if (end == saved || *end != '\0' || value < 0 || value > 1000000) return 0;
	return static_cast<int>(value);
}

std::vector<const char *> ComputeConfigResets(int lastVersion)
{
	return ComputeConfigResets(kResets, kResetCount, lastVersion);
}

std::vector<const char *> ComputeConfigResets(const ConfigReset *table, size_t count, int lastVersion)
{
	std::vector<const char *> out;
	for (size_t i = 0; i < count; i++)
	{
		if (table[i].version <= lastVersion) continue;
		bool seen = false;
		for (const char *name : out)
		{
			if (strcmp(name, table[i].cvar) == 0) { seen = true; break; }
		}
		if (!seen) out.push_back(table[i].cvar);
	}
	return out;
}

std::vector<ConfigRename> ComputeConfigRenames(int lastVersion)
{
	return ComputeConfigRenames(kRenames, kRenameCount, lastVersion);
}

std::vector<ConfigRename> ComputeConfigRenames(const ConfigRename *table, size_t count, int lastVersion)
{
	std::vector<ConfigRename> out;
	for (size_t i = 0; i < count; i++)
	{
		if (table[i].version > lastVersion) out.push_back(table[i]);
	}
	return out;
}

}} // namespace zx::configmigrate
