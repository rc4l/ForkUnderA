// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] When a menu is drawn at the full frame rate, and how a list glides to where it was scrolled.
#ifndef ZX_MENUMOTION_COMPUTE_H
#define ZX_MENUMOTION_COMPUTE_H

namespace zx
{

// [rc4l] How long after the last input a menu still counts as in use, in milliseconds.
const unsigned kMenuInUseMs = 500;

bool ComputeMenuInUse(unsigned now, unsigned lastInput);

// [rc4l] Where a list is drawn on its way to where it is scrolled, in pixels.
struct Glide
{
	double shown;
	int target;
	unsigned last;
	bool started;

	Glide() : shown(0), target(0), last(0), started(false) {}
};

// [rc4l] The offset to draw at `now`, closing on `target` fast and then slower from no more than `reach` away; the first call starts on it. A list the pointer is `pressed` on waits, so the row under it stays there, unless it is sent somewhere new.
int StepGlide(Glide &glide, int target, unsigned now, int reach, bool pressed = false);

// [rc4l] Rows from `first` up to the one before `end`.
struct RowSpan
{
	int first, end;
};

// [rc4l] The rows that show of `total` when the list, `visible` of them high with row `first` at its top, is drawn `shift` pixels further down.
RowSpan ComputeShiftedRows(int first, int visible, int total, int shift, double rowPixels);

} // namespace zx

#endif // ZX_MENUMOTION_COMPUTE_H
