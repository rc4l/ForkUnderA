// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/i_music.cpp, ZMusic's setup, callbacks and commands.
/*
** i_music.cpp
** Plays music
**
**---------------------------------------------------------------------------
** Copyright 1998-2016 Randy Heit
** Copyright 2005-2019 Christoph Oelckers
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**---------------------------------------------------------------------------
*/

#include <cstdint>
#include <cstring>
#include <vector>

#include "c_cvars.h"
#include "c_dispatch.h"
#include "cmdlib.h"
#include "doomtype.h"
#include "i_system.h"
#include "m_argv.h"
#include "s_sound.h"
#include "stats.h"
#include "templates.h"
#include "v_text.h"
#include "w_wad.h"
#include "sound/i_music.h"
#include "sound/i_sound.h"
#include "features/zmusic/music.h"
#include "features/zmusic/soundfonts.h"
#include "features/zmusic/computation/zmusic_compute.h"

EXTERN_CVAR(Int, snd_mididevice)

int nomusic = 0;
static bool MusicDown = true;

CUSTOM_CVAR(Float, snd_musicvolume, 0.5f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (self < 0.f)
		self = 0.f;
	else if (self > 1.f)
		self = 1.f;
	else
	{
		ChangeMusicSetting(zmusic_snd_musicvolume, nullptr, self);
		if (GSnd != nullptr)
		{
			GSnd->SetMusicVolume(clamp<float>(self * relative_volume, 0, 1));
		}
		if (mus_playing.handle != nullptr)
		{
			ZMusic_VolumeChanged(mus_playing.handle);
		}
		else if (!S_IsDecodedSong())
		{
			// [Doruk-Aksoy] uzdoom: music stopped because the volume was 0 starts again.
			S_RestartMusic();
		}
	}
}

CUSTOM_CVAR(Bool, mus_enabled, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	if (self) S_RestartMusic();
	else S_StopMusic(true);
}

static void zmusic_printfunc(int severity, const char *msg)
{
	if (severity >= ZMUSIC_MSG_FATAL)
	{
		I_FatalError("%s", msg);
	}
	else if (severity >= ZMUSIC_MSG_ERROR)
	{
		Printf(TEXTCOLOR_RED "%s\n", msg);
	}
	else if (severity >= ZMUSIC_MSG_WARNING)
	{
		Printf(TEXTCOLOR_YELLOW "%s\n", msg);
	}
	else if (severity >= ZMUSIC_MSG_NOTIFY)
	{
		Printf("%s\n", msg);
	}
	else if (severity >= ZMUSIC_MSG_DEBUG)
	{
		DPrintf("%s\n", msg);
	}
}

static FString strv;
static const char *mus_NicePath(const char *str)
{
	strv = NicePath(str);
	return strv.GetChars();
}

static const char *mus_pathToSoundFont(const char *sfname, int type)
{
	auto info = sfmanager.FindSoundFont(sfname, type);
	return info ? info->mFilename.GetChars() : nullptr;
}

static void *mus_openSoundFont(const char *sfname, int type)
{
	return sfmanager.OpenSoundFont(sfname, type);
}

static ZMusicCustomReader *mus_sfopenfile(void *handle, const char *fn)
{
	return reinterpret_cast<FSoundFontReader *>(handle)->open_interface(fn);
}

static void mus_sfaddpath(void *handle, const char *path)
{
	reinterpret_cast<FSoundFontReader *>(handle)->AddPath(path);
}

static void mus_sfclose(void *handle)
{
	reinterpret_cast<FSoundFontReader *>(handle)->close();
}

// [Doruk-Aksoy] A lump's bytes, or empty when there is no such lump.
static std::vector<uint8_t> ReadWholeLump(int lump)
{
	std::vector<uint8_t> data;
	if (lump < 0) return data;
	data.resize(Wads.LumpLength(lump));
	if (!data.empty()) Wads.ReadLump(lump, data.data());
	return data;
}

