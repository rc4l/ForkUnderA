// [rc4l] Pure MIDI-device-selection logic, extracted from MIDIStreamer::SelectMIDIDevice
// so it can be unit-tested without linking the engine. Build-time choices (fluidsynth
// availability, platform) are passed in as runtime args so every combination is
// coverable. Values mirror EMidiDevice (s_sound.h); the caller static_asserts they stay
// in sync. Implementation in midi_device_compute.cpp.
#ifndef ZX_MIDI_DEVICE_COMPUTE_H
#define ZX_MIDI_DEVICE_COMPUTE_H

// [rc4l] MIDI device ids, mirroring EMidiDevice in s_sound.h.
enum
{
	ZX_MDEV_DEFAULT    = -1,
	ZX_MDEV_MMAPI      = 0,
	ZX_MDEV_OPL        = 1,
	ZX_MDEV_SNDSYS       = 2,
	ZX_MDEV_TIMIDITY   = 3,
	ZX_MDEV_FLUIDSYNTH = 4,
	ZX_MDEV_GUS        = 5,
};

// [rc4l] Resolve the concrete MIDI device to play on from the requested device and config.
// requestedDevice: the song's explicit device, or ZX_MDEV_DEFAULT for "use the cvar".
// sndMidiDevice: the snd_mididevice cvar value. hasFluidsynth/isWin32: build flags.
// ZX_MDEV_SNDSYS is upstream's MDEV_SNDSYS (uzdoom@1a40c95f8); the SNDINFO keyword
// "fmod" still parses so existing configs naming it keep working.
// [Doruk-Aksoy] ZX_MDEV_SNDSYS and snd_mididevice -1 both resolve to ComputeMidiDefaultSynth.
int ComputeMidiDeviceDefault(int requestedDevice, int sndMidiDevice,
	bool hasFluidsynth, bool isWin32);

// [Doruk-Aksoy] The synth "Default" means: FluidSynth when it is compiled in, else the built-in OPL synth.
int ComputeMidiDefaultSynth(bool hasFluidsynth);

// [Doruk-Aksoy] The menu and snd_listmididevices name for snd_mididevice -1.
const char *ComputeMidiDefaultLabel(bool hasFluidsynth);

// [Doruk-Aksoy] The device to try when `device` cannot be opened: OPL, or ZX_MDEV_DEFAULT once OPL itself failed.
int ComputeMidiDeviceFallback(int device);

// [Doruk-Aksoy] A device's name for the console, such as "FluidSynth" or "OPL".
const char *ComputeMidiDeviceName(int device);

#endif // ZX_MIDI_DEVICE_COMPUTE_H
