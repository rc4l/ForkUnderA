// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/timeline_compute.h"

namespace zx { namespace subtic {

uint16_t ComputeTimelineStart(int32_t firstCarry, int32_t entryCarry, uint16_t prevStart)
{
	const int64_t spent = (int64_t)firstCarry - entryCarry;
	const int64_t clamped = spent < prevStart ? prevStart : (spent > 65535 ? 65535 : spent);
	return (uint16_t)clamped;
}

void ComputeTimelinePush(Timeline &t, const void *state, int sprite, int frame, int32_t carry)
{
	if (t.count == 0)
		t.firstCarry = carry;
	const uint16_t start = t.count == 0 ? 0 : ComputeTimelineStart(t.firstCarry, carry, t.entries[t.count - 1].start);
	const int at = t.count < kTimelineCap ? t.count++ : kTimelineCap - 1;
	t.entries[at] = TimelineEntry{ state, sprite, frame, start };
}

int ComputeTimelineEntry(const Timeline &t, int32_t fracRaw)
{
	int shown = -1;
	for (int i = 0; i < t.count; i++)
		if (t.entries[i].start <= fracRaw)
			shown = i;
	return shown == t.count - 1 ? -1 : shown;
}

int ComputeTimelineShown(const Timeline &t, const void *current, bool enabled, int32_t fracRaw)
{
	if (!enabled || t.count < 2 || t.entries[t.count - 1].state != current)
		return -1;
	return ComputeTimelineEntry(t, fracRaw);
}

}} // namespace zx::subtic
