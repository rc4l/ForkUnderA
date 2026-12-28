/*
** oalsound.cpp
** System interface for sound; uses OpenAL
**
**---------------------------------------------------------------------------
** Copyright 2008-2010 Chris Robinson
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define USE_WINDOWS_DWORD
#endif

#include "except.h"
#include "doomstat.h"
#include "templates.h"
#include "oalsound.h"
// [rc4l] Instant-replay audio drives its output through a platform sink (fua_audiosink.h):
// AudioQueue on macOS, SDL on Linux. Windows uses native audio and has no sink yet, so the loopback
// capture path stays macOS/Linux for now; the AAC encoder/mux (zx_replay_encoder) is
// cross-platform regardless.
#if defined(ZX_ENABLE_REPLAY) && !defined(_WIN32)
#define ZX_REPLAY_AUDIO 1
#endif

#ifdef ZX_REPLAY_AUDIO
#include "features/openal-sound/fua_audiosink.h"
#include "features/openal-sound/computation/fua_audiomix_compute.h"
#include <cstring>
#include "features/replay/zx_replay.h"

// [rc4l] Instant-replay audio (cl_fua_replay_audio): the OpenAL device runs in ALC_SOFT_loopback
// mode, so nothing auto-plays -- the sink's audio callback drives the mix (alcRenderSamplesSOFT renders
// the master at the output rate), taps it for the replay recorder, and outputs S16 to the speakers.
// The bundled OpenAL headers may predate ALC_SOFT_loopback, so we define the enums we need and load
// the functions at runtime via alcGetProcAddress (openal-soft exports them).
#ifndef ALC_FORMAT_CHANNELS_SOFT
#define ALC_FORMAT_CHANNELS_SOFT 0x1990
#endif
#ifndef ALC_FORMAT_TYPE_SOFT
#define ALC_FORMAT_TYPE_SOFT 0x1991
#endif
#ifndef ALC_STEREO_SOFT
#define ALC_STEREO_SOFT 0x1501
#endif
#ifndef ALC_FLOAT_SOFT
#define ALC_FLOAT_SOFT 0x1406
#endif
typedef ALCdevice* (ALC_APIENTRY *ZX_LPALCLOOPBACKOPENDEVICESOFT)(const ALCchar*);
typedef void       (ALC_APIENTRY *ZX_LPALCRENDERSAMPLESSOFT)(ALCdevice*, ALCvoid*, ALCsizei);
static ZX_LPALCLOOPBACKOPENDEVICESOFT zx_alcLoopbackOpenDeviceSOFT = NULL;
static ZX_LPALCRENDERSAMPLESSOFT      zx_alcRenderSamplesSOFT      = NULL;
static ALCdevice *g_zxLoopbackDev = NULL;
static bool       g_zxAudioOpen   = false;

static void ZX_LoadLoopbackFuncs()
{
	if (!zx_alcLoopbackOpenDeviceSOFT)
		zx_alcLoopbackOpenDeviceSOFT = (ZX_LPALCLOOPBACKOPENDEVICESOFT)alcGetProcAddress(NULL, "alcLoopbackOpenDeviceSOFT");
	if (!zx_alcRenderSamplesSOFT)
		zx_alcRenderSamplesSOFT = (ZX_LPALCRENDERSAMPLESSOFT)alcGetProcAddress(NULL, "alcRenderSamplesSOFT");
}

// [rc4l] The pull. Runs on the OS audio thread via whichever sink is built (AudioQueue on macOS,
// SDL elsewhere), so it must not block or allocate. The frame maths and the float-to-S16 conversion
// live in computation/fua_audiomix_compute so they are testable without an audio device.
static void ZX_ReplayAudioFill(short *out, int frames)
{
	static float fbuf[zx::kFuaAudioScratch];

	frames = zx::FuaClampFramesToScratch(frames, zx::kFuaAudioScratch);
	if (frames <= 0)
		return;

	if (g_zxLoopbackDev && zx_alcRenderSamplesSOFT)
		zx_alcRenderSamplesSOFT(g_zxLoopbackDev, fbuf, frames);
	else
		std::memset(fbuf, 0, (size_t)frames * zx::kFuaAudioChannels * sizeof(float));

	zx::replay::SubmitAudio(fbuf, frames, zx::kFuaAudioRate, 0);   // records only while buffering
	zx::FuaFloatToS16(fbuf, out, frames);
}
#endif
#include "c_cvars.h"
#include "c_dispatch.h"
#include "i_system.h"
#include "v_text.h"
#include "gi.h"
#include "actor.h"
#include "r_state.h"
#include "w_wad.h"
#include "i_music.h"
#include "tempfiles.h"
// [rc4l] Pure format/sizing and playback math live in dependency-free, unit-tested units.
#include "features/openal-sound/computation/oal_format_compute.h"
#include "features/openal-sound/computation/oal_playback_compute.h"
#include "features/openal-sound/computation/oal_voice_compute.h"   // [Doruk-Aksoy] the lowest voice kept through a run of starts
#include "features/openal-sound/computation/oal_menu_compute.h"
#include "features/openal-sound/computation/oal_pan_compute.h"
#include "features/sound-amplify/computation/sound_amplify_compute.h"

// [Doruk-Aksoy] FindLowestChannel's answer, kept while a tic's queued sounds start (KeepLowestVoice) and forgotten whenever a voice is taken or freed or a voice's distance changes.
#ifndef NO_OPENAL
static LowestVoiceMemo g_lowestVoice;
static void VoicesChanged() { ComputeMemoForget(g_lowestVoice); }
#endif

// [Doruk-Aksoy] oal_pan_compute mirrors ALC_SOFT_output_mode, which older headers (and Emscripten's) lack.
#ifdef ALC_OUTPUT_MODE_SOFT
static_assert(ZX_ALC_OUTPUT_MODE_SOFT == ALC_OUTPUT_MODE_SOFT, "output-mode mirror out of sync");
static_assert(ZX_ALC_STEREO_BASIC_SOFT == ALC_STEREO_BASIC_SOFT, "output-mode mirror out of sync");
#endif

// [rc4l] The computation units mirror the engine's AL/format/rolloff constants; keep synced.
static_assert(ZX_AL_NONE == AL_NONE, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_MONO8 == AL_FORMAT_MONO8, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_MONO16 == AL_FORMAT_MONO16, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_STEREO8 == AL_FORMAT_STEREO8, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_STEREO16 == AL_FORMAT_STEREO16, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_MONO_FLOAT32 == AL_FORMAT_MONO_FLOAT32, "AL format mirror out of sync");
static_assert(ZX_AL_FORMAT_STEREO_FLOAT32 == AL_FORMAT_STEREO_FLOAT32, "AL format mirror out of sync");
static_assert(ZX_CHANNELCONFIG_MONO == ChannelConfig_Mono, "ChannelConfig mirror out of sync");
static_assert(ZX_CHANNELCONFIG_STEREO == ChannelConfig_Stereo, "ChannelConfig mirror out of sync");
static_assert(ZX_SAMPLETYPE_UINT8 == SampleType_UInt8, "SampleType mirror out of sync");
static_assert(ZX_SAMPLETYPE_INT16 == SampleType_Int16, "SampleType mirror out of sync");
// [rc4l] oal_menu_compute mirrors these ALC/AL menu constants; keep synced.
static_assert(ZX_HRTF_DISABLE == ALC_FALSE, "HRTF attrib mirror out of sync");
static_assert(ZX_HRTF_ENABLE == ALC_TRUE, "HRTF attrib mirror out of sync");
static_assert(ZX_HRTF_DONTCARE == ALC_DONT_CARE_SOFT, "HRTF attrib mirror out of sync");
static_assert(ZX_AL_NORMAL_SOFT == AL_NORMAL_SOFT, "stereo-mode mirror out of sync");
static_assert(ZX_AL_SUPER_STEREO_SOFT == AL_SUPER_STEREO_SOFT, "stereo-mode mirror out of sync");
static_assert(ZX_STREAM_MONO == SoundStream::Mono, "stream flag mirror out of sync");
static_assert(ZX_STREAM_BITS8 == SoundStream::Bits8, "stream flag mirror out of sync");
static_assert(ZX_STREAM_BITS32 == SoundStream::Bits32, "stream flag mirror out of sync");
static_assert(ZX_STREAM_FLOAT == SoundStream::Float, "stream flag mirror out of sync");
static_assert(ZX_ROLLOFF_DOOM == ROLLOFF_Doom, "ROLLOFF mirror out of sync");
static_assert(ZX_ROLLOFF_LINEAR == ROLLOFF_Linear, "ROLLOFF mirror out of sync");
static_assert(ZX_ROLLOFF_LOG == ROLLOFF_Log, "ROLLOFF mirror out of sync");
static_assert(ZX_ROLLOFF_CUSTOM == ROLLOFF_Custom, "ROLLOFF mirror out of sync");

CVAR (String, snd_aldevice, "Default", CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR (Bool, snd_efx, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
// [rc4l] UZDoom-parity OpenAL options. All gated at runtime on the matching extension; a driver
// that lacks it leaves these as harmless no-ops (the menu still shows the control).
CVAR (String, snd_alresampler, "Default", CVAR_ARCHIVE|CVAR_GLOBALCONFIG) // AL_SOFT_source_resampler
CVAR (Int, snd_musicmode, ZX_MUSICMODE_NORMAL, CVAR_ARCHIVE|CVAR_GLOBALCONFIG) // AL_SOFT_UHJ / direct_channels_remix
CVAR (Float, snd_superstereowidth, 0.45f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG) // AL_SUPER_STEREO_WIDTH_SOFT


bool IsOpenALPresent()
{
#ifdef NO_OPENAL
	return false;
#elif !defined _MSC_VER
	return true;	// on non-Windows we cannot delay load the library so it has to be present.
#else
	static bool cached_result;
	static bool done = false;

	if (!done)
	{
		done = true;

		__try
		{
			// just call one function from the API to force loading the DLL
			alcGetError(NULL);
		}
		__except (CheckException(GetExceptionCode()))
		{
			// FMod could not be delay loaded
			return false;
		}
		cached_result = true;
	}
	return cached_result;
#endif
}

// [rc4l] Append a "Value","Label" pair to a menu option list.
static void AddOptionValue(FOptionValues *opt, const char *text)
{
	unsigned int i = opt->mValues.Reserve(1);
	opt->mValues[i].TextValue = text;
	opt->mValues[i].Text = text;
}

void I_BuildALDeviceList(FOptionValues *opt)
{
    opt->mValues.Resize(1);
    opt->mValues[0].TextValue = "Default";
    opt->mValues[0].Text = "Default";

#ifndef NO_OPENAL
	if (IsOpenALPresent())
	{
		const ALCchar *names = (alcIsExtensionPresent(NULL, "ALC_ENUMERATE_ALL_EXT") ?
			alcGetString(NULL, ALC_ALL_DEVICES_SPECIFIER) :
			alcGetString(NULL, ALC_DEVICE_SPECIFIER));
		if (!names)
			Printf("Failed to get device list: %s\n", alcGetString(NULL, alcGetError(NULL)));
		else for (const std::string &name : ParseAlNameList(names))
			AddOptionValue(opt, name.c_str());
	}
#endif
}

// [rc4l] Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514: fill the resampler menu list
// from the driver's AL_SOFT_source_resampler names, so snd_alresampler shows the real resamplers.
// Falls back to just "Default" when the extension is absent.
void I_BuildALResamplersList(FOptionValues *opt)
{
    opt->mValues.Resize(1);
    opt->mValues[0].TextValue = "Default";
    opt->mValues[0].Text = "Default";

#ifndef NO_OPENAL
	if (!IsOpenALPresent() || !alcGetCurrentContext() || !alIsExtensionPresent("AL_SOFT_source_resampler"))
		return;

	LPALGETSTRINGISOFT alGetStringiSOFT =
		reinterpret_cast<LPALGETSTRINGISOFT>(alGetProcAddress("alGetStringiSOFT"));
	if (!alGetStringiSOFT)
		return;

	const ALint num = alGetInteger(AL_NUM_RESAMPLERS_SOFT);
	for (ALint i = 0; i < num; ++i)
		AddOptionValue(opt, alGetStringiSOFT(AL_RESAMPLER_NAME_SOFT, i));
#endif
}

#ifndef NO_OPENAL


EXTERN_CVAR (Int, snd_channels)
EXTERN_CVAR (Int, snd_samplerate)
EXTERN_CVAR (Bool, snd_waterreverb)
EXTERN_CVAR (Bool, snd_pitched)
EXTERN_CVAR (Int, snd_hrtf)


#define MAKE_PTRID(x)  ((void*)(uintptr_t)(x))
#define GET_PTRID(x)  ((uint32)(uintptr_t)(x))


static ALenum checkALError(const char *fn, unsigned int ln)
{
    ALenum err = alGetError();
    if(err != AL_NO_ERROR)
    {
        if(strchr(fn, '/'))
            fn = strrchr(fn, '/')+1;
        else if(strchr(fn, '\\'))
            fn = strrchr(fn, '\\')+1;
        Printf(">>>>>>>>>>>> Received AL error %s (%#x), %s:%u\n", alGetString(err), err, fn, ln);
    }
    return err;
}
#define getALError() checkALError(__FILE__, __LINE__)

static ALCenum checkALCError(ALCdevice *device, const char *fn, unsigned int ln)
{
    ALCenum err = alcGetError(device);
    if(err != ALC_NO_ERROR)
    {
        if(strchr(fn, '/'))
            fn = strrchr(fn, '/')+1;
        else if(strchr(fn, '\\'))
            fn = strrchr(fn, '\\')+1;
        Printf(">>>>>>>>>>>> Received ALC error %s (%#x), %s:%u\n", alcGetString(device, err), err, fn, ln);
    }
    return err;
}
#define getALCError(d) checkALCError((d), __FILE__, __LINE__)


// Fallback methods for when AL_SOFT_deferred_updates isn't available. In most
// cases these don't actually do anything, except on some Creative drivers
// where they act as appropriate fallbacks.
static ALvoid AL_APIENTRY _wrap_DeferUpdatesSOFT(void)
{
    alcSuspendContext(alcGetCurrentContext());
}

static ALvoid AL_APIENTRY _wrap_ProcessUpdatesSOFT(void)
{
    alcProcessContext(alcGetCurrentContext());
}

//==========================================================================
//
// Try to find the LOOP_START/LOOP_END tags in a Vorbis Comment block
//
// We have to parse through the FLAC or Ogg headers manually, since sndfile
// doesn't provide proper access to the comments and we'd rather not require
// using libFLAC and libvorbisfile directly.
//
//==========================================================================

static void ParseVorbisComments(FileReader *fr, unsigned int *start, bool *startass, unsigned int *end, bool *endass)
{
	BYTE vc_data[4];

	// The VC block starts with a 32LE integer for the vendor string length,
	// followed by the vendor string
	if(fr->Read(vc_data, 4) != 4)
		return;
    unsigned int vndr_len = vc_data[0] | (vc_data[1]<<8) | (vc_data[2]<<16) | (vc_data[3]<<24);

	// Skip vendor string
	if(fr->Seek(vndr_len, SEEK_CUR) == -1)
		return;

	// Following the vendor string is a 32LE integer for the number of
	// comments, followed by each comment.
	if(fr->Read(vc_data, 4) != 4)
		return;
	size_t count = vc_data[0] | (vc_data[1]<<8) | (vc_data[2]<<16) | (vc_data[3]<<24);

	bool loopass = false;
    unsigned int looplen = 0;
	bool endfound = false;

	for(size_t i = 0; i < count; i++)
	{
		// Each comment is a 32LE integer for the comment length, followed by
		// the comment text (not null terminated!)
		if(fr->Read(vc_data, 4) != 4)
			return;
        unsigned int length = vc_data[0] | (vc_data[1]<<8) | (vc_data[2]<<16) | (vc_data[3]<<24);

		if(length >= 128)
		{
			// If the comment is "big", skip it
			if(fr->Seek(length, SEEK_CUR) == -1)
				return;
			continue;
		}

		char strdat[128];
		if(fr->Read(strdat, length) != (long)length)
			return;
		strdat[length] = 0;

		static const char* loopStartTags[] = { "LOOP_START=", "LOOPSTART=", "LOOP=" };
		static const char* loopEndTags[] = { "LOOP_END=", "LOOPEND=" };
		static const char* loopLengthTags[] = { "LOOP_LENGTH=", "LOOPLENGTH=" };

		for (auto tag : loopStartTags)
		{
			const size_t tagLength = strlen(tag);

			if (!strnicmp(strdat, tag, tagLength))
			{
				S_ParseTimeTag(strdat + tagLength, startass, start);
				break;
			}
		}
		for (auto tag : loopEndTags)
		{
			const size_t tagLength = strlen(tag);

			if (!strnicmp(strdat, tag, tagLength))
			{
				S_ParseTimeTag(strdat + tagLength, endass, end);
				endfound = true;
				break;
			}
		}
		for (auto tag : loopLengthTags)
		{
			const size_t tagLength = strlen(tag);

			if (!strnicmp(strdat, tag, tagLength))
			{
				S_ParseTimeTag(strdat + tagLength, &loopass, &looplen);
				*end += *start;
				break;
			}
		}
	}
	// Use loop length only if no end defined.
	if (!endfound && looplen && loopass == *startass)
	{
		*endass = loopass;
		*end = *start + looplen;
	}
}

static void FindFlacComments(FileReader *fr, unsigned int *loop_start, bool *startass, unsigned int *loop_end, bool *endass)
{
	// Already verified the fLaC marker, so we're 4 bytes into the file
	bool lastblock = false;
	BYTE header[4];

	while(!lastblock && fr->Read(header, 4) == 4)
	{
		// The first byte of the block header contains the type and a flag
		// indicating the last metadata block
		char blocktype = header[0]&0x7f;
		lastblock = !!(header[0]&0x80);
		// Following the type is a 24BE integer for the size of the block
        unsigned int blocksize = (header[1]<<16) | (header[2]<<8) | header[3];

		// FLAC__METADATA_TYPE_VORBIS_COMMENT is 4
		if(blocktype == 4)
		{
			ParseVorbisComments(fr, loop_start, startass, loop_end, endass);
			return;
		}

		if(fr->Seek(blocksize, SEEK_CUR) == -1)
			break;
	}
}

static void FindOggComments(FileReader *fr, unsigned int *loop_start, bool *startass, unsigned int *loop_end, bool *endass)
{
	BYTE ogghead[27];

	// We already read and verified the OggS marker, so skip the first 4 bytes
	// of the Ogg page header.
	while(fr->Read(ogghead+4, 23) == 23)
	{
		// The 19th byte of the Ogg header is a 32LE integer for the page
		// number, and the 27th is a uint8 for the number of segments in the
		// page.
        unsigned int ogg_pagenum = ogghead[18] | (ogghead[19]<<8) | (ogghead[20]<<16) |
		                       (ogghead[21]<<24);
		BYTE ogg_segments = ogghead[26];

		// Following the Ogg page header is a series of uint8s for the length of
		// each segment in the page. The page segment data follows contiguously
		// after.
		BYTE segsizes[256];
		if(fr->Read(segsizes, ogg_segments) != ogg_segments)
			break;

		// Find the segment with the Vorbis Comment packet (type 3) or Opus tags.
		bool vorbis_comments = false;
		for(int i = 0; i < ogg_segments; ++i)
		{
			BYTE segsize = segsizes[i];

			if(segsize > 16)
			{
				BYTE vorbhead[8];
				if(fr->Read(vorbhead, 8) != 8)
					return;

				if(vorbhead[0] == 3 && memcmp(vorbhead + 1, "vorbis", 6) == 0)
				{
					// Seek back because the vorbis tag is only 7 bytes long.
					if(fr->Seek(-1, SEEK_CUR) == -1)
						return;
					segsize++;

					vorbis_comments = true;
				}
				else if(memcmp(vorbhead, "OpusTags", 8) == 0)
					vorbis_comments = true;

				if(vorbis_comments)
				{
					// If the packet is 'laced', it spans multiple segments (a
					// segment size of 255 indicates the next segment continues
					// the packet, ending with a size less than 255). Vorbis
					// packets always start and end on segment boundaries. A
					// packet that's an exact multiple of 255 ends with a
					// segment of 0 size.
					while(segsize == 255 && ++i < ogg_segments)
						segsize = segsizes[i];

					// TODO: A Vorbis packet can theoretically span multiple
					// Ogg pages (e.g. start in the last segment of one page
					// and end in the first segment of a following page). That
					// will require extra logic to decode as the VC block will
					// be broken up with non-Vorbis data in-between. For now,
					// just handle the common case where it's all in one page.
					if(i < ogg_segments)
						ParseVorbisComments(fr, loop_start, startass, loop_end, endass);
					return;
				}

				segsize -= 8;
			}
			if(fr->Seek(segsize, SEEK_CUR) == -1)
				return;
		}

		// Don't keep looking after the third page
		if(ogg_pagenum >= 2)
			break;

		if(fr->Read(ogghead, 4) != 4 || memcmp(ogghead, "OggS", 4) != 0)
			break;
	}
}

static void FindLoopTags(FileReader *fr, unsigned int *start, bool *startass, unsigned int *end, bool *endass)
{
	BYTE signature[4];

	fr->Read(signature, 4);
	if(memcmp(signature, "fLaC", 4) == 0)
		FindFlacComments(fr, start, startass, end, endass);
	else if(memcmp(signature, "OggS", 4) == 0)
		FindOggComments(fr, start, startass, end, endass);
}

static void FindLoopTags(const BYTE *data, size_t size, unsigned int *start, bool *startass, unsigned int *end, bool *endass)
{
	// [rc4l] On the stack, since the reader made with new here was never deleted, one leaked a sound loaded.
	MemoryReader reader((const char*)data, (long)size);
	FindLoopTags(&reader, start, startass, end, endass);
}

class OpenALSoundStream : public SoundStream
{
    OpenALSoundRenderer *Renderer;

    SoundStreamCallback Callback;
    void *UserData;

    TArray<ALubyte> Data;

    ALsizei SampleRate;
    ALenum Format;
    ALsizei FrameSize;

#ifdef __EMSCRIPTEN__
    static const int BufferCount = ZX_BROWSER_STREAM_BUFFERS;
#else
    static const int BufferCount = ZX_STREAM_START_BUFFERS;
#endif
    ALuint Buffers[BufferCount];
    int UsedBuffers;   // [rc4l] how many of them the queue has had, or all once the song has no more
    ALuint Source;

    bool Playing;
    bool Looping;
    unsigned int Loop_Start;
    unsigned int Loop_End;
    ALfloat Volume;


    FileReader *Reader;
    FSoundDecoder *Decoder;
    static bool DecoderCallback(SoundStream *_sstream, void *ptr, int length, void *user)
    {
        OpenALSoundStream *self = static_cast<OpenALSoundStream*>(_sstream);
        char *buff = (char*)ptr;

        size_t currentpos = self->Decoder->getSampleOffset();
        size_t framestoread = length / self->FrameSize;
        bool err = false;
        if (!self->Looping)
        {
            size_t maxpos = self->Decoder->getSampleLength();
            if (currentpos == maxpos)
            {
                memset(buff, 0, length);
                return false;
            }
            if (currentpos + framestoread > maxpos)
            {
                size_t got = self->Decoder->read(buff, (maxpos - currentpos) * self->FrameSize);
                memset(buff + got, 0, length - got);
            }
            else
            {
                size_t got = self->Decoder->read(buff, length);
                err = (got != length);
            }
        }
        else
        {
            // This looks a bit more complicated than necessary because libmpg123 will not read the full requested length for the last block in the file.
            if (currentpos + framestoread > self->Loop_End)
            {
                // Loop can be very short, make sure the current position doesn't exceed it
                if (currentpos < self->Loop_End)
                {
                    size_t endblock = (self->Loop_End - currentpos) * self->FrameSize;
                    size_t endlen = self->Decoder->read(buff, endblock);

                    // Even if zero bytes was read give it a chance to start from the beginning
                    buff += endlen;
                    length -= endlen;
                }

                self->Decoder->seek(self->Loop_Start, false, true);
            }
            while (length > 0)
            {
                size_t readlen = self->Decoder->read(buff, length);
                if (readlen == 0)
                {
                    return false;
                }
                buff += readlen;
                length -= readlen;
                if (length > 0)
                {
                    self->Decoder->seek(self->Loop_Start, false, true);
                }
            }
        }
        return true;
    }


    bool SetupSource()
    {
        /* Get a source, killing the farthest, lowest-priority sound if needed */
        if(Renderer->FreeSfx.Size() == 0)
        {
            FSoundChan *lowest = Renderer->FindLowestChannel();
            if(lowest) Renderer->StopChannel(lowest);

            if(Renderer->FreeSfx.Size() == 0)
                return false;
        }
        Renderer->FreeSfx.Pop(Source);
        VoicesChanged();


        /* Set the default properties for localized playback */
        alSource3f(Source, AL_DIRECTION, 0.f, 0.f, 0.f);
        alSource3f(Source, AL_VELOCITY, 0.f, 0.f, 0.f);
        alSource3f(Source, AL_POSITION, 0.f, 0.f, 0.f);
        alSourcef(Source, AL_MAX_GAIN, 1.f);
        alSourcef(Source, AL_GAIN, 1.f);
        alSourcef(Source, AL_PITCH, 1.f);
        alSourcef(Source, AL_ROLLOFF_FACTOR, 0.f);
        alSourcef(Source, AL_SEC_OFFSET, 0.f);
        alSourcei(Source, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcei(Source, AL_LOOPING, AL_FALSE);
        if (Renderer->EnvSlot)
        {
            alSourcef(Source, AL_ROOM_ROLLOFF_FACTOR, 0.f);
            alSourcef(Source, AL_AIR_ABSORPTION_FACTOR, 0.f);
            alSourcei(Source, AL_DIRECT_FILTER, AL_FILTER_NULL);
            alSource3i(Source, AL_AUXILIARY_SEND_FILTER, 0, 0, AL_FILTER_NULL);
        }
        if (Renderer->AL.EXT_SOURCE_RADIUS)
            alSourcef(Source, AL_SOURCE_RADIUS, 0.f);
		if (Renderer->AL.SOFT_source_spatialize)
			alSourcei(Source, AL_SOURCE_SPATIALIZE_SOFT, AL_AUTO_SOFT);
		// [rc4l] Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514: snd_musicmode applies
		// super-stereo (UHJ) widening for stereo music and direct-mix channel remapping, each only
		// when its extension is present. The mode mapping is the pure ComputeStereoModeSoft/DirectMix.
		if (Renderer->AL.SOFT_UHJ)
		{
			alSourcei(Source, AL_STEREO_MODE_SOFT, ComputeStereoModeSoft(snd_musicmode));
			alSourcef(Source, AL_SUPER_STEREO_WIDTH_SOFT, snd_superstereowidth);
		}
		if (Renderer->AL.SOFT_direct_channels_remix)
		{
			alSourcei(Source, AL_DIRECT_CHANNELS_SOFT,
				ComputeDirectMixRemix(snd_musicmode) ? AL_REMIX_UNMATCHED_SOFT : AL_FALSE);
		}

        alGenBuffers(BufferCount, Buffers);
        return (getALError() == AL_NO_ERROR);
    }

    // [rc4l] Fills a buffer with the song's next piece and queues it, or returns false at the song's end.
    bool FillAndQueue(ALuint bufid)
    {
        if(!Callback(this, &Data[0], Data.Size(), UserData))
            return false;

        alBufferData(bufid, Format, &Data[0], Data.Size(), SampleRate);
        alSourceQueueBuffers(Source, 1, &bufid);
        return true;
    }

