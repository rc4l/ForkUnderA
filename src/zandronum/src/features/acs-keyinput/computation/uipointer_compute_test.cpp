// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for uipointer_compute: a script mode's pointer at another speed, and when FUA_UI_POINTER holds it.
#include <gtest/gtest.h>

#include <limits>

#include "features/acs-keyinput/computation/uipointer_compute.h"

using namespace zx::keyinput;

namespace {

PointerPoint At(int x, int y)
{
	PointerPoint p;
	p.x = x;
	p.y = y;
	return p;
}

// [Doruk-Aksoy] A desktop's pointer, which a mouse moves and the track places, as the platforms do it.
struct Desktop
{
	PointerTrack track;
	PointerPoint at = At(100, 100);

	// [Doruk-Aksoy] A move message is read: whatever it says, the pointer is asked where it is now.
	bool Read(double speed)
	{
		at = track.Move(at, speed);
		return track.Placed(at);
	}
	bool Mouse(int dx, int dy, double speed)
	{
		at.x += dx;
		at.y += dy;
		return Read(speed);
	}
};

TEST(UiPointer, TheSettingIsUsedBetweenAQuarterAndFour)
{
	EXPECT_EQ(ComputePointerSpeed(1.0), 1.0);
	EXPECT_EQ(ComputePointerSpeed(2.5), 2.5);
	EXPECT_EQ(ComputePointerSpeed(0.0), 0.25);
	EXPECT_EQ(ComputePointerSpeed(-3.0), 0.25);
	EXPECT_EQ(ComputePointerSpeed(100.0), 4.0);
	EXPECT_EQ(ComputePointerSpeed(std::numeric_limits<double>::quiet_NaN()), 1.0);
}

TEST(UiPointer, MovesGoAsManyTimesAsFar)
{
	const struct { double speed; int x, y; } rows[] = { { 0.5, 20, -10 }, { 1.0, 40, -20 }, { 1.25, 50, -25 }, { 4.0, 160, -80 } };
	for (const auto &row : rows)
	{
		Desktop d;
		d.Read(row.speed);
		EXPECT_TRUE(d.Mouse(40, -20, row.speed));
		EXPECT_EQ(d.at.x, 100 + row.x) << row.speed;
		EXPECT_EQ(d.at.y, 100 + row.y) << row.speed;
	}
}

TEST(UiPointer, FractionsAddUpOverOnePixelMoves)
{
	for (const double speed : { 0.25, 0.5, 1.25, 1.75 })
	{
		Desktop d;
		d.Read(speed);
		for (int i = 0; i < 100; i++)
			d.Mouse(1, -1, speed);
		EXPECT_EQ(d.at.x, 100 + static_cast<int>(100 * speed)) << speed;
		EXPECT_EQ(d.at.y, 100 - static_cast<int>(100 * speed)) << speed;
		// [Doruk-Aksoy] As far back returns it to where it was, nothing drifting.
		for (int i = 0; i < 100; i++)
			d.Mouse(-1, 1, speed);
		EXPECT_EQ(d.at, At(100, 100)) << speed;
	}
}

TEST(UiPointer, TheEchoOfAPlacingIsNoMove)
{
	Desktop d;
	d.Read(2.0);
	EXPECT_TRUE(d.Mouse(10, 0, 2.0));
	EXPECT_EQ(d.at, At(120, 100));
	EXPECT_FALSE(d.Read(2.0));
	EXPECT_FALSE(d.Read(2.0));
	EXPECT_EQ(d.at, At(120, 100));
}

TEST(UiPointer, TwoMovesQueuedCountOnce)
{
	// [Doruk-Aksoy] Both happened before either message was read, so the first reading takes the whole way and the second nothing.
	Desktop d;
	d.Read(2.0);
	d.at.x += 10;
	d.at.x += 5;
	EXPECT_TRUE(d.Read(2.0));
	EXPECT_EQ(d.at, At(130, 100));
	EXPECT_FALSE(d.Read(2.0));
	EXPECT_EQ(d.at, At(130, 100));
}

TEST(UiPointer, AFreshStartOnlyNotesThePlace)
{
	Desktop d;
	d.Read(4.0);
	d.Mouse(1, 1, 4.0);
	d.track.Restart();
	EXPECT_TRUE(d.Mouse(500, 300, 4.0));
	EXPECT_EQ(d.at, At(604, 404));
	d.Mouse(1, 0, 4.0);
	EXPECT_EQ(d.at, At(608, 404));
}

TEST(UiPointer, AFreshStartDropsTheFraction)
{
	Desktop d;
	d.Read(0.5);
	d.Mouse(1, 1, 0.5);
	d.track.Restart();
	d.Read(0.5);
	d.Mouse(1, 1, 0.5);
	EXPECT_EQ(d.at, At(100, 100));
}

TEST(UiPointer, AnEdgeStopsThePointerWithoutSavingUp)
{
	PointerTrack track;
	track.Move(At(5, 5), 2.5);
	track.Placed(At(5, 5));
	// [Doruk-Aksoy] Sent to (7.5, 7.5), stopped at 6 across and at 6 down: neither half is kept.
	EXPECT_EQ(track.Move(At(6, 6), 2.5), At(7, 7));
	track.Placed(At(6, 6));
	EXPECT_EQ(track.Move(At(7, 7), 2.5), At(8, 8));
	track.Placed(At(8, 8));
	// [Doruk-Aksoy] The half kept from the last move makes this one 3.
	EXPECT_EQ(track.Move(At(9, 9), 2.5), At(11, 11));
}

TEST(UiPointer, InsideAndConfined)
{
	EXPECT_TRUE(ComputePointerInside(At(0, 0), 640, 480));
	EXPECT_TRUE(ComputePointerInside(At(639, 479), 640, 480));
	EXPECT_FALSE(ComputePointerInside(At(-1, 0), 640, 480));
	EXPECT_FALSE(ComputePointerInside(At(0, -1), 640, 480));
	EXPECT_FALSE(ComputePointerInside(At(640, 0), 640, 480));
	EXPECT_FALSE(ComputePointerInside(At(0, 480), 640, 480));
	EXPECT_EQ(ComputePointerConfined(At(-5, 900), 640, 480), At(0, 479));
	EXPECT_EQ(ComputePointerConfined(At(700, 20), 640, 480), At(639, 20));
	EXPECT_EQ(ComputePointerConfined(At(10, 10), 0, 0), At(0, 0));
}

TEST(UiPointer, SdlDriversThatPlaceThePointer)
{
	EXPECT_TRUE(ComputeSdlPlacesPointer("x11"));
	EXPECT_FALSE(ComputeSdlPlacesPointer("wayland"));
	EXPECT_FALSE(ComputeSdlPlacesPointer("emscripten"));
	EXPECT_FALSE(ComputeSdlPlacesPointer(nullptr));
}

TEST(UiPointer, AModeBeginsInTheMiddleAndEndsOnce)
{
	PointerHold hold;
	EXPECT_EQ(hold.Update(false, 0), PointerStep::kNone);
	EXPECT_FALSE(hold.On());
	EXPECT_EQ(hold.Update(true, 1), PointerStep::kBegin);
	EXPECT_TRUE(hold.On());
	EXPECT_EQ(hold.Start(640, 480), At(320, 240));
	hold.See(At(320, 240));
	EXPECT_EQ(hold.Update(true, 1), PointerStep::kNone);
	EXPECT_EQ(hold.Update(false, 1), PointerStep::kEnd);
	EXPECT_FALSE(hold.On());
	EXPECT_EQ(hold.Update(false, 1), PointerStep::kNone);
}

TEST(UiPointer, TheSameModeComesBackWhereItWasLeft)
{
	PointerHold hold;
	hold.Update(true, 1);
	hold.See(At(600, 30));
	hold.Update(false, 1);
	EXPECT_EQ(hold.Update(true, 1), PointerStep::kBegin);
	EXPECT_EQ(hold.Start(640, 480), At(600, 30));
	// [Doruk-Aksoy] In a window made smaller meanwhile, as near as it can be.
	EXPECT_EQ(hold.Start(320, 240), At(319, 30));
}

TEST(UiPointer, ANewModeStartsInTheMiddleAgain)
{
	PointerHold hold;
	hold.Update(true, 1);
	hold.See(At(600, 30));
	// [Doruk-Aksoy] Turned off and on between two looks, so the pointer was never given back.
	EXPECT_EQ(hold.Update(true, 2), PointerStep::kBegin);
	EXPECT_EQ(hold.Start(640, 480), At(320, 240));
	hold.See(At(5, 5));
	hold.Update(false, 2);
	hold.Update(true, 3);
	EXPECT_EQ(hold.Start(640, 480), At(320, 240));
}

} // namespace
