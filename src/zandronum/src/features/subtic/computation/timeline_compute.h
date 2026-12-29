// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Frames between tics: the frames a weapon layer entered in one tic and when in that tic each starts showing.

#ifndef ZX_SUBTIC_TIMELINE_COMPUTE_H
#define ZX_SUBTIC_TIMELINE_COMPUTE_H

#include <cstdint>

namespace zx { namespace subtic {

enum { kTimelineCap = 8 };

// [Doruk-Aksoy] One frame a layer entered this tic: its state, the sprite and frame it showed, and where in the tic it starts, in 1/65536 tic.
struct TimelineEntry
{
	const void *state;
	int sprite;
	int frame;
	uint16_t start;
};

// [Doruk-Aksoy] A layer's frames this tic, in the order entered, and the carry the first was entered with.
struct Timeline
{
	TimelineEntry entries[kTimelineCap];
	uint8_t count;
	int32_t firstCarry;
};

// [Doruk-Aksoy] Where a frame entered with entryCarry starts: after the time the frames passed before it in this tic took, never before prevStart.
uint16_t ComputeTimelineStart(int32_t firstCarry, int32_t entryCarry, uint16_t prevStart);

// [Doruk-Aksoy] Adds a frame entered with carry; once full, the newest takes the last place, so the frame the layer rests on is always last.
void ComputeTimelinePush(Timeline &t, const void *state, int sprite, int frame, int32_t carry);

// [Doruk-Aksoy] The entry shown at fracRaw of the tic (0 to 65536): the last that has started, or -1 when that is the last one, which the layer shows anyway.
int ComputeTimelineEntry(const Timeline &t, int32_t fracRaw);

// [Doruk-Aksoy] The entry a layer resting in current shows at fracRaw, or -1 for the layer as it is: off, fewer than two frames, or a timeline some other change left behind.
int ComputeTimelineShown(const Timeline &t, const void *current, bool enabled, int32_t fracRaw);

}} // namespace zx::subtic

#endif