public:
    OpenALSoundStream(OpenALSoundRenderer *renderer)
      : Renderer(renderer), UsedBuffers(0), Source(0), Playing(false), Looping(false), Volume(1.0f), Reader(NULL), Decoder(NULL)
    {
        Renderer->Streams.Push(this);
        memset(Buffers, 0, sizeof(Buffers));
    }

    ~OpenALSoundStream()
    {
        if(Source)
        {
            alSourceRewind(Source);
            alSourcei(Source, AL_BUFFER, 0);

            Renderer->FreeSfx.Push(Source);
            VoicesChanged();
            Source = 0;
        }

        if(Buffers[0])
        {
            alDeleteBuffers(BufferCount, &Buffers[0]);
            memset(Buffers, 0, sizeof(Buffers));
        }
        getALError();

        Renderer->Streams.Delete(Renderer->Streams.Find(this));
        Renderer = NULL;

        delete Decoder;
        delete Reader;
    }


    bool Play(bool loop, float vol)
    {
        SetVolume(vol);

        if(Playing)
            return true;

        /* Clear the buffer queue, then fill and queue each buffer */
        alSourcei(Source, AL_BUFFER, 0);
        UsedBuffers = ZX_STREAM_START_BUFFERS;
        for(int i = 0;i < ZX_STREAM_START_BUFFERS;i++)
        {
            if(!FillAndQueue(Buffers[i]))
            {
                if(i == 0)
                    return false;
                UsedBuffers = BufferCount;
                break;
            }
        }
        if(getALError() != AL_NO_ERROR)
            return false;

        alSourcePlay(Source);
        Playing = (getALError()==AL_NO_ERROR);

        return Playing;
    }

    void Stop()
    {
        if(!Playing)
            return;

        alSourceStop(Source);
        alSourcei(Source, AL_BUFFER, 0);
        getALError();

        Playing = false;
    }

    void SetVolume(float vol)
    {
        Volume = vol;
        UpdateVolume();
    }

    void UpdateVolume()
    {
        alSourcef(Source, AL_GAIN, Renderer->MusicVolume*Volume);
        // [rc4l] Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514: re-apply the super-stereo
        // width on each update so the menu slider takes effect live.
        if (Renderer->AL.SOFT_UHJ)
            alSourcef(Source, AL_SUPER_STEREO_WIDTH_SOFT, snd_superstereowidth);
        getALError();
    }

    bool SetPaused(bool pause)
    {
        if(pause)
            alSourcePause(Source);
        else
            alSourcePlay(Source);
        return (getALError()==AL_NO_ERROR);
    }

    bool SetPosition(unsigned int ms_pos)
    {
        if(!Decoder->seek(ms_pos, true, true))
            return false;

        if(!Playing)
            return true;
        // Stop the source so that all buffers become processed, then call
        // IsEnded() to refill and restart the source queue with the new
        // position.
        alSourceStop(Source);
        getALError();
        return !IsEnded();
    }

    unsigned int GetPosition()
    {
        ALint offset, queued, state;
        alGetSourcei(Source, AL_SAMPLE_OFFSET, &offset);
        alGetSourcei(Source, AL_BUFFERS_QUEUED, &queued);
        alGetSourcei(Source, AL_SOURCE_STATE, &state);
        if(getALError() != AL_NO_ERROR)
            return 0;

        size_t pos = Decoder->getSampleOffset();
        if(state != AL_STOPPED)
        {
            size_t rem = queued*(Data.Size()/FrameSize) - offset;
            if(pos > rem) pos -= rem;
            else pos = 0;
        }
        return (unsigned int)(pos * 1000.0 / SampleRate);
    }

    bool IsEnded()
    {
        if(!Playing)
            return true;

        ALint state, processed;
        alGetSourcei(Source, AL_SOURCE_STATE, &state);
        alGetSourcei(Source, AL_BUFFERS_PROCESSED, &processed);

        Playing = (getALError()==AL_NO_ERROR);
        if(!Playing)
            return true;

        // For each processed buffer in the queue...
        while(processed > 0)
        {
            ALuint bufid;

            // Unqueue the oldest buffer, fill it with more data, and queue it
            // on the end
            alSourceUnqueueBuffers(Source, 1, &bufid);
            processed--;

            FillAndQueue(bufid);
        }

        if(ComputeStreamGrows(state == AL_PLAYING, UsedBuffers, BufferCount))
            UsedBuffers = FillAndQueue(Buffers[UsedBuffers]) ? UsedBuffers + 1 : BufferCount;

        // If the source is not playing or paused, and there are buffers queued,
        // then there was an underrun. Restart the source.
        Playing = (getALError()==AL_NO_ERROR);
        if(Playing && state != AL_PLAYING && state != AL_PAUSED)
        {
            ALint queued = 0;
            alGetSourcei(Source, AL_BUFFERS_QUEUED, &queued);

            Playing = (getALError() == AL_NO_ERROR) && (queued > 0);
            if(Playing)
            {
                alSourcePlay(Source);
                Playing = (getALError()==AL_NO_ERROR);
            }
        }

        return !Playing;
    }

    FString GetStats()
    {
        FString stats;
        size_t pos = 0, len = 0;
        ALfloat volume;
        ALint offset;
        ALint processed;
        ALint queued;
        ALint state;
        ALenum err;

        alGetSourcef(Source, AL_GAIN, &volume);
        alGetSourcei(Source, AL_SAMPLE_OFFSET, &offset);
        alGetSourcei(Source, AL_BUFFERS_PROCESSED, &processed);
        alGetSourcei(Source, AL_BUFFERS_QUEUED, &queued);
        alGetSourcei(Source, AL_SOURCE_STATE, &state);
        if((err=alGetError()) != AL_NO_ERROR)
        {
            stats = "Error getting stats: ";
            stats += alGetString(err);
            return stats;
        }

        if (Decoder != NULL)
		{
			pos = Decoder->getSampleOffset();
			len = Decoder->getSampleLength();
		}

        stats = (state == AL_INITIAL) ? "Buffering" : (state == AL_STOPPED) ? "Underrun" :
                (state == AL_PLAYING || state == AL_PAUSED) ? "Ready" : "Unknown state";

		if (Decoder != NULL)
		{
			if (state == AL_STOPPED)
				offset = BufferCount * (Data.Size() / FrameSize);
			else
			{
				size_t rem = queued*(Data.Size() / FrameSize) - offset;
				if (pos > rem) pos -= rem;
				else if (len > 0) pos += len - rem;
				else pos = 0;
			}
			pos = (size_t)(pos * 1000.0 / SampleRate);
			len = (size_t)(len * 1000.0 / SampleRate);
			stats.AppendFormat(",%3u%% buffered", 100 - 100 * offset / (BufferCount*(Data.Size() / FrameSize)));
			stats.AppendFormat(", %zu.%03zu", pos / 1000, pos % 1000);
			if (len > 0)
				stats.AppendFormat(" / %zu.%03zu", len / 1000, len % 1000);
		}
        if(state == AL_PAUSED)
            stats += ", paused";
        if(state == AL_PLAYING)
            stats += ", playing";
        stats.AppendFormat(", %uHz", SampleRate);
        if(!Playing)
            stats += " XX";
        return stats;
    }

    bool Init(SoundStreamCallback callback, int buffbytes, int flags, int samplerate, void *userdata)
    {
        if(!SetupSource())
            return false;

        Callback = callback;
        UserData = userdata;
        SampleRate = samplerate;

        // [rc4l] The extension's own spelling: OpenAL Soft matches names in any case, Emscripten's OpenAL only exactly.
        Format = ComputeStreamFormat(flags, !!alIsExtensionPresent("AL_EXT_float32"));
        if(Format == AL_NONE)
        {
            Printf("Unsupported format: 0x%x\n", flags);
            return false;
        }

        FrameSize = ComputeStreamFrameSize(flags);

        buffbytes = ComputeAlignedBufferBytes(buffbytes, FrameSize);
        Data.Resize(buffbytes);

        return true;
    }

    // [rc4l] uzdoom@0017e1e6e -- the stream now takes an already-open reader and owns it, so a
    // caller can hand over a file, a lump or a block of memory without this needing to know which.
    // The two older overloads survive as thin wrappers because our loop-tag scanning below is ours
    // and there is no reason to write it three times.
    bool Init(FileReader *reader, bool loop)
    {
        if(!SetupSource())
        {
            delete reader;
            return false;
        }

        if(Decoder) delete Decoder;
        if(Reader) delete Reader;
        Reader = reader;
        
        Loop_Start = 0;
        Loop_End = ~0u;
        bool startass = false, endass = false;
        FindLoopTags(Reader, &Loop_Start, &startass, &Loop_End, &endass);
        Reader->Seek(0, SEEK_SET);

        Decoder = Renderer->CreateDecoder(Reader);
        if(!Decoder) return false;

        Callback = DecoderCallback;
        UserData = NULL;

        ChannelConfig chans;
        SampleType type;
        int srate;

        Decoder->getInfo(&srate, &chans, &type);
        ZxSampleFormat sf = ComputeSampleFormat(chans, type);
        Format = sf.format;
        FrameSize = sf.sampleSize;

        if(Format == AL_NONE)
        {
            /*Printf("Unsupported audio format: %s, %s\n", GetChannelConfigName(chans),
                   GetSampleTypeName(type));*/
            Printf("Unsupported audio format: %d, %d\n", chans, type);
            return false;
        }
        SampleRate = srate;
        Looping = loop;

        Data.Resize((SampleRate / 5) * FrameSize);

        // [rc4l] getSampleLength() is a count of FRAMES, not bytes -- mpg123_length() and
        // SndInfo.frames both return frames, and DecoderCallback above compares it against
        // getSampleOffset() and multiplies by FrameSize to get bytes. Dividing by FrameSize here
        // made the track look a quarter of its real length (stereo 16-bit), and since Loop_End
        // starts unset it gets clamped to that, so playback ended at 25% of the song.
        size_t samples = Decoder->getSampleLength();
        ZxLoopPoints lp = ComputeLoopPoints(Loop_Start, Loop_End, startass, endass, srate, samples);
        Loop_Start = lp.start;
        Loop_End = lp.end;

        return true;
    }

    bool Init(const char *filename, bool loop)
    {
        return Init(new FileReader(filename), loop);
    }

    bool Init(const BYTE *data, bool loop, unsigned int datalen)
    {
        return Init(new MemoryReader((const char*)data, datalen), loop);
    }
};


