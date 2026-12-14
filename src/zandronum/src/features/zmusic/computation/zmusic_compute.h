// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
// [Doruk-Aksoy] Pure parts of the ZMusic glue (features/zmusic), ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2's src/common/audio/music.
#ifndef ZX_ZMUSIC_COMPUTE_H
#define ZX_ZMUSIC_COMPUTE_H

#include <cstddef>
#include <cstdint>

// [Doruk-Aksoy] ZMusic's EMidiDevice values, mirrored so these helpers need no zmusic.h.
enum
{
	ZX_ZMDEV_DEFAULT = -1,
	ZX_ZMDEV_STANDARD = 0,
	ZX_ZMDEV_OPL = 1,
	ZX_ZMDEV_SNDSYS = 2,
	ZX_ZMDEV_TIMIDITY = 3,
	ZX_ZMDEV_FLUIDSYNTH = 4,
	ZX_ZMDEV_GUS = 5,
	ZX_ZMDEV_WILDMIDI = 6,
	ZX_ZMDEV_ADL = 7,
	ZX_ZMDEV_OPN = 8,
};

// [Doruk-Aksoy] ZMusic's soundfont types (SF_SF2 and the rest), mirrored likewise.
enum
{
	ZX_SF_SF2 = 1,
	ZX_SF_GUS = 2,
	ZX_SF_WOPL = 4,
	ZX_SF_WOPN = 8,
};

// [Doruk-Aksoy] snd_mididevice's default, FluidSynth's ID in ZMusic's device list, as in UZDoom.
const int ZX_MIDI_DEFAULT_DEVICE_ID = -5;

struct MusicStreamFormat
{
	int bufferBytes;
	int flags;
};

// [Doruk-Aksoy] The engine stream for a song: always float, twice the library's buffer when it hands out 16-bit samples, mono or stereo as the song is.
MusicStreamFormat ComputeMusicStreamFormat(int libraryBufferBytes, bool isFloat, bool mono);

// [Doruk-Aksoy] Widens count 16-bit samples to float in -1..1.
void ComputeMusicInt16ToFloat(const int16_t *in, float *out, int count);

// [Doruk-Aksoy] I_SetMusicVolume's factor, held to 0-2.
float ComputeMusicRelativeVolume(double factor);

// [Doruk-Aksoy] writewave's device argument as a ZX_ZMDEV value, false for a name ZMusic has no device for.
bool ComputeMidiDeviceFromName(const char *name, int *device);

// [Doruk-Aksoy] uzdoom: a SNDINFO $mididevice name as a ZX_ZMDEV value, "fmod" still read as the sound system, false for an unknown name.
bool ComputeSndinfoMidiDevice(const char *name, int *device);

struct MidiDeviceCvarSetting
{
	int value;
	bool warn;
};

// [Doruk-Aksoy] A ZX_ZMDEV value's name as ZMusic's fallback message gives it, "Default" for MDEV_DEFAULT or a value out of range.
const char *ComputeMusicDeviceName(int device);

// [Doruk-Aksoy] snd_mididevice kept to an ID in ZMusic's device list, else the default, with a warning unless the value was 0 or -1.
MidiDeviceCvarSetting ComputeMidiDeviceSetting(int value, const int *ids, int count);

// [Doruk-Aksoy] mod_samplerate kept to 0 (the output rate) or one of the rates DUMB plays at.
int ComputeModSampleRate(int rate);

// [Doruk-Aksoy] A zip, which is a GUS patch set only if it holds a timidity.cfg.
const int ZX_SF_MAYBE_ZIP = 0x100;

// [Doruk-Aksoy] What a file's first 16 bytes make it: a ZX_SF type, ZX_SF_MAYBE_ZIP, or 0.
int ComputeSoundFontHeaderType(const uint8_t *head, size_t length);

struct SoundFontEntry
{
	const char *name;    // [Doruk-Aksoy] The file name without its extension.
	const char *nameExt; // [Doruk-Aksoy] The file name with it.
	int type;
};

// [Doruk-Aksoy] The soundfont a name picks among allowed types: the first matching either name, any for an empty name, else the first allowed, -1 for none.
int ComputeSoundFontPick(const SoundFontEntry *list, int count, const char *name, int allowedTypes);

// [Doruk-Aksoy] The soundfont every package ships, found when no SoundfontSearch.Directories path held any.
extern const char *const ZX_BUNDLED_SOUNDFONT;

// [Doruk-Aksoy] The name fluid_patchset and timidity_config pick it by, as UZDoom's pick its uzdoom.sf2.
extern const char *const ZX_BUNDLED_SOUNDFONT_NAME;

// [Doruk-Aksoy] UZDoom's IsAbsPath: a path starting at a slash, or on Windows also at a backslash or a drive letter.
bool ComputeIsAbsolutePath(const char *path, bool windows);

#endif // ZX_ZMUSIC_COMPUTE_H
