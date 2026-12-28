// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-client/computation/resolution_compute.h"

#include <gtest/gtest.h>

using namespace zx::netclient;

namespace {

const int kSettle = 17;

// [rc4l] One tic as the client runs it: a settled size is sent, and noted as sent.
bool Tick(ResolutionReport &report, int width, int height)
{
	if (!ComputeResolutionSettled(report, width, height, kSettle)) return false;
	ComputeNoteResolutionSent(report, width, height);
	return true;
}

int SendsWhileHeld(ResolutionReport &report, int width, int height, int tics)
{
	int sends = 0;
	for (int i = 0; i < tics; ++i) sends += Tick(report, width, height);
	return sends;
}

} // namespace

TEST(ResolutionReport, ASizeTheServerKnowsIsNotSentAgain)
{
	ResolutionReport report;
	ComputeNoteResolutionSent(report, 1280, 720);
	EXPECT_EQ(0, SendsWhileHeld(report, 1280, 720, 1000));
}

TEST(ResolutionReport, ADraggedWindowSendsNothingUntilItStopsAndThenOnce)
{
	ResolutionReport report;
	ComputeNoteResolutionSent(report, 1280, 720);
	for (int i = 1; i <= 350; ++i)
		EXPECT_FALSE(Tick(report, 1280 - i, 720)) << i;
	EXPECT_EQ(1, SendsWhileHeld(report, 930, 720, 1000));
	EXPECT_EQ(930, report.sentWidth);
}

TEST(ResolutionReport, ANewSizeIsSentOnceItHasHeldLongEnough)
{
	ResolutionReport report;
	ComputeNoteResolutionSent(report, 1280, 720);
	EXPECT_FALSE(Tick(report, 1280, 800));
	EXPECT_EQ(0, SendsWhileHeld(report, 1280, 800, kSettle - 1));
	EXPECT_TRUE(Tick(report, 1280, 800));
	EXPECT_EQ(800, report.sentHeight);
}

TEST(ResolutionReport, ADragBackToTheKnownSizeSendsNothing)
{
	ResolutionReport report;
	ComputeNoteResolutionSent(report, 1280, 720);
	Tick(report, 1000, 720);
	EXPECT_EQ(0, SendsWhileHeld(report, 1280, 720, 1000));
}

TEST(ResolutionReport, APauseInADragStartsTheWaitAgain)
{
	ResolutionReport report;
	ComputeNoteResolutionSent(report, 1280, 720);
	EXPECT_EQ(0, SendsWhileHeld(report, 1000, 720, kSettle));
	EXPECT_EQ(0, SendsWhileHeld(report, 990, 720, kSettle));
	EXPECT_TRUE(Tick(report, 990, 720));
}