extern ReverbContainer *ForcedEnvironment;

#define AREA_SOUND_RADIUS  (128.f)

#define PITCH_MULT (0.7937005f) /* Approx. 4 semitones lower; what Nash suggested */

// [rc4l] Apply the channel's pitch unconditionally: S_StartSound now decides the pitch value
// (leaving randomised sounds at NORM_PITCH=128 when snd_pitched is off, which yields 1.0 here),
// so an explicit A_StartSound pitch is honoured regardless of the snd_pitched CVar.
#define PITCH(pitch) ((pitch)/128.f)

static size_t GetChannelCount(ChannelConfig chans)
{
    return ComputeChannelCount(chans);
}

static float GetRolloff(const FRolloffInfo *rolloff, float distance)
{
    // [rc4l] RolloffFactor/MaxDistance share a union; the pure helper reads whichever the
    // rolloff type needs from the single value passed in.
    return ComputeRolloff(rolloff->RolloffType, rolloff->MinDistance, rolloff->MaxDistance,
        distance, S_SoundCurve, S_SoundCurveSize);
}

ALCdevice *OpenALSoundRenderer::InitDevice()
{
	ALCdevice *device = NULL;
	Loopback = false;
	if (IsOpenALPresent())
	{
#ifdef ZX_REPLAY_AUDIO
		if (zx::replay::AudioCaptureEnabled())
		{
			ZX_LoadLoopbackFuncs();
			if (zx_alcLoopbackOpenDeviceSOFT) device = zx_alcLoopbackOpenDeviceSOFT(NULL);
			if (device) { Loopback = true; return device; }
			Printf(TEXTCOLOR_RED " Instant-replay audio: could not open a loopback device; using normal output.\n");
		}
#endif
		if(strcmp(snd_aldevice, "Default") != 0)
		{
			device = alcOpenDevice(*snd_aldevice);
			if(!device)
				Printf(TEXTCOLOR_BLUE " Failed to open device " TEXTCOLOR_BOLD "%s" TEXTCOLOR_BLUE ". Trying default.\n", *snd_aldevice);
		}

		if(!device)
		{
			device = alcOpenDevice(NULL);
			if(!device)
			{
				Printf(TEXTCOLOR_RED " Could not open audio device\n");
			}
		}
	}
	else
	{
		Printf(TEXTCOLOR_ORANGE "Failed to load openal32.dll\n");
	}
	return device;
}


