// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where a script mode's system pointer goes: its speed (fua_uicursor_speed) and the pointer FUA_UI_POINTER holds in the window, see ../README.md.

#ifndef ZX_UIPOINTER_COMPUTE_H
#define ZX_UIPOINTER_COMPUTE_H

namespace zx { namespace keyinput {

// [Doruk-Aksoy] A pixel of the window's client area, in the units the platform places its pointer by; outside it when negative or past its size.
struct PointerPoint
{
	int x = 0, y = 0;
	bool operator==(const PointerPoint &other) const { return x == other.x && y == other.y; }
	bool operator!=(const PointerPoint &other) const { return !(*this == other); }
};

// [Doruk-Aksoy] fua_uicursor_speed as it is used: 0.25 to 4, the desktop's own (1) for one that is no number.
double ComputePointerSpeed(double setting);

// [Doruk-Aksoy] How far `moved` pixels go at `speed`, the fraction of a pixel left over kept in `rest` for the next move.
int ComputePointerStep(int moved, double speed, double &rest);

// [Doruk-Aksoy] Whether a point is over a client area this big.
bool ComputePointerInside(PointerPoint at, int width, int height);

// [Doruk-Aksoy] The nearest point of a client area this big.
PointerPoint ComputePointerConfined(PointerPoint at, int width, int height);

// [Doruk-Aksoy] Whether SDL's video driver of this name can put the pointer somewhere, which Wayland and a browser's page cannot.
bool ComputeSdlPlacesPointer(const char *driver);

// [Doruk-Aksoy] The pointer's movement at another speed, measured from where it was last put, so the move that putting it there posts, and moves queued before it, count for nothing.
class PointerTrack
{
public:
	// [Doruk-Aksoy] The next move only says where the pointer is.
	void Restart();
	// [Doruk-Aksoy] The pointer is at `at` now: where it belongs, which Placed must follow.
	PointerPoint Move(PointerPoint at, double speed);
	// [Doruk-Aksoy] Where it ended up, an axis kept from where Move sent it dropping its fraction; whether it moved since the last time.
	bool Placed(PointerPoint at);

private:
	bool known_ = false;
	PointerPoint at_, wanted_;
	double restX_ = 0, restY_ = 0;
};

enum class PointerStep { kNone, kBegin, kEnd };

// [Doruk-Aksoy] When FUA_UI_POINTER takes and gives back the pointer, and where each mode's starts.
class PointerHold
{
public:
	// [Doruk-Aksoy] Whether the pointer is wanted now, for the `session`th mode a script turned on; a new mode begins again even with none between.
	PointerStep Update(bool wanted, int session);
	bool On() const { return on_; }
	// [Doruk-Aksoy] The middle for a new mode, and where the same one left it when a menu or another window came between.
	PointerPoint Start(int width, int height) const;
	// [Doruk-Aksoy] The mode's pointer is here.
	void See(PointerPoint at);

private:
	bool on_ = false;
	bool seen_ = false;
	int session_ = 0;
	PointerPoint at_;
};

}} // namespace zx::keyinput

#endif // ZX_UIPOINTER_COMPUTE_H
