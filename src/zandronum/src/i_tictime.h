//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: i_tictime.h
//
// Description: The monotonic high-resolution time base tics are derived
// from on every platform. Tics come from dividing the
// whole elapsed span of the counter, so rounding error stays below one tic and
// the long-run rate is exactly TICRATE, whatever the timer granularity,
// scheduler load or wall-clock adjustment.
//
//-----------------------------------------------------------------------------

#ifndef __I_TICTIME_H__
#define __I_TICTIME_H__

typedef unsigned long long	tictime_raw_t;

// Fails here, not as MSVC's C2556 in the definitions, if tictime_raw_t narrows.
typedef char tictime_assert_raw_is_64bit[(sizeof(tictime_raw_t) == 8) ? 1 : -1];

// Makes the frequency's static initialization explicit; safe to call again.
void TIC_Init();

// The raw monotonic counter (arbitrary epoch), and its counts per second,
// which are never below TICRATE.
tictime_raw_t TIC_GetRawCounter();
tictime_raw_t TIC_GetRawFrequency();

// [Kaori-Chani] The frequency itself, a plain global because MSVC guards every read of a
// function-local static, and not static because the test clears it for an early reader.
extern tictime_raw_t tictime_rawFrequency;

// floor( raw * mul / frequency ), overflow-safe for any realistic uptime.
// TIC_ScaleRaw(delta, 1000)    -> milliseconds
// TIC_ScaleRaw(delta, TICRATE) -> whole tics
tictime_raw_t TIC_ScaleRaw(tictime_raw_t raw, tictime_raw_t mul);

// ceil( tic * frequency / TICRATE ): the first raw count at which the tic
// counter reads `tic`, so TIC_ScaleRaw( TIC_TicsToRaw( t ), TICRATE ) == t.
tictime_raw_t TIC_TicsToRaw(tictime_raw_t tic);

// [MGOOOOOO] The tic clock: the raw counter run at i_timescale's scale, carried on without a jump
// when the scale changes, which every platform's tics and milliseconds come from (features/time-scale).
tictime_raw_t TIC_GetClockCounter();

// [MGOOOOOO] Sets the tic clock's scale in thousandths of real time, 1000 for real time.
void TIC_SetClockScaleMilli(unsigned int scaleMilli);
unsigned int TIC_GetClockScaleMilli();

// [MGOOOOOO] Waits until the tic clock reaches `deadline`, as TIC_SleepUntilRaw does for the raw counter.
void TIC_SleepUntilClock(tictime_raw_t deadline);

// The two conversions with the frequency as a parameter, for the self-test.
tictime_raw_t TIC_ScaleRawWith(tictime_raw_t raw, tictime_raw_t mul, tictime_raw_t freq);
tictime_raw_t TIC_TicsToRawWith(tictime_raw_t tic, tictime_raw_t freq);

// [Kaori-Chani] Waits until the counter reaches `deadline`, returning at once if it passed;
// the caller recomputes and calls again, so a short wait costs a call, not a tic.
// Defined by i_tictime_wait.cpp, or by i_tictime_web.cpp where a page drives the loop.
void TIC_SleepUntilRaw(tictime_raw_t deadline);

// [Kaori-Chani] Whether this build's wait actually waits, which the browser's does not;
// asked at run time so that nothing needs a browser condition to know.
bool TIC_SleepWaits();

// [Kaori-Chani] Called once, by the first wait that really waits, with the name of the path it
// took, so the wait file itself needs no console and a loop that never waits says nothing.
extern void (*TIC_WaitPathReport)(const char *path);

#endif // __I_TICTIME_H__
