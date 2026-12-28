// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Implementation of the pure OpenAL playback math. No engine or OpenAL dependencies,
// so both the engine and the standalone test build compile this TU.
#include "features/openal-sound/computation/oal_playback_compute.h"
#include <cmath>

namespace
{
// [rc4l] Mirror of the engine's Scale(a, srate, 1000): a * srate / 1000 via 64-bit math.
unsigned int ScaleMs(unsigned int value, int srate)
{
	return (unsigned int)(int)(((long long)(int)value * srate) / 1000);
}
}

float ComputeRolloff(int rolloffType, float minDistance, float maxDistanceOrFactor,
	float distance, const unsigned char *soundCurve, int soundCurveSize)
{
	if (distance <= minDistance)
		return 1.f;

	// Logarithmic rolloff has no max distance where it goes silent.
	if (rolloffType == ZX_ROLLOFF_LOG)
		return minDistance /
			(minDistance + maxDistanceOrFactor * (distance - minDistance));

	if (distance >= maxDistanceOrFactor)
		return 0.f;

	float volume = (maxDistanceOrFactor - distance) / (maxDistanceOrFactor - minDistance);
	if (rolloffType == ZX_ROLLOFF_LINEAR)
		return volume;

	if (rolloffType == ZX_ROLLOFF_CUSTOM && soundCurve != nullptr)
		return soundCurve[int(soundCurveSize * (1.f - volume))] / 127.f;

	return (powf(10.f, volume) - 1.f) / 9.f;
}

bool ComputeNeverHeard(bool looping, bool positioned, int rolloffType, float distance, float silentAt, float seconds, float closingSpeed)
{
	if (looping || !positioned || rolloffType == ZX_ROLLOFF_LOG) return false;
	return distance - silentAt > seconds * closingSpeed;
}

ZxLoopPoints ComputeLoopPoints(unsigned int start, unsigned int end,
	bool startAssigned, bool endAssigned, int srate, unsigned int samples)
{
	if (!startAssigned)
		start = ScaleMs(start, srate);
	if (!endAssigned && end != ~0u)
		end = ScaleMs(end, srate);

	if (start > samples)
		start = 0;
	if (end > samples)
		end = samples;

	ZxLoopPoints points;
	points.start = start;
	points.end = end;
	return points;
}

bool ComputeShouldSetLoopPoints(unsigned int start, unsigned int end, bool softLoopPoints)
{
	return (start > 0 || end > 0) && end > start && softLoopPoints;
}

unsigned int ComputeSourcePosition(bool stopped, int sampleOffset)
{
	return stopped || sampleOffset < 0 ? 0u : (unsigned int)sampleOffset;
}

long long ComputeBufferSamples(int size, int bits, int channels)
{
	if (size <= 0 || bits <= 0 || channels <= 0) return 0;
	return (long long)size * 8 / ((long long)bits * channels);
}

long long ComputeRestoredSampleOffset(unsigned int start, long long length, bool looping)
{
	if (length <= 0) return 0;
	if (start < length) return start;
	return looping ? (long long)start % length : -1;
}

int ComputeSourceCount(int numMono, int numStereo, int channels)
{
	const long long reported = (long long)(numMono > 0 ? numMono : 0) + (numStereo > 0 ? numStereo : 0);
	if (reported == 0) return channels;
	return reported < channels ? (int)reported : channels;
}

bool ComputeStreamGrows(bool playing, int buffers, int most)
{
	return playing && buffers < most;
}

long long ComputeStartTimeOffset(float seconds, int frequency, long long length, bool looping)
{
	if (!(seconds > 0.f) || frequency <= 0 || length <= 0) return 0;
	const double samples = (double)seconds * frequency;
	if (samples < (double)length) return (long long)samples;
	return looping ? (long long)std::fmod(samples, (double)length) : -1;
}
