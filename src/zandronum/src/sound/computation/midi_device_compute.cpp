// [rc4l] Implementation of the pure MIDI-device-selection computation. No engine
// dependencies, so both the engine and the standalone test build compile this TU.
#include "sound/computation/midi_device_compute.h"

int ComputeMidiDefaultSynth(bool hasFluidsynth)
{
	return hasFluidsynth ? ZX_MDEV_FLUIDSYNTH : ZX_MDEV_OPL;
}

const char *ComputeMidiDefaultLabel(bool hasFluidsynth)
{
	return hasFluidsynth ? "Default (FluidSynth)" : "Default (OPL)";
}

int ComputeMidiDeviceDefault(int requestedDevice, int sndMidiDevice,
	bool hasFluidsynth, bool isWin32)
{
	const int defaultSynth = ComputeMidiDefaultSynth(hasFluidsynth);

	// [Doruk-Aksoy] A song asking for the sound system's synth (SNDINFO "fmod"/"sndsys") gets the default synth, as FMOD's was.
	if (requestedDevice == ZX_MDEV_SNDSYS)
		return defaultSynth;

	// An explicitly-selected device is honored as-is.
	if (requestedDevice != ZX_MDEV_DEFAULT)
		return requestedDevice;

	switch (sndMidiDevice)
	{
	case -1: return defaultSynth;
	case -2: return ZX_MDEV_TIMIDITY;
	case -3: return ZX_MDEV_OPL;
	case -4: return ZX_MDEV_GUS;
	case -5:
		// Fluidsynth only when compiled in; otherwise this value falls through to the
		// platform default like any other unknown value.
		if (hasFluidsynth)
			return ZX_MDEV_FLUIDSYNTH;
		return isWin32 ? ZX_MDEV_MMAPI : defaultSynth;
	default:
		return isWin32 ? ZX_MDEV_MMAPI : defaultSynth;
	}
}

int ComputeMidiDeviceFallback(int device)
{
	return device == ZX_MDEV_OPL ? ZX_MDEV_DEFAULT : ZX_MDEV_OPL;
}

const char *ComputeMidiDeviceName(int device)
{
	switch (device)
	{
	case ZX_MDEV_MMAPI: return "Windows MIDI";
	case ZX_MDEV_OPL: return "OPL";
	case ZX_MDEV_SNDSYS: return "Sound system synth";
	case ZX_MDEV_TIMIDITY: return "TiMidity++";
	case ZX_MDEV_FLUIDSYNTH: return "FluidSynth";
	case ZX_MDEV_GUS: return "GUS";
	default: return "Default MIDI device";
	}
}
