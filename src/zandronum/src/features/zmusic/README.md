# ZMusic

Every song plays through UZDoom's music library, ZMusic, vendored unmodified in `deps/zmusic`
(`deps/zmusic/VENDORED.md`). It replaced the engine's own players: OPL, TiMidity, FluidSynth through a
system library, DUMB and Game_Music_Emu.

- **MIDI devices:** FluidSynth (the default, `snd_mididevice -5`), OPL (Nuked OPL3 by default,
  `opl_core 3`), libADL, libOPN, GUS emulation, TiMidity++ and WildMidi, plus the system's MIDI ports. A device
  that cannot open falls back along ZMusic's own chain and says so in the console.
- **Soundfonts:** every `.sf2`, `.wopl`, `.wopn` and zipped GUS patch set in the
  `SoundfontSearch.Directories` paths of the config (`$PROGDIR/soundfonts` and `$PROGDIR/fm_banks` by
  default). `fluid_patchset` and `timidity_config` name one by its file name and default to the bundled
  GeneralUser GS, which is also picked when the name finds nothing. UZDoom's FM banks ship in `fm_banks`
  (`tools/fm_banks`), and the OPN synth's default `xg.wopn` is in the engine's pk3.
- **Menus:** Sound Options, MIDI device options holds one menu per synth, as UZDoom's does; each patch set or
  bank picker lists the files found at startup.
- **SNDINFO:** `$mididevice` takes every ZMusic device (`wildmidi`, `adl` and `opn` too) and, after a comma,
  the argument string ZMusic opens it with, as in UZDoom.
- **Modules, chiptunes and streams:** DUMB or libxmp (`mod_preferred_player`), Game_Music_Emu, and
  libsndfile and mpg123 linked from the engine's own static libraries.
- **Songs ZMusic refuses:** `S_ChangeMusic` opens them again as an OpenAL stream through the engine's own
  decoders (`features/sound-decoders`), so the browser build, which has no libsndfile or mpg123, still plays
  WAV, FLAC, Ogg and MP3 music. `fua_music_nozmusic 1` (diagnostics builds) sends every song there, which
  `fuactl scenarios musicstream` uses.
- **Volume:** a song starts at its SNDINFO `$musicvolume` and a script's `SetMusicVolume` multiplies it until
  the next song, as before. UZDoom's replay gain (`mus_usereplaygain`) is not ported.
- CD audio and URL songs are gone, as in UZDoom: a MAPINFO `cdtrack` always falls back to the map's song.

`writewave` and `writemidi` dump a MIDI song as UZDoom's do. `node tools/fuactl/uzdoom/musicparity.mjs`
renders one song on OPL, ADL, OPN, TiMidity++ and FluidSynth in both engines and requires the same samples. `fua_musicstats` (diagnostics builds only)
prints `stat music` with the MIDI device playing first, which `fuactl scenarios mididefault` reads.

## In-engine hooks

- `s_sound.cpp`: `S_ChangeMusic` opens a song with `S_OpenSong`, starts it with `S_StartMusicPlaying`
  and `S_CreateStream`; `S_StopMusic` closes it with `S_CloseSong`; `S_UpdateSounds` calls `ZMusic_Update`;
  pause and resume go through `S_PauseMusic` and `S_ResumeMusic`; `S_Start` calls `S_ResetMusic`.
- `sound/i_sound.cpp`: `I_InitMusic` after the sound renderer, `I_ShutdownMusic` at exit.
- `sound/i_music.h`: the engine-facing declarations; `g_level.cpp` and `p_conversation.cpp` call
  `I_SetMusicVolume`.
- `menu/menudef.cpp`: `I_BuildMIDIMenuList` fills the MIDI device option from ZMusic's list, and
  `I_BuildMusicMenuLists` the patch set and bank pickers.
- `s_advsound.cpp`: `$mididevice` reads its device with `ComputeSndinfoMidiDevice` and keeps its arguments.
- `sound/i_soundinternal.h`: `SampleType` and `ChannelConfig` come from `zmusic.h`; the OpenAL decoders are
  `FSoundDecoder`, `FMPG123Decoder` and `FSndFileDecoder`, so they never share a name with ZMusic's.
- `gameconfigfile.cpp`: the `SoundfontSearch.Directories` defaults.
- `features/config-migrate`: version 5 resets `fluid_reverb` and `fluid_chorus` to their new defaults.
- `src/zandronum/CMakeLists.txt`: adds `deps/zmusic` as static libraries for every build; a dedicated
  server's copy links no ALSA, libsndfile or mpg123; DUMB's copy of libvorbis' `lpc.c` is renamed so it never
  clashes with the vorbis libsndfile links; ZMusic builds without the engine's `/fp:fast`, as in UZDoom, since
  FluidSynth and TiMidity++ otherwise round differently.

The pure part is `computation/zmusic_compute`: the stream format, sample widening, the volume factor's
range, device names and IDs (`writewave`'s and SNDINFO's), `mod_samplerate`'s rates, soundfont detection and picking, and absolute paths.