static void SetupGenMidi()
{
	// [Doruk-Aksoy] uzdoom: no I_Error, since a game without GENMIDI only loses OPL playback.
	const int lump = Wads.CheckNumForName("GENMIDI", ns_global);
	if (lump < 0)
	{
		Printf("No GENMIDI lump found. OPL playback not available.\n");
		return;
	}
	auto genmidi = ReadWholeLump(lump);
	if (genmidi.size() < 8 + 175 * 36 || memcmp(genmidi.data(), "#OPL_II#", 8)) return;
	ZMusic_SetGenMidi(genmidi.data() + 8);
}

static void SetupWgOpn()
{
	auto data = ReadWholeLump(Wads.CheckNumForFullName("xg.wopn"));
	if (data.empty()) return;
	ZMusic_SetWgOpn(data.data(), (uint32_t)data.size());
}

static void SetupDMXGUS()
{
	int lump = Wads.CheckNumForName("DMXGUSC", ns_global);
	if (lump < 0) lump = Wads.CheckNumForName("DMXGUS", ns_global);
	auto data = ReadWholeLump(lump);
	if (data.empty()) return;
	ZMusic_SetDmxGus(data.data(), (uint32_t)data.size());
}

void I_InitMusic()
{
	static bool setatterm = false;

	I_InitSoundFonts();

	snd_musicvolume.Callback();

	nomusic = !!Args->CheckParm("-nomusic") || !!Args->CheckParm("-nosound") || !!Args->CheckParm("-host");

	snd_mididevice.Callback();

	ZMusicCallbacks callbacks{};

	callbacks.MessageFunc = zmusic_printfunc;
	callbacks.NicePath = mus_NicePath;
	callbacks.PathForSoundfont = mus_pathToSoundFont;
	callbacks.OpenSoundFont = mus_openSoundFont;
	callbacks.SF_OpenFile = mus_sfopenfile;
	callbacks.SF_AddToSearchPath = mus_sfaddpath;
	callbacks.SF_Close = mus_sfclose;

	ZMusic_SetCallbacks(&callbacks);
	SetupGenMidi();
	SetupDMXGUS();
	SetupWgOpn();

	if (!setatterm)
	{
		setatterm = true;
		atterm(I_ShutdownMusic);
	}
	MusicDown = false;
}

void I_ShutdownMusic()
{
	if (MusicDown)
		return;
	MusicDown = true;
	if (mus_playing.handle != nullptr)
	{
		S_StopMusic(true);
	}
}

CCMD(testmusicvol)
{
	if (argv.argc() > 1)
	{
		relative_volume = (float)strtod(argv[1], nullptr);
		snd_musicvolume.Callback();
	}
	// [Doruk-Aksoy] As uzdoom's does, which is how ACS SetMusicVolume's factor can be read back.
	else
		Printf("Current relative volume is %1.2f\n", relative_volume);
}

ADD_STAT(music)
{
	if (mus_playing.handle != nullptr)
	{
		return ZMusic_GetStats(mus_playing.handle);
	}
	if (S_IsDecodedSong())
	{
		return S_DecodedSongStats();
	}
	return "No song playing";
}

// [Doruk-Aksoy] stat music's text in the console, after the MIDI device playing, where a test reads which synth plays.
DIAG_ONLY_CCMD(fua_musicstats)
{
	if (S_IsDecodedSong())
	{
		Printf("Stream decoders: %s\n", S_DecodedSongStats().GetChars());
	}
	else if (mus_playing.handle == nullptr)
	{
		Printf("No song playing\n");
	}
	else if (ZMusic_IsMIDI(mus_playing.handle))
	{
		Printf("%s: %s\n", ComputeMusicDeviceName(ZMusic_GetDeviceType(mus_playing.handle)), ZMusic_GetStats(mus_playing.handle));
	}
	else
	{
		Printf("%s\n", ZMusic_GetStats(mus_playing.handle));
	}
}

