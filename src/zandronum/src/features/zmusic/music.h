// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/s_music.h, the playing song and its stream.
#pragma once

#include <zmusic.h>

#include "zstring.h"

class FileReader;

struct MusPlayingInfo
{
	FString name;
	ZMusic_MusicStream handle = nullptr;
	int baseorder = 0;
	bool loop = false;
	bool isfloat = false;
};

extern MusPlayingInfo mus_playing;
extern float relative_volume;
extern int nomusic;

// [Doruk-Aksoy] Opens a song for ZMusic from a reader it then owns, with the MIDI device and arguments a SNDINFO $mididevice gives, or MDEV_DEFAULT and "".
ZMusic_MusicStream S_OpenSong(FileReader *reader, int device, const char *args);

// [Doruk-Aksoy] Plays a song ZMusic could not open through the sound system's stream decoders (libsndfile, mpg123, then features/sound-decoders), taking the reader; false when none of them can.
bool S_PlayDecodedSong(FileReader *reader, bool loop, float rel_vol);

// [Doruk-Aksoy] Whether the playing song is such a stream, whether it has run out, and its stat music text.
bool S_IsDecodedSong();
bool S_DecodedSongEnded();
FString S_DecodedSongStats();
bool S_StartMusicPlaying(ZMusic_MusicStream song, bool loop, float rel_vol, int subsong);
void S_CreateStream();
void S_PauseStream(bool paused);
void S_StopStream();
void S_PauseMusic();
void S_ResumeMusic();
bool S_IsMusicPaused();
void S_ResetMusic();
void S_CloseSong();
