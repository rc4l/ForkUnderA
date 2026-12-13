// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/music_midi_base.cpp, the MIDI device list ZMusic reports.
/*
** music_midi_base.cpp
**
**---------------------------------------------------------------------------
** Copyright 1998-2010 Randy Heit
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**---------------------------------------------------------------------------
*/

#include <cfloat>
#include <cstdint>
#include <vector>

#include "c_cvars.h"
#include "c_dispatch.h"
#include "doomtype.h"
#include "menu/menu.h"
#include "s_sound.h"
#include "v_text.h"
#include "sound/i_music.h"
#include "features/zmusic/music.h"
#include "features/zmusic/soundfonts.h"
#include "features/zmusic/computation/zmusic_compute.h"

void I_BuildMIDIMenuList(FOptionValues *opt)
{
	int amount;
	auto list = ZMusic_GetMidiDevices(&amount);

	for (int i = 0; i < amount; i++)
	{
		FOptionValues::Pair *pair = &opt->mValues[opt->mValues.Reserve(1)];
		pair->Text = list[i].Name;
		pair->Value = (double)list[i].ID;
	}
}

// [Doruk-Aksoy] uzdoom: InitMusicMenus' patch set and bank pickers, as option lists, since this engine's menus have no command submenus filled at run time.
void I_BuildMusicMenuLists()
{
	static const struct { const char *list; int types; } pickers[] =
	{
		{ "GusConfigs", SF_GUS },
		{ "WildMidiConfigs", SF_GUS },
		{ "TimidityConfigs", SF_SF2 | SF_GUS },
		{ "FluidPatchsets", SF_SF2 },
		{ "AdlCustomBanks", SF_WOPL },
		{ "OpnCustomBanks", SF_WOPN },
	};
	const TArray<FSoundFontInfo> &fonts = sfmanager.GetList();
	for (const auto &p : pickers)
	{
		FOptionValues **opt = OptionValues.CheckKey(p.list);
		if (opt == nullptr) continue;
		for (unsigned i = 0; i < fonts.Size(); i++)
		{
			if (!(fonts[i].type & p.types)) continue;
			FOptionValues::Pair *pair = &(*opt)->mValues[(*opt)->mValues.Reserve(1)];
			pair->Text = fonts[i].mName;
			pair->Text.ReplaceChars('_', ' ');
			pair->TextValue = fonts[i].mName;
			pair->Value = DBL_MAX;
		}
		// [Doruk-Aksoy] Last and only beside a file, since a list whose first value is empty is read as a numeric one.
		if ((*opt)->mValues.Size() == 0) continue;
		FOptionValues::Pair *pair = &(*opt)->mValues[(*opt)->mValues.Reserve(1)];
		pair->Text = "Default";
		pair->TextValue = "";
		pair->Value = DBL_MAX;
	}

	FOptionValues **opt = OptionValues.CheckKey("AdlBanks");
	if (opt != nullptr)
	{
		const char *const *names;
		const int count = ZMusic_GetADLBanks(&names);
		for (int i = 0; i < count; i++)
		{
			FOptionValues::Pair *pair = &(*opt)->mValues[(*opt)->mValues.Reserve(1)];
			pair->Text = names[i];
			pair->Value = i;
		}
	}
}

static void PrintMidiDevice(int id, const char *name, uint16_t tech);

CCMD(snd_listmididevices)
{
	int amount;
	auto list = ZMusic_GetMidiDevices(&amount);

	for (int i = 0; i < amount; i++)
	{
		PrintMidiDevice(list[i].ID, list[i].Name, list[i].Technology);
	}
}

CUSTOM_CVAR(Int, snd_mididevice, ZX_MIDI_DEFAULT_DEVICE_ID, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	int amount;
	auto list = ZMusic_GetMidiDevices(&amount);
	std::vector<int> ids;
	for (int i = 0; i < amount; i++) ids.push_back(list[i].ID);

	const MidiDeviceCvarSetting s = ComputeMidiDeviceSetting(self, ids.data(), (int)ids.size());
	if (s.value != self)
	{
		// [Doruk-Aksoy] uzdoom: 0 and -1 change quietly, so a list without them prints no message every start.
		if (s.warn) Printf("ID out of range. Using default device.\n");
		self = s.value;
		return;
	}
	if (ChangeMusicSetting(zmusic_snd_mididevice, nullptr, self)) S_MIDIDeviceChanged();
}

static void PrintMidiDevice(int id, const char *name, uint16_t tech)
{
	if (id == snd_mididevice)
	{
		Printf(TEXTCOLOR_BOLD);
	}
	Printf("% 2d. %s : ", id, name);
	switch (tech)
	{
	case MIDIDEV_MIDIPORT:  Printf("MIDIPORT");  break;
	case MIDIDEV_SYNTH:     Printf("SYNTH");     break;
	case MIDIDEV_SQSYNTH:   Printf("SQSYNTH");   break;
	case MIDIDEV_FMSYNTH:   Printf("FMSYNTH");   break;
	case MIDIDEV_MAPPER:    Printf("MAPPER");    break;
	case MIDIDEV_WAVETABLE: Printf("WAVETABLE"); break;
	case MIDIDEV_SWSYNTH:   Printf("SWSYNTH");   break;
	}
	Printf(TEXTCOLOR_NORMAL "\n");
}