template<typename T>
static void LoadALFunc(const char* name, T* x)
{
    *x = reinterpret_cast<T>(alGetProcAddress(name));
}

template<typename T>
static void LoadALCFunc(ALCdevice* device, const char* name, T* x)
{
    *x = reinterpret_cast<T>(alcGetProcAddress(device, name));
}

#define LOAD_FUNC(x)  (LoadALFunc(#x, &x))
#define LOAD_DEV_FUNC(d, x)  (LoadALCFunc(d, #x, &x))
OpenALSoundRenderer::OpenALSoundRenderer()
    : Device(NULL), Context(NULL), PanBasicStereo(false), SourceMaxGain(1.f), SFXPaused(0), PrevEnvironment(NULL), EnvSlot(0)
{
        EnvFilters[0] = EnvFilters[1] = 0;

        Printf("I_InitSound: Initializing OpenAL\n");

        Device = InitDevice();
        if (Device == NULL) return;
        
        ALC.EXT_EFX = !!alcIsExtensionPresent(Device, "ALC_EXT_EFX");
        ALC.EXT_disconnect = !!alcIsExtensionPresent(Device, "ALC_EXT_disconnect");
        ALC.SOFT_HRTF = !!alcIsExtensionPresent(Device, "ALC_SOFT_HRTF");
        // [rc4l] A loopback device (used to capture audio for instant replay) has no real backend to
        // pause/resume; calling alcDevicePause/ResumeSOFT on it spams "ALC error Invalid Device" on
        // every focus change. Treat pause-device as unsupported for loopback so we never make the call.
        ALC.SOFT_pause_device = !Loopback && !!alcIsExtensionPresent(Device, "ALC_SOFT_pause_device");


        const ALCchar* current = NULL;
        if (alcIsExtensionPresent(Device, "ALC_ENUMERATE_ALL_EXT"))
            current = alcGetString(Device, ALC_ALL_DEVICES_SPECIFIER);
        if (alcGetError(Device) != ALC_NO_ERROR || !current)
            current = alcGetString(Device, ALC_DEVICE_SPECIFIER);
        Printf("  Opened device " TEXTCOLOR_ORANGE"%s\n", current);

        ALCint major = 0, minor = 0;
        alcGetIntegerv(Device, ALC_MAJOR_VERSION, 1, &major);
        alcGetIntegerv(Device, ALC_MINOR_VERSION, 1, &minor);
        DPrintf("	ALC Version: " TEXTCOLOR_BLUE"%d.%d\n", major, minor);
        DPrintf("	ALC Extensions: " TEXTCOLOR_ORANGE"%s\n", alcGetString(Device, ALC_EXTENSIONS));

        TArray<ALCint> attribs;
        if (*snd_samplerate > 0 && !Loopback)
        {
            attribs.Push(ALC_FREQUENCY);
            attribs.Push(*snd_samplerate);
        }
#ifdef ZX_REPLAY_AUDIO
        if (Loopback)
        {
            // A loopback device has no hardware to infer the format from, so we must specify it:
            // float stereo 44100 (matches the sink output + the AAC recorder).
            attribs.Push(ALC_FORMAT_CHANNELS_SOFT); attribs.Push(ALC_STEREO_SOFT);
            attribs.Push(ALC_FORMAT_TYPE_SOFT);     attribs.Push(ALC_FLOAT_SOFT);
            attribs.Push(ALC_FREQUENCY);            attribs.Push(44100);
        }
#endif
        // Make sure one source is capable of stereo output with the rest doing
        // mono, without running out of voices
        attribs.Push(ALC_MONO_SOURCES);
        attribs.Push(MAX<ALCint>(*snd_channels, 2) - 1);
        attribs.Push(ALC_STEREO_SOURCES);
        attribs.Push(1);
	    if(ALC.SOFT_HRTF)
	    {
		    attribs.Push(ALC_HRTF_SOFT);
		    // [rc4l] ComputeHrtfAttrib maps snd_hrtf's tri-state (0 off, >0 on, <0 auto) to the ALC
		    // value. (The previous inline logic was inverted -- snd_hrtf==0 pushed ALC_TRUE.)
		    attribs.Push(ComputeHrtfAttrib(snd_hrtf));
	    }
        attribs.Push(0);

        Context = alcCreateContext(Device, &attribs[0]);
        if (!Context || alcMakeContextCurrent(Context) == ALC_FALSE)
        {
            Printf(TEXTCOLOR_RED "  Failed to setup context: %s\n", alcGetString(Device, alcGetError(Device)));
            if (Context)
                alcDestroyContext(Context);
            Context = NULL;
            alcCloseDevice(Device);
            Device = NULL;
            return;
        }
        attribs.Clear();

#ifdef ZX_REPLAY_AUDIO
        if (Loopback)
        {
            // Drive the loopback mix from the sink's audio callback (pulls at the output rate) and play
            // the rendered master back to a real device.
            g_zxLoopbackDev = Device;

            const char *sinkErr = "unknown error";
            if (zx::FuaAudioSinkOpen(ZX_ReplayAudioFill, &sinkErr))
            {
                g_zxAudioOpen = true;
                Printf("  Instant-replay audio: OpenAL loopback -> %s output.\n", zx::FuaAudioSinkName());
            }
            else
            {
                Printf(TEXTCOLOR_RED "  Instant-replay audio: %s output failed (%s); game will be silent.\n",
                    zx::FuaAudioSinkName(), sinkErr);
            }
        }
#endif

        DPrintf("	Vendor: " TEXTCOLOR_ORANGE"%s\n", alGetString(AL_VENDOR));
        DPrintf("	Renderer: " TEXTCOLOR_ORANGE"%s\n", alGetString(AL_RENDERER));
        DPrintf("	Version: " TEXTCOLOR_ORANGE"%s\n", alGetString(AL_VERSION));
        DPrintf("	Extensions: " TEXTCOLOR_ORANGE"%s\n", alGetString(AL_EXTENSIONS));

        AL.EXT_source_distance_model = !!alIsExtensionPresent("AL_EXT_source_distance_model");
        AL.EXT_SOURCE_RADIUS = !!alIsExtensionPresent("AL_EXT_SOURCE_RADIUS");
        AL.SOFT_deferred_updates = !!alIsExtensionPresent("AL_SOFT_deferred_updates");
        AL.SOFT_loop_points = !!alIsExtensionPresent("AL_SOFT_loop_points");
        AL.SOFT_source_spatialize = !!alIsExtensionPresent("AL_SOFT_source_spatialize");
        AL.SOFT_source_resampler = !!alIsExtensionPresent("AL_SOFT_source_resampler");
        AL.SOFT_UHJ = !!alIsExtensionPresent("AL_SOFT_UHJ");
        AL.SOFT_direct_channels_remix = !!alIsExtensionPresent("AL_SOFT_direct_channels_remix");

        // [Doruk-Aksoy] Mono is lifted to equal power only where OpenAL Soft pans it as oal_pan_compute models, plain stereo speakers.
        const bool hasOutputMode = !!alcIsExtensionPresent(Device, "ALC_SOFT_output_mode");
        ALCint outputMode = 0;
        if (hasOutputMode)
            alcGetIntegerv(Device, ZX_ALC_OUTPUT_MODE_SOFT, 1, &outputMode);
        PanBasicStereo = ComputeBasicStereoOutput(hasOutputMode, outputMode);
        DPrintf("	Equal-power mono: %s\n", PanBasicStereo ? "on" : "off (not basic stereo output)");

        alDopplerFactor(0.5f);
        alSpeedOfSound(343.3f * 96.0f);
        if (ALC.EXT_EFX)
            alListenerf(AL_METERS_PER_UNIT, 1.0f / 32.0f);

        alDistanceModel(AL_INVERSE_DISTANCE);
        if (AL.EXT_source_distance_model)
            alEnable(AL_SOURCE_DISTANCE_MODEL);

        if (AL.SOFT_deferred_updates)
        {
            LOAD_FUNC(alDeferUpdatesSOFT);
            LOAD_FUNC(alProcessUpdatesSOFT);
        }
        else
        {
            alDeferUpdatesSOFT = _wrap_DeferUpdatesSOFT;
            alProcessUpdatesSOFT = _wrap_ProcessUpdatesSOFT;
        }

        if (ALC.SOFT_pause_device)
        {
            LOAD_DEV_FUNC(Device, alcDevicePauseSOFT);
            LOAD_DEV_FUNC(Device, alcDeviceResumeSOFT);
        }

        ALenum err = getALError();
        if (err != AL_NO_ERROR)
        {
            alcMakeContextCurrent(NULL);
            alcDestroyContext(Context);
            Context = NULL;
            alcCloseDevice(Device);
            Device = NULL;
            return;
        }

        ALCint numMono = 0, numStereo = 0;
        alcGetIntegerv(Device, ALC_MONO_SOURCES, 1, &numMono);
        alcGetIntegerv(Device, ALC_STEREO_SOURCES, 1, &numStereo);

        // OpenAL specification doesn't require alcGetIntegerv() to return
        // meaningful values for ALC_MONO_SOURCES and ALC_MONO_SOURCES.
        // At least Apple's OpenAL implementation returns zeroes,
        // although it can generate reasonable number of sources.

        const int numChannels = MAX<int>(*snd_channels, 2);
        Sources.Resize(ComputeSourceCount(numMono, numStereo, numChannels));
        for (unsigned i = 0; i < Sources.Size(); i++)
        {
            alGenSources(1, &Sources[i]);
            if (getALError() != AL_NO_ERROR)
            {
                Sources.Resize(i);
                Sources.ShrinkToFit();
                break;
            }
        }
        if (Sources.Size() == 0)
        {
            Printf(TEXTCOLOR_RED" Error: could not generate any sound sources!\n");
            alcMakeContextCurrent(NULL);
            alcDestroyContext(Context);
            Context = NULL;
            alcCloseDevice(Device);
            Device = NULL;
            return;
        }
        FreeSfx = Sources;
        DPrintf("	Allocated " TEXTCOLOR_BLUE"%u" TEXTCOLOR_NORMAL" sources\n", Sources.Size());

        // [Doruk-Aksoy] Emscripten's OpenAL refuses an AL_MAX_GAIN past 1, and that error would fail the next sound's start, so ask once, quietly.
        alGetError();
        alSourcef(Sources[0], AL_MAX_GAIN, ComputeSourceMaxGain(true, ZX_MAX_AMPLIFIED_VOLUME));
        SourceMaxGain = ComputeSourceMaxGain(alGetError() == AL_NO_ERROR, ZX_MAX_AMPLIFIED_VOLUME);

        WasInWater = false;
        if (*snd_efx && ALC.EXT_EFX)
        {
            // EFX function pointers
            LOAD_FUNC(alGenEffects);
            LOAD_FUNC(alDeleteEffects);
            LOAD_FUNC(alIsEffect);
            LOAD_FUNC(alEffecti);
            LOAD_FUNC(alEffectiv);
            LOAD_FUNC(alEffectf);
            LOAD_FUNC(alEffectfv);
            LOAD_FUNC(alGetEffecti);
            LOAD_FUNC(alGetEffectiv);
            LOAD_FUNC(alGetEffectf);
            LOAD_FUNC(alGetEffectfv);

            LOAD_FUNC(alGenFilters);
            LOAD_FUNC(alDeleteFilters);
            LOAD_FUNC(alIsFilter);
            LOAD_FUNC(alFilteri);
            LOAD_FUNC(alFilteriv);
            LOAD_FUNC(alFilterf);
            LOAD_FUNC(alFilterfv);
            LOAD_FUNC(alGetFilteri);
            LOAD_FUNC(alGetFilteriv);
            LOAD_FUNC(alGetFilterf);
            LOAD_FUNC(alGetFilterfv);

            LOAD_FUNC(alGenAuxiliaryEffectSlots);
            LOAD_FUNC(alDeleteAuxiliaryEffectSlots);
            LOAD_FUNC(alIsAuxiliaryEffectSlot);
            LOAD_FUNC(alAuxiliaryEffectSloti);
            LOAD_FUNC(alAuxiliaryEffectSlotiv);
            LOAD_FUNC(alAuxiliaryEffectSlotf);
            LOAD_FUNC(alAuxiliaryEffectSlotfv);
            LOAD_FUNC(alGetAuxiliaryEffectSloti);
            LOAD_FUNC(alGetAuxiliaryEffectSlotiv);
            LOAD_FUNC(alGetAuxiliaryEffectSlotf);
            LOAD_FUNC(alGetAuxiliaryEffectSlotfv);
            if (getALError() == AL_NO_ERROR)
            {
                ALuint envReverb;
                alGenEffects(1, &envReverb);
                if (getALError() == AL_NO_ERROR)
                {
                    alEffecti(envReverb, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
                    if (alGetError() == AL_NO_ERROR)
                        DPrintf("	EAX Reverb found\n");
                    alEffecti(envReverb, AL_EFFECT_TYPE, AL_EFFECT_REVERB);
                    if (alGetError() == AL_NO_ERROR)
                        DPrintf("	Standard Reverb found\n");

                    alDeleteEffects(1, &envReverb);
                    getALError();
                }

                alGenAuxiliaryEffectSlots(1, &EnvSlot);
                alGenFilters(2, EnvFilters);
                if (getALError() == AL_NO_ERROR)
                {
                    alFilteri(EnvFilters[0], AL_FILTER_TYPE, AL_FILTER_LOWPASS);
                    alFilteri(EnvFilters[1], AL_FILTER_TYPE, AL_FILTER_LOWPASS);
                    if (getALError() == AL_NO_ERROR)
                        DPrintf("	Lowpass found\n");
                    else
                    {
                        alDeleteFilters(2, EnvFilters);
                        EnvFilters[0] = EnvFilters[1] = 0;
                        alDeleteAuxiliaryEffectSlots(1, &EnvSlot);
                        EnvSlot = 0;
                        getALError();
                    }
                }
                else
                {
                    alDeleteFilters(2, EnvFilters);
                    alDeleteAuxiliaryEffectSlots(1, &EnvSlot);
                    EnvFilters[0] = EnvFilters[1] = 0;
                    EnvSlot = 0;
                    getALError();
                }
            }
        }

        if (EnvSlot)
            Printf("  EFX enabled\n");

        // [rc4l] Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514: snd_alresampler points
        // every source at the requested AL_SOFT_source_resampler; "Default" keeps the driver's own
        // choice. The name->index lookup is the pure ComputeResamplerIndex; -1 means it's unavailable.
        if (AL.SOFT_source_resampler && strcmp(*snd_alresampler, "Default") != 0)
        {
            LPALGETSTRINGISOFT alGetStringiSOFT =
                reinterpret_cast<LPALGETSTRINGISOFT>(alGetProcAddress("alGetStringiSOFT"));
            const ALint num = alGetInteger(AL_NUM_RESAMPLERS_SOFT);
            const ALint def = alGetInteger(AL_DEFAULT_RESAMPLER_SOFT);
            std::vector<std::string> names;
            names.reserve(num);
            for (ALint i = 0; i < num; ++i)
                names.emplace_back(alGetStringiSOFT ? alGetStringiSOFT(AL_RESAMPLER_NAME_SOFT, i) : "");
            const int ridx = ComputeResamplerIndex(names, def, *snd_alresampler);
            if (ridx < 0)
                Printf(TEXTCOLOR_RED "  Failed to find resampler " TEXTCOLOR_ORANGE "%s\n", *snd_alresampler);
            else
                for (unsigned i = 0; i < Sources.Size(); ++i)
                    alSourcei(Sources[i], AL_SOURCE_RESAMPLER_SOFT, ridx);
        }
}
#undef LOAD_DEV_FUNC
#undef LOAD_FUNC

OpenALSoundRenderer::~OpenALSoundRenderer()
{
    if(!Device)
        return;

#ifdef ZX_REPLAY_AUDIO
    // Stop the audio callback before the device it renders from is closed.
    // The sink owns its subsystem teardown now, so there is nothing platform-specific left here.
    if (g_zxAudioOpen) { zx::FuaAudioSinkClose(); g_zxAudioOpen = false; }
    g_zxLoopbackDev = NULL;
#endif

    while(Streams.Size() > 0)
        delete Streams[0];

    alDeleteSources(Sources.Size(), &Sources[0]);
    Sources.Clear();
    FreeSfx.Clear();
    VoicesChanged();
    SfxGroup.Clear();
    PausableSfx.Clear();
    ReverbSfx.Clear();

    if(EnvEffects.CountUsed() > 0)
    {
        EffectMapIter iter(EnvEffects);
        EffectMap::Pair *pair;
        while(iter.NextPair(pair))
            alDeleteEffects(1, &(pair->Value));
    }
    EnvEffects.Clear();

    if (EnvSlot)
    {
        alDeleteAuxiliaryEffectSlots(1, &EnvSlot);
        alDeleteFilters(2, EnvFilters);
    }
    EnvSlot = 0;
    EnvFilters[0] = EnvFilters[1] = 0;

    alcMakeContextCurrent(NULL);
    alcDestroyContext(Context);
    Context = NULL;
    alcCloseDevice(Device);
    Device = NULL;
}

void OpenALSoundRenderer::SetSfxVolume(float volume)
{
    SfxVolume = volume;

    FSoundChan *schan = Channels;
    while(schan)
    {
        if(schan->SysChannel != NULL)
        {
            ALuint source = GET_PTRID(schan->SysChannel);
            volume = SfxVolume;

            alDeferUpdatesSOFT();
            alSourcef(source, AL_MAX_GAIN, SourceMaxGain);
            alSourcef(source, AL_GAIN, volume * schan->Volume * schan->PanGain);
        }
        schan = schan->NextChan;
    }

    getALError();
}

void OpenALSoundRenderer::SetMusicVolume(float volume)
{
    MusicVolume = volume;
    for(uint32 i = 0;i < Streams.Size();++i)
        Streams[i]->UpdateVolume();
}

unsigned int OpenALSoundRenderer::GetMSLength(SoundHandle sfx)
{
    if(sfx.data)
    {
        ALuint buffer = GET_PTRID(sfx.data);
        if(alIsBuffer(buffer))
        {
            ALint bits, channels, freq, size;
            alGetBufferi(buffer, AL_BITS, &bits);
            alGetBufferi(buffer, AL_CHANNELS, &channels);
            alGetBufferi(buffer, AL_FREQUENCY, &freq);
            alGetBufferi(buffer, AL_SIZE, &size);
            if(getALError() == AL_NO_ERROR)
                return (unsigned int)(size / (static_cast<double>(channels) * bits / 8) * 1000. / freq);
        }
    }
    return 0;
}

unsigned int OpenALSoundRenderer::GetSampleLength(SoundHandle sfx)
{
    if(sfx.data)
    {
        ALuint buffer = GET_PTRID(sfx.data);
        ALint bits, channels, size;
        alGetBufferi(buffer, AL_BITS, &bits);
        alGetBufferi(buffer, AL_CHANNELS, &channels);
        alGetBufferi(buffer, AL_SIZE, &size);
        if(getALError() == AL_NO_ERROR)
            return (ALsizei)(size / (channels * bits / 8));
    }
    return 0;
}

float OpenALSoundRenderer::GetOutputRate()
{
#ifdef PANDORA
    ALCint rate = 22050; //Default, just in case
#else
    ALCint rate = 44100; //Default, just in case
#endif
    alcGetIntegerv(Device, ALC_FREQUENCY, 1, &rate);
    return (float)rate;
}


SoundHandle OpenALSoundRenderer::LoadSoundRaw(BYTE *sfxdata, int length, int frequency, int channels, int bits, int loopstart, int loopend)
{
    SoundHandle retval = { NULL };

    if (length == 0) return retval;

    if (bits == -8)
    {
        // Simple signed->unsigned conversion
        for (int i = 0; i < length; i++)
            sfxdata[i] ^= 0x80;
        bits = -bits;
    }

    ALenum format = AL_NONE;
    if (bits == 16)
    {
        if (channels == 1) format = AL_FORMAT_MONO16;
        if (channels == 2) format = AL_FORMAT_STEREO16;
    }
    else if (bits == 8)
    {
        if (channels == 1) format = AL_FORMAT_MONO8;
        if (channels == 2) format = AL_FORMAT_STEREO8;
    }

    if (format == AL_NONE || frequency <= 0)
    {
        Printf("Unhandled format: %d bit, %d channel, %d hz\n", bits, channels, frequency);
        return retval;
    }
    length -= length % (channels * bits / 8);

    ALenum err;
    ALuint buffer = 0;
    alGenBuffers(1, &buffer);
    alBufferData(buffer, format, sfxdata, length, frequency);
    if ((err = getALError()) != AL_NO_ERROR)
    {
        Printf("Failed to buffer data: %s\n", alGetString(err));
        alDeleteBuffers(1, &buffer);
        getALError();
        return retval;
    }

    if ((loopstart > 0 || loopend > 0) && AL.SOFT_loop_points)
    {
        if (loopstart < 0)
            loopstart = 0;
        if (loopend < loopstart)
            loopend = length / (channels * bits / 8);

        ALint loops[2] = { loopstart, loopend };
        DPrintf("Setting loop points %d -> %d\n", loops[0], loops[1]);
        alBufferiv(buffer, AL_LOOP_POINTS_SOFT, loops);
        getALError();
    }
    else if (loopstart > 0 || loopend > 0)
    {
        static bool warned = false;
        if (!warned)
            Printf("Loop points not supported!\n");
        warned = true;
    }

    retval.data = MAKE_PTRID(buffer);
    return retval;
}

SoundHandle OpenALSoundRenderer::LoadSound(BYTE* sfxdata, int length)
{
    // [Doruk-Aksoy] Decoded and then made into a buffer, the two halves the level's precache runs on different threads.
    DecodedSound decoded;
    DecodeSound(sfxdata, length, decoded);
    return LoadDecodedSound(decoded);
}

bool OpenALSoundRenderer::DecodeSound(const BYTE* sfxdata, int length, DecodedSound &out)
{
    // [OpenAL] ZandroX's 3.2.1 SoundRenderer interface has no explicit default
    // loop points, so always derive them from the sample's own loop tags.
    MemoryReader reader((const char*)sfxdata, length);
    FindLoopTags(sfxdata, length, &out.loopStart, &out.loopStartSet, &out.loopEnd, &out.loopEndSet);

    out.state = DecodedSound::Failed;
    FSoundDecoder* decoder = CreateDecoder(&reader);
    if (!decoder) return true;

    ChannelConfig chans;
    SampleType type;
    decoder->getInfo(&out.rate, &chans, &type);
    const ZxSampleFormat sf = ComputeSampleFormat(chans, type);
    out.format = sf.format;
    out.sampleSize = sf.sampleSize;
    out.channels = chans;
    out.sampleType = type;
    if (out.format == AL_NONE)
    {
        out.state = DecodedSound::Unsupported;
        delete decoder;
        return true;
    }

    out.samples = decoder->readAll();
    out.state = DecodedSound::Ready;
    delete decoder;
    return true;
}

SoundHandle OpenALSoundRenderer::LoadDecodedSound(DecodedSound &decoded)
{
    SoundHandle retval = { NULL };
    if (decoded.state == DecodedSound::Unsupported)
    {
        /*Printf("Unsupported audio format: %s, %s\n", GetChannelConfigName(chans),
               GetSampleTypeName(type));*/
        Printf("Unsupported audio format: %d, %d\n", decoded.channels, decoded.sampleType);
        return retval;
    }
    if (decoded.state != DecodedSound::Ready) return retval;

    const TArray<char> &data = decoded.samples;
    ALuint buffer = 0;
    alGenBuffers(1, &buffer);
    alBufferData(buffer, decoded.format, &data[0], data.Size(), decoded.rate);

    ALenum err;
    if ((err = getALError()) != AL_NO_ERROR)
    {
        Printf("Failed to buffer data: %s\n", alGetString(err));
        alDeleteBuffers(1, &buffer);
        getALError();
        return retval;
    }

	const unsigned int samples = data.Size() / decoded.sampleSize;
	ZxLoopPoints lp = ComputeLoopPoints(decoded.loopStart, decoded.loopEnd, decoded.loopStartSet, decoded.loopEndSet, decoded.rate, samples);
	const unsigned int loop_start = lp.start;
	const unsigned int loop_end = lp.end;

	if (ComputeShouldSetLoopPoints(loop_start, loop_end, !!AL.SOFT_loop_points))
	{
		ALint loops[2] = { static_cast<ALint>(loop_start), static_cast<ALint>(loop_end) };
		DPrintf("Setting loop points %d -> %d\n", loops[0], loops[1]);
		alBufferiv(buffer, AL_LOOP_POINTS_SOFT, loops);
		// no console messages here, please!
	}

    retval.data = MAKE_PTRID(buffer);
    return retval;
}

void OpenALSoundRenderer::UnloadSound(SoundHandle sfx)
{
    if(!sfx.data)
        return;

    ALuint buffer = GET_PTRID(sfx.data);
    FSoundChan *schan = Channels;
    while(schan)
    {
        if(schan->SysChannel)
        {
            ALint bufID = 0;
            alGetSourcei(GET_PTRID(schan->SysChannel), AL_BUFFER, &bufID);
            if((ALuint)bufID == buffer)
            {
                FSoundChan *next = schan->NextChan;
                StopChannel(schan);
                schan = next;
                continue;
            }
        }
        schan = schan->NextChan;
    }

    alDeleteBuffers(1, &buffer);
    getALError();
}


SoundStream *OpenALSoundRenderer::CreateStream(SoundStreamCallback callback, int buffbytes, int flags, int samplerate, void *userdata)
{
	OpenALSoundStream *stream = new OpenALSoundStream(this);
	if (!stream->Init(callback, buffbytes, flags, samplerate, userdata))
	{
		delete stream;
		return NULL;
	}
	return stream;
}

SoundStream *OpenALSoundRenderer::OpenStream(FileReader *reader, int flags)
{
	OpenALSoundStream *stream = new OpenALSoundStream(this);
	if (!stream->Init(reader, !!(flags&SoundStream::Loop)))
	{
		delete stream;
		return NULL;
	}
	return stream;
}

// [rc4l] A source's buffer and where in it a sound starts, the buffer first since a browser's OpenAL measures an offset against the buffers already on the source: a restored sound where it had got to, held inside its buffer (ComputeRestoredSampleOffset); false, the buffer taken off again, when it had already finished or AL refused a setting.
static bool StartAt(ALuint source, ALuint buffer, FISoundChannel *reuse_chan, int chanflags, float startTime)
{
    alSourcei(source, AL_BUFFER, buffer);
    long long offset = 0;
    const bool restored = reuse_chan && reuse_chan->StartTime.AsOne != 0 && (chanflags & SNDF_ABSTIME);
    if (restored || startTime > 0.f)
    {
        ALint size = 0, bits = 0, channels = 0, frequency = 0;
        alGetBufferi(buffer, AL_SIZE, &size);
        alGetBufferi(buffer, AL_BITS, &bits);
        alGetBufferi(buffer, AL_CHANNELS, &channels);
        alGetBufferi(buffer, AL_FREQUENCY, &frequency);
        const long long length = ComputeBufferSamples(size, bits, channels);
        const bool looping = (chanflags & SNDF_LOOP) != 0;
        // [Doruk-Aksoy] A_StartSound's startTime, where a restored sound's own place does not apply.
        offset = restored ? ComputeRestoredSampleOffset(reuse_chan->StartTime.Lo, length, looping)
            : ComputeStartTimeOffset(startTime, frequency, length, looping);
    }
    if (offset >= 0) alSourcei(source, AL_SAMPLE_OFFSET, (ALint)offset);
    if (offset >= 0 && getALError() == AL_NO_ERROR) return true;
    alSourcei(source, AL_BUFFER, 0);
    getALError();
    return false;
}

FISoundChannel *OpenALSoundRenderer::StartSound(SoundHandle sfx, float vol, int pitch, int chanflags, FISoundChannel *reuse_chan, float startTime)
{
    if (FreeSfx.Size() == 0)
    {
        FSoundChan* lowest = FindLowestChannel();
        if (lowest) StopChannel(lowest);

        if (FreeSfx.Size() == 0)
            return NULL;
    }

    ALuint buffer = GET_PTRID(sfx.data);
    ALuint source = FreeSfx.Last();
    alSource3f(source, AL_POSITION, 0.f, 0.f, 0.f);
    alSource3f(source, AL_VELOCITY, 0.f, 0.f, 0.f);
    alSource3f(source, AL_DIRECTION, 0.f, 0.f, 0.f);
    alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);

    alSourcei(source, AL_LOOPING, (chanflags & SNDF_LOOP) ? AL_TRUE : AL_FALSE);

    // [Doruk-Aksoy] A 2D source sits on the listener, where a mono one plays front centre.
    ALint channels = 0;
    alGetBufferi(buffer, AL_CHANNELS, &channels);
    const float panGain = ComputeMonoPanGain(PanBasicStereo, channels, ZxPanVector{ 0.f, 0.f, 0.f }, 0.f);

    alSourcef(source, AL_REFERENCE_DISTANCE, 1.f);
    alSourcef(source, AL_MAX_DISTANCE, 1000.f);
    alSourcef(source, AL_ROLLOFF_FACTOR, 0.f);
    alSourcef(source, AL_MAX_GAIN, SourceMaxGain);
    alSourcef(source, AL_GAIN, SfxVolume * vol * panGain);
    if (AL.EXT_SOURCE_RADIUS)
        alSourcef(source, AL_SOURCE_RADIUS, 0.f);
	if (AL.SOFT_source_spatialize)
		alSourcei(source, AL_SOURCE_SPATIALIZE_SOFT, AL_AUTO_SOFT);

    if (EnvSlot)
    {
        if (!(chanflags & SNDF_NOREVERB))
        {
            alSourcei(source, AL_DIRECT_FILTER, EnvFilters[0]);
            alSource3i(source, AL_AUXILIARY_SEND_FILTER, EnvSlot, 0, EnvFilters[1]);
        }
        else
        {
            alSourcei(source, AL_DIRECT_FILTER, AL_FILTER_NULL);
            alSource3i(source, AL_AUXILIARY_SEND_FILTER, 0, 0, AL_FILTER_NULL);
        }
        alSourcef(source, AL_ROOM_ROLLOFF_FACTOR, 0.f);
    }
    if (WasInWater && !(chanflags & SNDF_NOREVERB))
        alSourcef(source, AL_PITCH, PITCH(pitch) * PITCH_MULT);
    else
        alSourcef(source, AL_PITCH, PITCH(pitch));

    if (!StartAt(source, buffer, reuse_chan, chanflags, startTime))
        return NULL;
    if ((chanflags & SNDF_NOPAUSE) || !SFXPaused)
        alSourcePlay(source);
    if (getALError() != AL_NO_ERROR)
    {
        alSourcei(source, AL_BUFFER, 0);
        getALError();
        return NULL;
    }

    if (!(chanflags & SNDF_NOREVERB))
        ReverbSfx.Push(source);
    if (!(chanflags & SNDF_NOPAUSE))
        PausableSfx.Push(source);
    SfxGroup.Push(source);
    FreeSfx.Pop();
    VoicesChanged();

    FISoundChannel* chan = reuse_chan;
    if (!chan) chan = S_GetChannel(MAKE_PTRID(source));
    else chan->SysChannel = MAKE_PTRID(source);

    chan->Rolloff.RolloffType = ROLLOFF_Log;
    chan->Rolloff.RolloffFactor = 0.f;
    chan->Rolloff.MinDistance = 1.f;
    chan->DistanceSqr = 0.f;
    chan->ManualRolloff = false;
    chan->PanGain = panGain;
    chan->PanTracked = false;
    chan->PanRadius = 0.f;

    return chan;
}

