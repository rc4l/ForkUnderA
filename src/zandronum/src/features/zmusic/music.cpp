// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/music.cpp, the stream, start, pause and close of the playing song.
/*
** music.cpp
**
**---------------------------------------------------------------------------
** Copyright 1998-2016 Randy Heit
** Copyright 2002-2016 Christoph Oelckers
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**---------------------------------------------------------------------------
*/

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "c_cvars.h"
#include "files.h"
#include "s_sound.h"
#include "sound/i_music.h"
#include "sound/i_sound.h"
#include "features/zmusic/music.h"
#include "features/zmusic/filereadermusicinterface.h"
#include "features/zmusic/computation/zmusic_compute.h"

EXTERN_CVAR(Float, snd_musicvolume)
EXTERN_CVAR(Float, fluid_gain)
EXTERN_CVAR(Float, mod_dumb_mastervolume)
EXTERN_CVAR(Int, mod_preferred_player)

MusPlayingInfo mus_playing;
float relative_volume = 1.f;
static float saved_relative_volume = 1.f;
static bool MusicPaused;
static std::unique_ptr<SoundStream> musicStream;
static std::unique_ptr<SoundStream> decodedStream;
static std::vector<int16_t> convert;

// [Doruk-Aksoy] Every song skips ZMusic for the sound system's own stream decoders, as a build without libsndfile and mpg123 plays its digital songs.
CVAR(Bool, fua_music_nozmusic, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

ZMusic_MusicStream S_OpenSong(FileReader *reader, int device, const char *args)
{
	if (fua_music_nozmusic)
	{
		delete reader;
		return nullptr;
	}
	int scratch;
	// [Doruk-Aksoy] uzdoom: the module player is chosen as the song opens, since ZMusic_OpenSong takes no argument for it.
	ChangeMusicSettingInt(zmusic_mod_preferredplayer, mus_playing.handle, *mod_preferred_player, &scratch);
	return ZMusic_OpenSong(GetMusicReader(reader), (EMidiDevice)device, args);
}

static bool FillStream(SoundStream *stream, void *buff, int len, void *userdata)
{
	bool written;
	if (mus_playing.isfloat)
	{
		written = ZMusic_FillStream(mus_playing.handle, buff, len);
	}
	else
	{
		// [Doruk-Aksoy] uzdoom: the stream is always float, so 16-bit songs are widened here.
		convert.resize(len / 4);
		written = ZMusic_FillStream(mus_playing.handle, convert.data(), len / 2);
		ComputeMusicInt16ToFloat(convert.data(), (float *)buff, len / 4);
	}
	if (!written)
	{
		memset(buff, 0, len);
		return false;
	}
	return true;
}

void S_CreateStream()
{
	if (!mus_playing.handle || GSnd == nullptr) return;
	SoundStreamInfoEx fmt;
	ZMusic_GetStreamInfoEx(mus_playing.handle, &fmt);
	mus_playing.isfloat = fmt.mSampleType == SampleType_Float32;
	const MusicStreamFormat sf = ComputeMusicStreamFormat(fmt.mBufferSize, mus_playing.isfloat, fmt.mChannelConfig == ChannelConfig_Mono);
	// [Doruk-Aksoy] uzdoom: a buffer size of 0 means the library plays the song itself, as the Windows system synth does.
	if (sf.bufferBytes > 0)
	{
		musicStream.reset(GSnd->CreateStream(FillStream, sf.bufferBytes, sf.flags, fmt.mSampleRate, nullptr));
		if (musicStream) musicStream->Play(true, 1);
	}
}

void S_PauseStream(bool paused)
{
	if (musicStream) musicStream->SetPaused(paused);
}

void S_StopStream()
{
	if (musicStream)
	{
		musicStream->Stop();
		musicStream.reset();
	}
}

bool S_StartMusicPlaying(ZMusic_MusicStream song, bool loop, float rel_vol, int subsong)
{
	// [Doruk-Aksoy] A new song starts at its own SNDINFO volume and drops a script's factor, as this engine's songs always have (UZDoom keeps the factor).
	if (rel_vol > 0.f) saved_relative_volume = relative_volume = rel_vol;
	ZMusic_Stop(song);
	// [Doruk-Aksoy] uzdoom: the gain settings are sent again so a new song starts with them.
	fluid_gain.Callback();
	mod_dumb_mastervolume.Callback();
	if (!ZMusic_Start(song, subsong, loop))
	{
		return false;
	}
	snd_musicvolume.Callback();
	return true;
}

bool S_PlayDecodedSong(FileReader *reader, bool loop, float rel_vol)
{
	if (GSnd == nullptr)
	{
		delete reader;
		return false;
	}
	std::unique_ptr<SoundStream> stream(GSnd->OpenStream(reader, loop ? SoundStream::Loop : 0));
	if (stream == nullptr || !stream->Play(loop, 1.f)) return false;
	if (rel_vol > 0.f) saved_relative_volume = relative_volume = rel_vol;
	decodedStream = std::move(stream);
	snd_musicvolume.Callback();
	return true;
}

bool S_IsDecodedSong()
{
	return decodedStream != nullptr;
}

bool S_DecodedSongEnded()
{
	return decodedStream != nullptr && decodedStream->IsEnded();
}

FString S_DecodedSongStats()
{
	return decodedStream != nullptr ? decodedStream->GetStats() : FString();
}

void I_SetMusicVolume(double factor)
{
	relative_volume = saved_relative_volume * ComputeMusicRelativeVolume(factor);
	snd_musicvolume.Callback();
}

void S_PauseMusic()
{
	if (mus_playing.handle && !MusicPaused)
	{
		ZMusic_Pause(mus_playing.handle);
		S_PauseStream(true);
		MusicPaused = true;
	}
	else if (decodedStream && !MusicPaused)
	{
		decodedStream->SetPaused(true);
		MusicPaused = true;
	}
}

void S_ResumeMusic()
{
	if (mus_playing.handle && MusicPaused)
	{
		ZMusic_Resume(mus_playing.handle);
		S_PauseStream(false);
		MusicPaused = false;
	}
	else if (decodedStream && MusicPaused)
	{
		decodedStream->SetPaused(false);
		MusicPaused = false;
	}
}

bool S_IsMusicPaused()
{
	return MusicPaused;
}

void S_ResetMusic()
{
	// [Doruk-Aksoy] uzdoom: a song paused as the level ended is stopped, so the next level starts it from the beginning.
	if (MusicPaused) S_StopMusic(true);
	MusicPaused = false;
}

void S_CloseSong()
{
	if (mus_playing.handle != nullptr)
	{
		S_ResumeMusic();
		S_StopStream();
		ZMusic_Stop(mus_playing.handle);
		auto h = mus_playing.handle;
		mus_playing.handle = nullptr;
		ZMusic_Close(h);
	}
	if (decodedStream != nullptr)
	{
		S_ResumeMusic();
		decodedStream->Stop();
		decodedStream.reset();
	}
}
