// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/zmusic/computation/zmusic_compute.h"
#include "features/openal-sound/computation/oal_format_compute.h"

#include <cstring>

#ifdef _WIN32
#define zx_stricmp _stricmp
#else
#include <strings.h>
#define zx_stricmp strcasecmp
#endif

extern const char *const ZX_BUNDLED_SOUNDFONT = "$PROGDIR/soundfonts/GeneralUser-GS.sf2";
extern const char *const ZX_BUNDLED_SOUNDFONT_NAME = "GeneralUser-GS";

bool ComputeIsAbsolutePath(const char *path, bool windows)
{
	if (path[0] == '/' || (windows && path[0] == '\\')) return true;
	const bool letter = (path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z');
	return windows && letter && path[1] == ':';
}

MusicStreamFormat ComputeMusicStreamFormat(int libraryBufferBytes, bool isFloat, bool mono)
{
	MusicStreamFormat f;
	f.bufferBytes = isFloat ? libraryBufferBytes : libraryBufferBytes * 2;
	f.flags = ZX_STREAM_FLOAT | (mono ? ZX_STREAM_MONO : 0);
	return f;
}

void ComputeMusicInt16ToFloat(const int16_t *in, float *out, int count)
{
	for (int i = 0; i < count; i++)
	{
		out[i] = in[i] * (1.f / 32768.f);
	}
}

float ComputeMusicRelativeVolume(double factor)
{
	if (factor < 0.) return 0.f;
	if (factor > 2.) return 2.f;
	return (float)factor;
}

struct NamedDevice
{
	const char *name;
	int device;
};

// [Doruk-Aksoy] The device a table names, matched without case.
template <size_t N>
static bool FindNamedDevice(const NamedDevice (&names)[N], const char *name, int *device)
{
	for (const auto &n : names)
	{
		if (zx_stricmp(name, n.name) == 0)
		{
			*device = n.device;
			return true;
		}
	}
	return false;
}

bool ComputeMidiDeviceFromName(const char *name, int *device)
{
	static const NamedDevice names[] =
	{
		{ "WildMidi", ZX_ZMDEV_WILDMIDI },
		{ "GUS", ZX_ZMDEV_GUS },
		{ "Timidity", ZX_ZMDEV_TIMIDITY },
		{ "Timidity++", ZX_ZMDEV_TIMIDITY },
		{ "FluidSynth", ZX_ZMDEV_FLUIDSYNTH },
		{ "OPL", ZX_ZMDEV_OPL },
		{ "OPN", ZX_ZMDEV_OPN },
		{ "ADL", ZX_ZMDEV_ADL },
	};
	return FindNamedDevice(names, name, device);
}

bool ComputeSndinfoMidiDevice(const char *name, int *device)
{
	static const NamedDevice names[] =
	{
		{ "timidity", ZX_ZMDEV_TIMIDITY },
		{ "fmod", ZX_ZMDEV_SNDSYS },
		{ "sndsys", ZX_ZMDEV_SNDSYS },
		{ "standard", ZX_ZMDEV_STANDARD },
		{ "opl", ZX_ZMDEV_OPL },
		{ "default", ZX_ZMDEV_DEFAULT },
		{ "fluidsynth", ZX_ZMDEV_FLUIDSYNTH },
		{ "gus", ZX_ZMDEV_GUS },
		{ "wildmidi", ZX_ZMDEV_WILDMIDI },
		{ "adl", ZX_ZMDEV_ADL },
		{ "opn", ZX_ZMDEV_OPN },
	};
	return FindNamedDevice(names, name, device);
}

const char *ComputeMusicDeviceName(int device)
{
	static const char *const names[] = { "System Default", "OPL", "Sound system", "Timidity++", "FluidSynth", "GUS", "WildMidi", "ADL", "OPN" };
	if (device < 0 || device >= (int)(sizeof(names) / sizeof(names[0]))) return "Default";
	return names[device];
}

MidiDeviceCvarSetting ComputeMidiDeviceSetting(int value, const int *ids, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (ids[i] == value) return { value, false };
	}
	return { ZX_MIDI_DEFAULT_DEVICE_ID, value != 0 && value != -1 };
}

int ComputeModSampleRate(int rate)
{
	return (rate == 11025 || rate == 22050 || rate == 44100 || rate == 48000) ? rate : 0;
}

int ComputeSoundFontHeaderType(const uint8_t *head, size_t length)
{
	if (length >= 16 && !memcmp(head, "RIFF", 4) && !memcmp(head + 8, "sfbkLIST", 8)) return ZX_SF_SF2;
	if (length >= 11 && !memcmp(head, "WOPL3-BANK\0", 11)) return ZX_SF_WOPL;
	if (length >= 11 && (!memcmp(head, "WOPN2-BANK\0", 11) || !memcmp(head, "WOPN2-B2NK\0", 11))) return ZX_SF_WOPN;
	if (length >= 2 && !memcmp(head, "PK", 2)) return ZX_SF_MAYBE_ZIP;
	return 0;
}

int ComputeSoundFontPick(const SoundFontEntry *list, int count, const char *name, int allowedTypes)
{
	const bool any = name == nullptr || *name == 0;
	for (int i = 0; i < count; i++)
	{
		if ((allowedTypes & list[i].type) && (any || !zx_stricmp(list[i].name, name) || !zx_stricmp(list[i].nameExt, name))) return i;
	}
	for (int i = 0; i < count; i++)
	{
		if (allowedTypes & list[i].type) return i;
	}
	return -1;
}