FISoundChannel *OpenALSoundRenderer::StartSound3D(SoundHandle sfx, SoundListener *listener, float vol,
    FRolloffInfo *rolloff, float distscale, int pitch, int priority, const FVector3 &pos, const FVector3 &vel,
    int channum, int chanflags, FISoundChannel *reuse_chan, float startTime)
{
    float dist_sqr = (float)(pos - listener->position).LengthSquared();

    if (FreeSfx.Size() == 0)
    {
        FSoundChan* lowest = FindLowestChannel();
        if (lowest)
        {
            if (lowest->Priority < priority || (lowest->Priority == priority &&
                lowest->DistanceSqr > dist_sqr))
                StopChannel(lowest);
        }
        if (FreeSfx.Size() == 0)
            return NULL;
    }

    bool manualRolloff = true;
    ALuint buffer = GET_PTRID(sfx.data);
    ALuint source = FreeSfx.Last();
    if (rolloff->RolloffType == ROLLOFF_Log)
    {
        if (AL.EXT_source_distance_model)
            alSourcei(source, AL_DISTANCE_MODEL, AL_INVERSE_DISTANCE);
        alSourcef(source, AL_REFERENCE_DISTANCE, rolloff->MinDistance / distscale);
        alSourcef(source, AL_MAX_DISTANCE, (1000.f + rolloff->MinDistance) / distscale);
        alSourcef(source, AL_ROLLOFF_FACTOR, rolloff->RolloffFactor);
        manualRolloff = false;
    }
    else if (rolloff->RolloffType == ROLLOFF_Linear && AL.EXT_source_distance_model)
    {
        alSourcei(source, AL_DISTANCE_MODEL, AL_LINEAR_DISTANCE);
        alSourcef(source, AL_REFERENCE_DISTANCE, rolloff->MinDistance / distscale);
        alSourcef(source, AL_MAX_DISTANCE, rolloff->MaxDistance / distscale);
        alSourcef(source, AL_ROLLOFF_FACTOR, 1.f);
        manualRolloff = false;
    }
    // [Doruk-Aksoy] Where OpenAL places the source from the listener, and its radius, for the mono pan lift below.
    FVector3 offset(0.f, 0.f, 0.f);
    float radius;
    if (manualRolloff)
    {
        // How manual rolloff works:
        //
        // If a sound is using Custom or Doom style rolloff, or Linear style
        // when AL_EXT_source_distance_model is not supported, we have to play
        // around a bit to get appropriate distance attenation. What we do is
        // calculate the attenuation that should be applied, then given an
        // Inverse Distance rolloff model with OpenAL, reverse the calculation
        // to get the distance needed for that much attenuation. The Inverse
        // Distance calculation is:
        //
        // Gain = MinDist / (MinDist + RolloffFactor*(Distance - MinDist))
        //
        // Thus, the reverse is:
        //
        // Distance = (MinDist/Gain - MinDist)/RolloffFactor + MinDist
        //
        // This can be simplified by using a MinDist and RolloffFactor of 1,
        // which makes it:
        //
        // Distance = 1.0f/Gain;
        //
        // The source position is then set that many units away from the
        // listener position, and OpenAL takes care of the rest.
        if (AL.EXT_source_distance_model)
            alSourcei(source, AL_DISTANCE_MODEL, AL_INVERSE_DISTANCE);
        alSourcef(source, AL_REFERENCE_DISTANCE, 1.f);
        alSourcef(source, AL_MAX_DISTANCE, 100000.f);
        alSourcef(source, AL_ROLLOFF_FACTOR, 1.f);

        FVector3 dir = pos - listener->position;
        if (dir.DoesNotApproximatelyEqual(FVector3(0.f, 0.f, 0.f)))
        {
            float gain = GetRolloff(rolloff, sqrtf(dist_sqr) * distscale);
            dir.Resize((gain > 0.00001f) ? 1.f / gain : 100000.f);
        }
        /* Since the OpenAL distance is decoupled from the sound's distance, get the OpenAL
         * distance that corresponds to the area radius. */
        radius = ComputeSourceRadius(AL.EXT_SOURCE_RADIUS, (chanflags & SNDF_AREA) != 0, true,
            AREA_SOUND_RADIUS, GetRolloff(rolloff, AREA_SOUND_RADIUS));
        if (AL.EXT_SOURCE_RADIUS)
        {
            alSourcef(source, AL_SOURCE_RADIUS, radius);
        }
        else if ((chanflags & SNDF_AREA) && dist_sqr < AREA_SOUND_RADIUS * AREA_SOUND_RADIUS)
        {
            FVector3 amb(0.f, !(dir.Y >= 0.f) ? -1.f : 1.f, 0.f);
            float a = sqrtf(dist_sqr) / AREA_SOUND_RADIUS;
            dir = amb + (dir - amb) * a;
        }
        dir += listener->position;

        if (dist_sqr < (0.0004f * 0.0004f))
        {
            // Head relative
            alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
            alSource3f(source, AL_POSITION, 0.f, 0.f, 0.f);
        }
        else
        {
            alSourcei(source, AL_SOURCE_RELATIVE, AL_FALSE);
            alSource3f(source, AL_POSITION, dir[0], dir[1], -dir[2]);
            offset = dir - listener->position;
        }
    }
    else
    {
        FVector3 dir = pos;
        radius = ComputeSourceRadius(AL.EXT_SOURCE_RADIUS, (chanflags & SNDF_AREA) != 0, false, AREA_SOUND_RADIUS, 0.f);
        if (AL.EXT_SOURCE_RADIUS)
            alSourcef(source, AL_SOURCE_RADIUS, radius);
        else if ((chanflags & SNDF_AREA) && dist_sqr < AREA_SOUND_RADIUS * AREA_SOUND_RADIUS)
        {
            dir -= listener->position;

            float mindist = rolloff->MinDistance / distscale;
            FVector3 amb(0.f, !(dir.Y >= 0.f) ? -mindist : mindist, 0.f);
            float a = sqrtf(dist_sqr) / AREA_SOUND_RADIUS;
            dir = amb + (dir - amb) * a;

            dir += listener->position;
        }
        if (dist_sqr < (0.0004f * 0.0004f))
        {
            // Head relative
            alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
            alSource3f(source, AL_POSITION, 0.f, 0.f, 0.f);
        }
        else
        {
            alSourcei(source, AL_SOURCE_RELATIVE, AL_FALSE);
            alSource3f(source, AL_POSITION, dir[0], dir[1], -dir[2]);
            offset = dir - listener->position;
        }
    }

        alSource3f(source, AL_VELOCITY, vel[0], vel[1], -vel[2]);
    alSource3f(source, AL_DIRECTION, 0.f, 0.f, 0.f);

    alSourcei(source, AL_LOOPING, (chanflags & SNDF_LOOP) ? AL_TRUE : AL_FALSE);

    // [Doruk-Aksoy] A mono source is lifted to equal power for where it sits around the listener, kept up by UpdateSoundParams3D as either moves.
    ALint channels = 0;
    alGetBufferi(buffer, AL_CHANNELS, &channels);
    const float panGain = ComputeMonoPanGain(PanBasicStereo, channels,
        ComputeListenerFrameOffset(offset.X, offset.Y, offset.Z, listener->angle), radius);

    alSourcef(source, AL_MAX_GAIN, SourceMaxGain);
    alSourcef(source, AL_GAIN, SfxVolume * vol * panGain);
	if (AL.SOFT_source_spatialize)
		alSourcei(source, AL_SOURCE_SPATIALIZE_SOFT, AL_TRUE);

    if (EnvSlot)
    {
        if (!(chanflags & SNDF_NOREVERB))
        {
            alSourcei(source, AL_DIRECT_FILTER, EnvFilters[0]);
            alSource3i(source, AL_AUXILIARY_SEND_FILTER, EnvSlot, 0, EnvFilters[1]);
        }
        else
        {
            alSourcei(source, AL_DIRECT_FILTER, AL_FILTER_NULL);
            alSource3i(source, AL_AUXILIARY_SEND_FILTER, 0, 0, AL_FILTER_NULL);
        }
        alSourcef(source, AL_ROOM_ROLLOFF_FACTOR, 0.f);
    }
    if (WasInWater && !(chanflags & SNDF_NOREVERB))
        alSourcef(source, AL_PITCH, PITCH(pitch) * PITCH_MULT);
    else
        alSourcef(source, AL_PITCH, PITCH(pitch));

    if (!StartAt(source, buffer, reuse_chan, chanflags, startTime))
        return NULL;
    if((chanflags&SNDF_NOPAUSE) || !SFXPaused)
        alSourcePlay(source);
    if(getALError() != AL_NO_ERROR)
    {
        alSourcei(source, AL_BUFFER, 0);
        getALError();
        return NULL;
    }

    if(!(chanflags&SNDF_NOREVERB))
        ReverbSfx.Push(source);
    if(!(chanflags&SNDF_NOPAUSE))
        PausableSfx.Push(source);
    SfxGroup.Push(source);
    FreeSfx.Pop();
    VoicesChanged();

    FISoundChannel *chan = reuse_chan;
    if(!chan) chan = S_GetChannel(MAKE_PTRID(source));
    else chan->SysChannel = MAKE_PTRID(source);

    chan->Rolloff = *rolloff;
    chan->DistanceSqr = dist_sqr;
    chan->ManualRolloff = manualRolloff;
    chan->PanGain = panGain;
    chan->PanTracked = PanBasicStereo && channels == 1;
    chan->PanRadius = radius;

    return chan;
}

