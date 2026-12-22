//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: i_tictime.cpp
//
// Description: The tic time base. See i_tictime.h.
//
//-----------------------------------------------------------------------------


#include "i_tictime.h"
#include "doomdef.h"	// TICRATE
#include "features/time-scale/computation/timescale_compute.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

// Replaces a failed or below-TICRATE frequency, which would divide by zero.
#define TICTIME_FALLBACK_FREQUENCY	1000000ull

// [Kaori-Chani] Defined in the shared half so that the desktop wait and the browser one can each
// be the file that reports through it.
void (*TIC_WaitPathReport)(const char *path) = NULL;

static tictime_raw_t tictime_QueryFrequency()
{
#ifdef _WIN32
	LARGE_INTEGER li;
	if (QueryPerformanceFrequency(&li) && ((tictime_raw_t)li.QuadPart >= TICRATE))
		return (tictime_raw_t)li.QuadPart;
	return TICTIME_FALLBACK_FREQUENCY;
#else
	// clock_gettime(CLOCK_MONOTONIC) reports in nanoseconds.
	return 1000000000ull;
#endif
}

// Set during static initialization; TIC_Init covers a reader that runs before it (i_tictime.h).
tictime_raw_t tictime_rawFrequency = tictime_QueryFrequency();

void TIC_Init()
{
	// Covers another unit's static initializer calling in before this one ran.
	if (tictime_rawFrequency == 0)
		tictime_rawFrequency = tictime_QueryFrequency();
}

tictime_raw_t TIC_GetRawCounter()
{
#ifdef _WIN32
	LARGE_INTEGER li;
	QueryPerformanceCounter(&li);
	return (tictime_raw_t)li.QuadPart;
#else
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (tictime_raw_t)ts.tv_sec * 1000000000ull + (tictime_raw_t)ts.tv_nsec;
#endif
}

tictime_raw_t TIC_GetRawFrequency()
{
	if (tictime_rawFrequency == 0)
		TIC_Init();
	return tictime_rawFrequency;
}

// [MGOOOOOO] Real time from the counter's own epoch until i_timescale first changes it.
static zx::timescale::ClockAnchor tictime_clockAnchor = { 0, 0, zx::timescale::kRealTimeMilli };

tictime_raw_t TIC_GetClockCounter()
{
	return zx::timescale::ComputeClockFromRaw(tictime_clockAnchor, TIC_GetRawCounter());
}

void TIC_SetClockScaleMilli(unsigned int scaleMilli)
{
	tictime_clockAnchor = zx::timescale::ComputeRescale(tictime_clockAnchor, TIC_GetRawCounter(), scaleMilli);
}

unsigned int TIC_GetClockScaleMilli()
{
	return tictime_clockAnchor.scaleMilli;
}

void TIC_SleepUntilClock(tictime_raw_t deadline)
{
	TIC_SleepUntilRaw(zx::timescale::ComputeRawFromClock(tictime_clockAnchor, deadline));
}

//*****************************************************************************
//	FREQUENCY-PARAMETERIZED CORES

tictime_raw_t TIC_ScaleRawWith(tictime_raw_t raw, tictime_raw_t mul, tictime_raw_t freq)
{
	// Split division: the remainder is below freq, so r*mul cannot overflow
	// 64 bits at any uptime.
	const tictime_raw_t q = raw / freq;
	const tictime_raw_t r = raw % freq;
	return q * mul + (r * mul) / freq;
}

tictime_raw_t TIC_TicsToRawWith(tictime_raw_t tic, tictime_raw_t freq)
{
	// Ceiling division; the round trip needs freq >= TICRATE (i_tictime.h).
	const tictime_raw_t q = tic / TICRATE;
	const tictime_raw_t r = tic % TICRATE;
	return q * freq + (r * freq + TICRATE - 1) / TICRATE;
}

tictime_raw_t TIC_ScaleRaw(tictime_raw_t raw, tictime_raw_t mul)
{
	return TIC_ScaleRawWith(raw, mul, TIC_GetRawFrequency());
}

tictime_raw_t TIC_TicsToRaw(tictime_raw_t tic)
{
	return TIC_TicsToRawWith(tic, TIC_GetRawFrequency());
}