static ZMusic_MidiSource GetMIDISource(const char *fn, FString &realName)
{
	realName = fn;
	if (realName.Compare("*") == 0) realName = mus_playing.name;

	int lump = Wads.CheckNumForName(realName, ns_music);
	if (lump < 0) lump = Wads.CheckNumForFullName(realName);
	if (lump < 0)
	{
		Printf("Cannot find MIDI lump %s.\n", realName.GetChars());
		return nullptr;
	}

	auto data = ReadWholeLump(lump);
	if (data.size() < 32)
	{
		Printf("Unable to read lump %s\n", realName.GetChars());
		return nullptr;
	}
	uint32_t id[32 / 4];
	memcpy(id, data.data(), 32);
	auto type = ZMusic_IdentifyMIDIType(id, 32);
	if (type == MIDI_NOTMIDI)
	{
		Printf("%s is not MIDI-based.\n", realName.GetChars());
		return nullptr;
	}

	auto source = ZMusic_CreateMIDISource(data.data(), data.size(), type);
	if (source == nullptr)
	{
		Printf("Unable to open %s: %s\n", realName.GetChars(), ZMusic_GetLastError());
		return nullptr;
	}
	return source;
}

UNSAFE_CCMD(writewave)
{
	if (argv.argc() >= 2 && argv.argc() <= 5)
	{
		FString fileName;
		auto source = GetMIDISource(argv[1], fileName);
		if (source == nullptr)
		{
			Printf("Unable to open %s: %s\n", fileName.GetChars(), ZMusic_GetLastError());
			return;
		}

		int dev = MDEV_DEFAULT;
		if (argv.argc() >= 5 && !ComputeMidiDeviceFromName(argv[4], &dev))
		{
			Printf("%s: Unknown MIDI device\n", argv[4]);
			return;
		}
		// [Doruk-Aksoy] uzdoom: the playing song stops so two synths never play at once.
		MusPlayingInfo savedsong = mus_playing;
		S_StopMusic(true);
		// [Doruk-Aksoy] uzdoom: the Windows system synth cannot dump a wave.
		if (dev == MDEV_DEFAULT && snd_mididevice >= 0) dev = MDEV_FLUIDSYNTH;
		if (!ZMusic_MIDIDumpWave(source, (EMidiDevice)dev,
			argv.argc() < 5 ? nullptr : argv[4],
			fileName.GetChars(),
			argv.argc() < 3 ? 0 : (int)strtol(argv[2], nullptr, 10),
			argv.argc() < 4 ? 0 : (int)strtol(argv[3], nullptr, 10)))
		{
			Printf("MIDI dump of %s failed: %s\n", fileName.GetChars(), ZMusic_GetLastError());
		}
		else
		{
			Printf("Successfully wrote %s\n", fileName.GetChars());
		}

		S_ChangeMusic(savedsong.name, savedsong.baseorder, savedsong.loop, true);
	}
	else
	{
		Printf("Usage: writewave <midi> [subsong] [sample rate] [synth]\n"
			" - use '*' as song name to dump the currently playing song\n"
			" - use 0 for subsong and sample rate to play the default\n");
	}
}

UNSAFE_CCMD(writemidi)
{
	if (argv.argc() != 2)
	{
		Printf("Usage: writemidi <midisong> - use '*' as song name to dump the currently playing song\n");
		return;
	}
	FString fileName;
	auto source = GetMIDISource(argv[1], fileName);
	if (source == nullptr)
	{
		Printf("Unable to open %s: %s\n", fileName.GetChars(), ZMusic_GetLastError());
		return;
	}
	if (!ZMusic_WriteSMF(source, fileName.GetChars(), 1))
	{
		Printf("Unable to write %s\n", fileName.GetChars());
		return;
	}
	Printf("Successfully wrote %s\n", fileName.GetChars());
}