void OpenALSoundRenderer::ChannelVolume(FISoundChannel *chan, float volume)
{
    if(chan == NULL || chan->SysChannel == NULL)
        return;

    alDeferUpdatesSOFT();

    ALuint source = GET_PTRID(chan->SysChannel);
    alSourcef(source, AL_GAIN, SfxVolume * volume * chan->PanGain);
}

void OpenALSoundRenderer::ChannelPitch(FISoundChannel *chan, int pitch)
{
    if(chan == NULL || chan->SysChannel == NULL)
        return;

    alDeferUpdatesSOFT();

    ALuint source = GET_PTRID(chan->SysChannel);
    const bool ui = (static_cast<FSoundChan *>(chan)->ChanFlags & CHAN_UI) != 0;
    alSourcef(source, AL_PITCH, PITCH(pitch) * (WasInWater && !ui ? PITCH_MULT : 1.f));
}

// [Doruk-Aksoy] uzdoom@15eabfd055: each sound keeps its own pitch as the listener goes under water or comes out, multiplied under it.
void OpenALSoundRenderer::SetChannelPitches(float mult)
{
    for (FSoundChan *schan = Channels; schan != NULL; schan = schan->NextChan)
    {
        if (schan->SysChannel != NULL && !(schan->ChanFlags & CHAN_UI))
            alSourcef(GET_PTRID(schan->SysChannel), AL_PITCH, PITCH(schan->Pitch) * mult);
    }
}

