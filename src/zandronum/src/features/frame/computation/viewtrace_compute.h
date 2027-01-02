// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Whether the view the player sees turns every frame or only when a game tic runs, judged from the angle each frame was drawn with.

#ifndef ZX_VIEWTRACE_COMPUTE_H
#define ZX_VIEWTRACE_COMPUTE_H

#include <string>
#include <vector>

#include "features/framephase/computation/framephase_compute.h"   // [rc4l] kPhaseCount

namespace zx { namespace frame {

// [rc4l] The mouse input that came in between two frames, from the window's raw messages to the view.
struct MouseTally
{
	int messages;    // [rc4l] raw mouse messages the window received
	int ignored;     // [rc4l] of them, ones dropped because the mouse was not grabbed or use_mouse was off
	int dx, dy;      // [rc4l] the raw movement of the messages taken, in mouse counts
	int toView;      // [rc4l] mouse events that turned the view
	int keptFromView;   // [rc4l] mouse events the console, a menu or a pause kept from the view
};

// [rc4l] A raw mouse message of `dx`, `dy` counts, `taken` when the engine used it.
void ComputeMouseTallyRaw(MouseTally &t, int dx, int dy, bool taken);

// [rc4l] A mouse event posted to the game, `toView` when it turned the view.
void ComputeMouseTallyEvent(MouseTally &t, bool toView);

// [rc4l] The tally so far, which starts again from nothing.
MouseTally ComputeMouseTallyTake(MouseTally &t);

// [rc4l] One frame's main view: when it was set up, the angle it was drawn with, the mouse turn not yet in a tic, and the tic it belongs to.
struct ViewTraceSample
{
	long long us;
	long long presentAt;   // [rc4l] when the frame before this one began presenting, on the same clock as `us`, 0 for not at all
	long long frameUs;     // [rc4l] the frame before this one's length, boundary to boundary
	float phases[zx::framephase::kPhaseCount];   // [rc4l] the frame before this one's microseconds per phase (features/framephase)
	unsigned angle;        // [rc4l] viewangle, BAM
	unsigned localAngle;   // [rc4l] LocalViewAngle, BAM
	int gametic;
	MouseTally mouse;      // [rc4l] the mouse input since the sample before
	bool grabbed;          // [rc4l] the window held the mouse
	bool active;           // [rc4l] the game was the active app
	bool paused;           // [rc4l] the game was paused
	bool menu;             // [rc4l] a menu was up
	bool console;          // [rc4l] the console was down or coming down
	float x, y;            // [rc4l] the view's position in map units
	float z;               // [rc4l] the view's height in map units, which stairs move
	float frac;            // [rc4l] the fraction of a tic the view was blended to
	int clock;             // [rc4l] the clock tic the frame was drawn in
	unsigned ticNext;      // [rc4l] when the tic the blend is anchored to ends, in the clock's milliseconds
};

struct ViewTraceSummary
{
	int frames;
	double spanMs;
	int ticFrames;           // [rc4l] frames a new tic had run before
	int turnedFrames;        // [rc4l] frames drawn at a different angle from the one before
	int mouseOnlyFrames;     // [rc4l] frames whose pending mouse turn moved within a tic while the drawn angle did not
	double turnDeg;          // [rc4l] all the turning, in degrees
	double ticTurnDeg;       // [rc4l] of it, the turning on tic frames
	double maxStepDeg;       // [rc4l] the largest turn between two frames
	double maxStillMs;       // [rc4l] the longest gap between two turning frames
	int longGaps;            // [rc4l] gaps of kLongGapMs or more between two turning frames
	double stepAfterGapDeg;  // [rc4l] the mean turn of the frame that ends such a gap, which is large when input arrived late in one lump
	double meanStepDeg;      // [rc4l] the mean turn of a turning frame
};

// [rc4l] A gap between turning frames this long is a stall a player can see, at any frame rate.
const double kLongGapMs = 20.0;

// [rc4l] The summary of `n` frames in order; a view that turns between tics spreads its turning over every frame, one that turns only at tics puts it all on the tic frames.
ViewTraceSummary ComputeViewTraceSummary(const ViewTraceSample *s, int n);

// [rc4l] Frames whose view moved back against the way the frame before moved it by more than `minMove` map units, a rubber band while the player keeps moving.
int ComputeViewBackSteps(const ViewTraceSample *s, int n, float minMove);

// [rc4l] Frames whose view jumped further than the trace's own steady speed carries it in that frame by more than half a tic of travel, a view that held still and then lurched to catch up.
int ComputeViewLurches(const ViewTraceSample *s, int n);

// [rc4l] The turn from angle `from` to `to` in degrees, the short way round.
double ComputeTurnDegrees(unsigned from, unsigned to);

// [rc4l] The header of the CSV fua_viewtrace writes, which fuactl trace reads by column name; its length, cut to fit `size`.
int ComputeViewTraceCsvHeader(char *out, int size);

// [rc4l] Frame `i`'s CSV row, `i` from 1 of `n` samples: sample i+1 carries frame i's length, phases and present start, recorded at the boundary that closed it; the row's length, cut to fit `size`.
int ComputeViewTraceCsvRow(char *out, int size, const ViewTraceSample *s, int n, int i);

// [Doruk-Aksoy] Where an actor the trace follows was drawn in a frame, in map units; not `here` for one that was not in the copy.
struct WatchedPlace
{
	double x = 0, y = 0, z = 0;
	bool here = false;
};

// [Doruk-Aksoy] The place drawn a fraction `frac` of the way between a record's two ends.
WatchedPlace ComputeWatchedPlace(const double (&from)[3], const double (&to)[3], double frac);

// [Doruk-Aksoy] A followed name read: an actor's class, and with ".light" after it the light such an actor carries.
struct WatchedName
{
	std::string type;
	bool light = false;
};
WatchedName ComputeWatchedName(const std::string &name);

// [Doruk-Aksoy] The columns the followed actors add to the header and to one frame's row, the view's facing in degrees before them; nothing when none are followed.
std::string ComputeWatchedHeader(int actors);
std::string ComputeWatchedCells(unsigned angle, const std::vector<WatchedPlace> &places);

}} // namespace zx::frame

#endif // ZX_VIEWTRACE_COMPUTE_H
