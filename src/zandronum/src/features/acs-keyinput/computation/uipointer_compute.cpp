// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-keyinput/computation/uipointer_compute.h"

#include <algorithm>
#include <cstring>

namespace zx { namespace keyinput {

double ComputePointerSpeed(double setting)
{
	if (setting != setting)
		return 1.0;
	return std::min(4.0, std::max(0.25, setting));
}

int ComputePointerStep(int moved, double speed, double &rest)
{
	const double exact = moved * speed + rest;
	const int step = static_cast<int>(exact);
	rest = exact - step;
	return step;
}

bool ComputePointerInside(PointerPoint at, int width, int height)
{
	return at.x >= 0 && at.y >= 0 && at.x < width && at.y < height;
}

PointerPoint ComputePointerConfined(PointerPoint at, int width, int height)
{
	PointerPoint to;
	to.x = std::max(0, std::min(at.x, width - 1));
	to.y = std::max(0, std::min(at.y, height - 1));
	return to;
}

bool ComputeSdlPlacesPointer(const char *driver)
{
	return driver != nullptr && std::strcmp(driver, "wayland") != 0 && std::strcmp(driver, "emscripten") != 0;
}

void PointerTrack::Restart()
{
	known_ = false;
	restX_ = restY_ = 0;
}

PointerPoint PointerTrack::Move(PointerPoint at, double speed)
{
	wanted_ = at;
	if (known_)
	{
		wanted_.x = at_.x + ComputePointerStep(at.x - at_.x, speed, restX_);
		wanted_.y = at_.y + ComputePointerStep(at.y - at_.y, speed, restY_);
	}
	return wanted_;
}

bool PointerTrack::Placed(PointerPoint at)
{
	if (at.x != wanted_.x)
		restX_ = 0;
	if (at.y != wanted_.y)
		restY_ = 0;
	const bool moved = !known_ || at != at_;
	known_ = true;
	at_ = at;
	return moved;
}

PointerStep PointerHold::Update(bool wanted, int session)
{
	if (!wanted)
	{
		const bool ended = on_;
		on_ = false;
		return ended ? PointerStep::kEnd : PointerStep::kNone;
	}
	if (session != session_)
		seen_ = false;
	const bool begins = !on_ || session != session_;
	on_ = true;
	session_ = session;
	return begins ? PointerStep::kBegin : PointerStep::kNone;
}

PointerPoint PointerHold::Start(int width, int height) const
{
	PointerPoint middle;
	middle.x = width / 2;
	middle.y = height / 2;
	return ComputePointerConfined(seen_ ? at_ : middle, width, height);
}

void PointerHold::See(PointerPoint at)
{
	seen_ = true;
	at_ = at;
}

}} // namespace zx::keyinput