void OpenALSoundRenderer::StopChannel(FISoundChannel *chan)
{
    if (chan == NULL || chan->SysChannel == NULL)
        return;

    ALuint source = GET_PTRID(chan->SysChannel);
    // Release first, so it can be properly marked as evicted if it's being
    // forcefully killed
    S_ChannelEnded(chan);

    alSourceRewind(source);
    alSourcei(source, AL_BUFFER, 0);
    getALError();

    uint32 i;
    if ((i = PausableSfx.Find(source)) < PausableSfx.Size())
        PausableSfx.Delete(i);
    if ((i = ReverbSfx.Find(source)) < ReverbSfx.Size())
        ReverbSfx.Delete(i);

    SfxGroup.Delete(SfxGroup.Find(source));
    FreeSfx.Push(source);
    VoicesChanged();
}

unsigned int OpenALSoundRenderer::GetPosition(FISoundChannel *chan)
{
    if(chan == NULL || chan->SysChannel == NULL)
        return 0;

    const ALuint source = GET_PTRID(chan->SysChannel);
    ALint state = AL_INITIAL, pos = 0;
    alGetSourcei(source, AL_SOURCE_STATE, &state);
    alGetSourcei(source, AL_SAMPLE_OFFSET, &pos);
    if(getALError() == AL_NO_ERROR)
        return ComputeSourcePosition(state == AL_STOPPED, pos);
    return 0;
}


void OpenALSoundRenderer::SetSfxPaused(bool paused, int slot)
{
    int oldslots = SFXPaused;

    if (paused)
    {
        SFXPaused |= 1 << slot;
        if (oldslots == 0 && PausableSfx.Size() > 0)
        {
            alSourcePausev(PausableSfx.Size(), &PausableSfx[0]);
            getALError();
            PurgeStoppedSources();
        }
    }
    else
    {
        SFXPaused &= ~(1 << slot);
        if (SFXPaused == 0 && oldslots != 0 && PausableSfx.Size() > 0)
        {
            alSourcePlayv(PausableSfx.Size(), &PausableSfx[0]);
            getALError();
        }
    }
}

void OpenALSoundRenderer::SetInactive(SoundRenderer::EInactiveState state)
{
    switch (state)
    {
    case SoundRenderer::INACTIVE_Active:
        alListenerf(AL_GAIN, 1.0f);
        if (ALC.SOFT_pause_device)
        {
            alcDeviceResumeSOFT(Device);
            getALCError(Device);
        }
        break;

    case SoundRenderer::INACTIVE_Complete:
        if (ALC.SOFT_pause_device)
        {
            alcDevicePauseSOFT(Device);
            getALCError(Device);
        }
        /* fall-through */
    case SoundRenderer::INACTIVE_Mute:
        alListenerf(AL_GAIN, 0.0f);
        break;
    }
}

void OpenALSoundRenderer::Sync(bool sync)
{
    if (sync)
    {
        if (SfxGroup.Size() > 0)
        {
            alSourcePausev(SfxGroup.Size(), &SfxGroup[0]);
            getALError();
            PurgeStoppedSources();
        }
    }
    else
    {
        // Might already be something to handle this; basically, get a vector
        // of all values in SfxGroup that are not also in PausableSfx (when
        // SFXPaused is non-0).
        TArray<ALuint> toplay = SfxGroup;
        if (SFXPaused)
        {
            uint32 i = 0;
            while (i < toplay.Size())
            {
                uint32 p = PausableSfx.Find(toplay[i]);
                if (p < PausableSfx.Size())
                    toplay.Delete(i);
                else
                    i++;
            }
        }
        if (toplay.Size() > 0)
        {
            alSourcePlayv(toplay.Size(), &toplay[0]);
            getALError();
        }
    }
}

void OpenALSoundRenderer::UpdateSoundParams3D(SoundListener *listener, FISoundChannel *chan, bool areasound, const FVector3 &pos, const FVector3 &vel)
{
	if(chan == NULL || chan->SysChannel == NULL)
		return;

	FVector3 dir = pos - listener->position;
	chan->DistanceSqr = (float)dir.LengthSquared();
	VoicesChanged();

	if(chan->ManualRolloff)
	{
		if(!AL.EXT_SOURCE_RADIUS && areasound &&
		   chan->DistanceSqr < AREA_SOUND_RADIUS*AREA_SOUND_RADIUS)
		{
			FVector3 amb(0.f, !(dir.Y>=0.f) ? -1.f : 1.f, 0.f);
			float a = sqrtf(chan->DistanceSqr) / AREA_SOUND_RADIUS;
			dir = amb + (dir-amb)*a;
		}
		if(dir.DoesNotApproximatelyEqual(FVector3(0.f, 0.f, 0.f)))
		{
			float gain = GetRolloff(&chan->Rolloff, sqrtf(chan->DistanceSqr)*chan->DistanceScale);
			dir.Resize((gain > 0.00001f) ? 1.f/gain : 100000.f);
		}
	}
	else if(!AL.EXT_SOURCE_RADIUS && areasound &&
			chan->DistanceSqr < AREA_SOUND_RADIUS*AREA_SOUND_RADIUS)
	{
		float mindist = chan->Rolloff.MinDistance / chan->DistanceScale;
		FVector3 amb(0.f, !(dir.Y>=0.f) ? -mindist : mindist, 0.f);
		float a = sqrtf(chan->DistanceSqr) / AREA_SOUND_RADIUS;
		dir = amb + (dir-amb)*a;
	}
	// [Doruk-Aksoy] Where OpenAL places the source from the listener, nowhere when it is head-relative.
	const bool headRelative = chan->DistanceSqr < (0.0004f*0.0004f);
	const FVector3 offset = headRelative ? FVector3(0.f, 0.f, 0.f) : dir;
	dir += listener->position;

	alDeferUpdatesSOFT();
	ALuint source = GET_PTRID(chan->SysChannel);

	if(headRelative)
	{
		alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
		alSource3f(source, AL_POSITION, 0.f, 0.f, 0.f);
	}
	else
	{
		alSourcei(source, AL_SOURCE_RELATIVE, AL_FALSE);
		alSource3f(source, AL_POSITION, dir[0], dir[1], -dir[2]);
	}
	alSource3f(source, AL_VELOCITY, vel[0], vel[1], -vel[2]);

	// [Doruk-Aksoy] A mono source's equal-power lift follows it around the listener, so it is set again whenever it changes.
	if(chan->PanTracked)
	{
		const float panGain = ComputeMonoPanGain(PanBasicStereo, 1,
			ComputeListenerFrameOffset(offset.X, offset.Y, offset.Z, listener->angle), chan->PanRadius);
		if(panGain != chan->PanGain)
		{
			chan->PanGain = panGain;
			alSourcef(source, AL_GAIN, SfxVolume * static_cast<FSoundChan *>(chan)->Volume * panGain);
		}
	}
	getALError();
}

void OpenALSoundRenderer::UpdateListener(SoundListener *listener)
{
    if(!listener->valid)
        return;

    alDeferUpdatesSOFT();

    float angle = listener->angle;
    ALfloat orient[6];
    // forward
    orient[0] = (float) cos(angle);
    orient[1] = 0.f;
    orient[2] = (float) -sin(angle);
    // up
    orient[3] = 0.f;
    // [MGOOOOOO] features/reverse-gravity: a turned-over view hears with its head down, its right being the world's left.
    orient[4] = listener->upsideDown ? -1.f : 1.f;
    orient[5] = 0.f;

    alListenerfv(AL_ORIENTATION, orient);
    alListener3f(AL_POSITION, listener->position.X,
                              listener->position.Y,
                             -listener->position.Z);
    alListener3f(AL_VELOCITY, listener->velocity.X,
                              listener->velocity.Y,
                             -listener->velocity.Z);
    getALError();

    const ReverbContainer *env = ForcedEnvironment;
    if(!env)
    {
        env = listener->Environment;
        if(!env)
            env = DefaultEnvironments[0];
    }
    if(env != PrevEnvironment || env->Modified)
    {
        PrevEnvironment = env;
        DPrintf("Reverb Environment %s\n", env->Name);

        if(EnvSlot != 0)
            LoadReverb(env);

        const_cast<ReverbContainer*>(env)->Modified = false;
    }

    if(listener->underwater || env->SoftwareWater)
    {
        if(!WasInWater)
        {
            WasInWater = true;

            if(EnvSlot != 0 && *snd_waterreverb)
            {
                // Find the "Underwater" reverb environment
                env = S_FindEnvironment(0x1600);
                LoadReverb(env ? env : DefaultEnvironments[0]);

                alFilterf(EnvFilters[0], AL_LOWPASS_GAIN, 1.f);
                alFilterf(EnvFilters[0], AL_LOWPASS_GAINHF, 0.125f);
                alFilterf(EnvFilters[1], AL_LOWPASS_GAIN, 1.f);
                alFilterf(EnvFilters[1], AL_LOWPASS_GAINHF, 1.f);

                // Apply the updated filters on the sources
                for(uint32 i = 0;i < ReverbSfx.Size();++i)
                {
                    alSourcei(ReverbSfx[i], AL_DIRECT_FILTER, EnvFilters[0]);
                    alSource3i(ReverbSfx[i], AL_AUXILIARY_SEND_FILTER, EnvSlot, 0, EnvFilters[1]);
                }
            }

            SetChannelPitches(PITCH_MULT);
            getALError();
        }
    }
    else if(WasInWater)
    {
        WasInWater = false;

        if(EnvSlot != 0)
        {
            LoadReverb(env);

            alFilterf(EnvFilters[0], AL_LOWPASS_GAIN, 1.f);
            alFilterf(EnvFilters[0], AL_LOWPASS_GAINHF, 1.f);
            alFilterf(EnvFilters[1], AL_LOWPASS_GAIN, 1.f);
            alFilterf(EnvFilters[1], AL_LOWPASS_GAINHF, 1.f);
            for(uint32 i = 0;i < ReverbSfx.Size();++i)
            {
                alSourcei(ReverbSfx[i], AL_DIRECT_FILTER, EnvFilters[0]);
                alSource3i(ReverbSfx[i], AL_AUXILIARY_SEND_FILTER, EnvSlot, 0, EnvFilters[1]);
            }
        }

        SetChannelPitches(1.f);
        getALError();
    }
}

void OpenALSoundRenderer::UpdateSounds()
{
    alProcessUpdatesSOFT();

    // For some reason this isn't being called?
    for(uint32 i = 0;i < Streams.Size();++i)
        Streams[i]->IsEnded();

    if(ALC.EXT_disconnect)
    {
        ALCint connected = ALC_TRUE;
        alcGetIntegerv(Device, ALC_CONNECTED, 1, &connected);
        if(connected == ALC_FALSE)
        {
            Printf("Sound device disconnected; restarting...\n");
            static char snd_reset[] = "snd_reset";
            AddCommandString(snd_reset);
            return;
        }
    }

    PurgeStoppedSources();
}

bool OpenALSoundRenderer::IsValid()
{
    return Device != NULL;
}

void OpenALSoundRenderer::MarkStartTime(FISoundChannel *chan)
{
    // FIXME: Get current time (preferably from the audio clock, but the system
    // time will have to do)
    chan->StartTime.AsOne = 0;
}

float OpenALSoundRenderer::GetAudibility(FISoundChannel *chan)
{
    if(chan == NULL || chan->SysChannel == NULL)
        return 0.f;

    ALuint source = GET_PTRID(chan->SysChannel);
    ALfloat volume = 0.f;

    alGetSourcef(source, AL_GAIN, &volume);
    getALError();

    volume *= GetRolloff(&chan->Rolloff, (float) sqrt(chan->DistanceSqr) * chan->DistanceScale);
    return volume;
}

float OpenALSoundRenderer::GetPlaybackRate(FISoundChannel *chan)
{
    if(chan == NULL || chan->SysChannel == NULL)
        return 0.f;

    ALfloat rate = 0.f;
    alGetSourcef(GET_PTRID(chan->SysChannel), AL_PITCH, &rate);
    getALError();
    return rate;
}


void OpenALSoundRenderer::PrintStatus()
{
    Printf("Output device: " TEXTCOLOR_ORANGE "%s\n", alcGetString(Device, ALC_DEVICE_SPECIFIER));
    getALCError(Device);

    ALCint frequency, major, minor, mono, stereo;
    alcGetIntegerv(Device, ALC_FREQUENCY, 1, &frequency);
    alcGetIntegerv(Device, ALC_MAJOR_VERSION, 1, &major);
    alcGetIntegerv(Device, ALC_MINOR_VERSION, 1, &minor);
    alcGetIntegerv(Device, ALC_MONO_SOURCES, 1, &mono);
    alcGetIntegerv(Device, ALC_STEREO_SOURCES, 1, &stereo);
    if(getALCError(Device) == AL_NO_ERROR)
    {
        Printf("Device sample rate: " TEXTCOLOR_BLUE "%d" TEXTCOLOR_NORMAL "hz\n", frequency);
        Printf("ALC Version: " TEXTCOLOR_BLUE "%d.%d\n", major, minor);
        Printf("ALC Extensions: " TEXTCOLOR_ORANGE "%s\n", alcGetString(Device, ALC_EXTENSIONS));
        Printf("Available sources: " TEXTCOLOR_BLUE "%d" TEXTCOLOR_NORMAL " (" TEXTCOLOR_BLUE "%d" TEXTCOLOR_NORMAL " mono, " TEXTCOLOR_BLUE "%d" TEXTCOLOR_NORMAL " stereo)\n", mono+stereo, mono, stereo);
    }
    if(!alcIsExtensionPresent(Device, "ALC_EXT_EFX"))
        Printf("EFX not found\n");
    else
    {
        ALCint sends;
        alcGetIntegerv(Device, ALC_EFX_MAJOR_VERSION, 1, &major);
        alcGetIntegerv(Device, ALC_EFX_MINOR_VERSION, 1, &minor);
        alcGetIntegerv(Device, ALC_MAX_AUXILIARY_SENDS, 1, &sends);
        if(getALCError(Device) == AL_NO_ERROR)
        {
            Printf("EFX Version: " TEXTCOLOR_BLUE "%d.%d\n", major, minor);
            Printf("Auxiliary sends: " TEXTCOLOR_BLUE "%d\n", sends);
        }
    }
    Printf("Vendor: " TEXTCOLOR_ORANGE "%s\n", alGetString(AL_VENDOR));
    Printf("Renderer: " TEXTCOLOR_ORANGE "%s\n", alGetString(AL_RENDERER));
    Printf("Version: " TEXTCOLOR_ORANGE "%s\n", alGetString(AL_VERSION));
    Printf("Extensions: " TEXTCOLOR_ORANGE "%s\n", alGetString(AL_EXTENSIONS));
    getALError();
}

FString OpenALSoundRenderer::GatherStats()
{
    ALCint updates = 1;
    alcGetIntegerv(Device, ALC_REFRESH, 1, &updates);
    getALCError(Device);

    uint32 total = Sources.Size();
    uint32 used = SfxGroup.Size()+Streams.Size();
    uint32 unused = FreeSfx.Size();

    FString out;
    out.Format("%u sources (" TEXTCOLOR_YELLOW "%u" TEXTCOLOR_NORMAL " active, " TEXTCOLOR_YELLOW "%u" TEXTCOLOR_NORMAL " free), Update interval: " TEXTCOLOR_YELLOW "%d" TEXTCOLOR_NORMAL "ms",
               total, used, unused, 1000/updates);
    return out;
}

void OpenALSoundRenderer::PrintDriversList()
{
    const ALCchar *drivers = (alcIsExtensionPresent(NULL, "ALC_ENUMERATE_ALL_EXT") ?
        alcGetString(NULL, ALC_ALL_DEVICES_SPECIFIER) :
        alcGetString(NULL, ALC_DEVICE_SPECIFIER));
    if (drivers == NULL)
    {
        Printf(TEXTCOLOR_YELLOW"Failed to retrieve device list: %s\n", alcGetString(NULL, alcGetError(NULL)));
        return;
    }

    const ALCchar* current = NULL;
    if (alcIsExtensionPresent(Device, "ALC_ENUMERATE_ALL_EXT"))
        current = alcGetString(Device, ALC_ALL_DEVICES_SPECIFIER);
    if (alcGetError(Device) != ALC_NO_ERROR || !current)
        current = alcGetString(Device, ALC_DEVICE_SPECIFIER);
    if (current == NULL)
    {
        Printf(TEXTCOLOR_YELLOW"Failed to retrieve device name: %s\n", alcGetString(Device, alcGetError(Device)));
        return;
    }

    Printf("%c%s%2d. %s\n", ' ', ((strcmp(snd_aldevice, "Default") == 0) ? TEXTCOLOR_BOLD : ""), 0,
        "Default");
    for (int i = 1; *drivers; i++)
    {
        Printf("%c%s%2d. %s\n", ((strcmp(current, drivers) == 0) ? '*' : ' '),
            ((strcmp(*snd_aldevice, drivers) == 0) ? TEXTCOLOR_BOLD : ""), i,
            drivers);
        drivers += strlen(drivers) + 1;
    }
}

void OpenALSoundRenderer::PurgeStoppedSources()
{
    // Release channels that are stopped
    for(uint32 i = 0;i < SfxGroup.Size();++i)
    {
        ALuint src = SfxGroup[i];
        ALint state = AL_INITIAL;
        alGetSourcei(src, AL_SOURCE_STATE, &state);
        if(state == AL_INITIAL || state == AL_PLAYING || state == AL_PAUSED)
            continue;

        FSoundChan *schan = Channels;
        while(schan)
        {
            if(schan->SysChannel != NULL && src == GET_PTRID(schan->SysChannel))
            {
                StopChannel(schan);
                break;
            }
            schan = schan->NextChan;
        }
    }
    getALError();
}

void OpenALSoundRenderer::LoadReverb(const ReverbContainer *env)
{
    ALuint *envReverb = EnvEffects.CheckKey(env->ID);
    bool doLoad = (env->Modified || !envReverb);

    if(!envReverb)
    {
        bool ok = false;

        envReverb = &EnvEffects.Insert(env->ID, 0);
        alGenEffects(1, envReverb);
        if(getALError() == AL_NO_ERROR)
        {
            alEffecti(*envReverb, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
            ok = (alGetError() == AL_NO_ERROR);
            if(!ok)
            {
                alEffecti(*envReverb, AL_EFFECT_TYPE, AL_EFFECT_REVERB);
                ok = (alGetError() == AL_NO_ERROR);
            }
            if(!ok)
            {
                alEffecti(*envReverb, AL_EFFECT_TYPE, AL_EFFECT_NULL);
                ok = (alGetError() == AL_NO_ERROR);
            }
            if(!ok)
            {
                alDeleteEffects(1, envReverb);
                getALError();
            }
        }
        if(!ok)
        {
            *envReverb = 0;
            doLoad = false;
        }
    }

    if(doLoad)
    {
        const REVERB_PROPERTIES &props = env->Properties;
        ALint type = AL_EFFECT_NULL;

        alGetEffecti(*envReverb, AL_EFFECT_TYPE, &type);
#define mB2Gain(x) ((float)pow(10., (x)/2000.))
        if(type == AL_EFFECT_EAXREVERB)
        {
            ALfloat reflectpan[3] = { props.ReflectionsPan0,
                                      props.ReflectionsPan1,
                                      props.ReflectionsPan2 };
            ALfloat latepan[3] = { props.ReverbPan0, props.ReverbPan1,
                                   props.ReverbPan2 };
#undef SETPARAM
#define SETPARAM(e,t,v) alEffectf((e), AL_EAXREVERB_##t, clamp((v), AL_EAXREVERB_MIN_##t, AL_EAXREVERB_MAX_##t))
            SETPARAM(*envReverb, DIFFUSION, props.EnvDiffusion);
            SETPARAM(*envReverb, DENSITY, powf(props.EnvSize, 3.0f) * 0.0625f);
            SETPARAM(*envReverb, GAIN, mB2Gain(props.Room));
            SETPARAM(*envReverb, GAINHF, mB2Gain(props.RoomHF));
            SETPARAM(*envReverb, GAINLF, mB2Gain(props.RoomLF));
            SETPARAM(*envReverb, DECAY_TIME, props.DecayTime);
            SETPARAM(*envReverb, DECAY_HFRATIO, props.DecayHFRatio);
            SETPARAM(*envReverb, DECAY_LFRATIO, props.DecayLFRatio);
            SETPARAM(*envReverb, REFLECTIONS_GAIN, mB2Gain(props.Reflections));
            SETPARAM(*envReverb, REFLECTIONS_DELAY, props.ReflectionsDelay);
            alEffectfv(*envReverb, AL_EAXREVERB_REFLECTIONS_PAN, reflectpan);
            SETPARAM(*envReverb, LATE_REVERB_GAIN, mB2Gain(props.Reverb));
            SETPARAM(*envReverb, LATE_REVERB_DELAY, props.ReverbDelay);
            alEffectfv(*envReverb, AL_EAXREVERB_LATE_REVERB_PAN, latepan);
            SETPARAM(*envReverb, ECHO_TIME, props.EchoTime);
            SETPARAM(*envReverb, ECHO_DEPTH, props.EchoDepth);
            SETPARAM(*envReverb, MODULATION_TIME, props.ModulationTime);
            SETPARAM(*envReverb, MODULATION_DEPTH, props.ModulationDepth);
            SETPARAM(*envReverb, AIR_ABSORPTION_GAINHF, mB2Gain(props.AirAbsorptionHF));
            SETPARAM(*envReverb, HFREFERENCE, props.HFReference);
            SETPARAM(*envReverb, LFREFERENCE, props.LFReference);
            SETPARAM(*envReverb, ROOM_ROLLOFF_FACTOR, props.RoomRolloffFactor);
            alEffecti(*envReverb, AL_EAXREVERB_DECAY_HFLIMIT,
                      (props.Flags&REVERB_FLAGS_DECAYHFLIMIT)?AL_TRUE:AL_FALSE);
#undef SETPARAM
        }
        else if(type == AL_EFFECT_REVERB)
        {
#define SETPARAM(e,t,v) alEffectf((e), AL_REVERB_##t, clamp((v), AL_REVERB_MIN_##t, AL_REVERB_MAX_##t))
            SETPARAM(*envReverb, DIFFUSION, props.EnvDiffusion);
            SETPARAM(*envReverb, DENSITY, powf(props.EnvSize, 3.0f) * 0.0625f);
            SETPARAM(*envReverb, GAIN, mB2Gain(props.Room));
            SETPARAM(*envReverb, GAINHF, mB2Gain(props.RoomHF));
            SETPARAM(*envReverb, DECAY_TIME, props.DecayTime);
            SETPARAM(*envReverb, DECAY_HFRATIO, props.DecayHFRatio);
            SETPARAM(*envReverb, REFLECTIONS_GAIN, mB2Gain(props.Reflections));
            SETPARAM(*envReverb, REFLECTIONS_DELAY, props.ReflectionsDelay);
            SETPARAM(*envReverb, LATE_REVERB_GAIN, mB2Gain(props.Reverb));
            SETPARAM(*envReverb, LATE_REVERB_DELAY, props.ReverbDelay);
            SETPARAM(*envReverb, AIR_ABSORPTION_GAINHF, mB2Gain(props.AirAbsorptionHF));
            SETPARAM(*envReverb, ROOM_ROLLOFF_FACTOR, props.RoomRolloffFactor);
            alEffecti(*envReverb, AL_REVERB_DECAY_HFLIMIT,
                      (props.Flags&REVERB_FLAGS_DECAYHFLIMIT)?AL_TRUE:AL_FALSE);
#undef SETPARAM
        }
#undef mB2Gain
    }

    alAuxiliaryEffectSloti(EnvSlot, AL_EFFECTSLOT_EFFECT, *envReverb);
    getALError();
}

FSoundChan *OpenALSoundRenderer::FindLowestChannel()
{
    // [Doruk-Aksoy] While a tic's queued sounds start, most find every voice busy and ask again for an answer only a voice starting or stopping changes.
    const void *kept;
    if (ComputeMemoRecall(g_lowestVoice, kept)) return (FSoundChan *)kept;
    FSoundChan *schan = Channels;
    FSoundChan *lowest = NULL;
    while(schan)
    {
        if(schan->SysChannel != NULL)
        {
            if(!lowest || ComputeVoiceLower(schan->Priority, schan->DistanceSqr, lowest->Priority, lowest->DistanceSqr))
                lowest = schan;
        }
        schan = schan->NextChan;
    }
    ComputeMemoKeep(g_lowestVoice, lowest);
    return lowest;
}

void OpenALSoundRenderer::KeepLowestVoice(bool keep)
{
    if (keep) ComputeMemoBegin(g_lowestVoice);
    else ComputeMemoEnd(g_lowestVoice);
}

#endif // NO_OPENAL
