// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net/computation/fetchgate_compute.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>

using zx::net::FetchGate;

TEST(FetchGate, ClosingWithNoFetchRunningReturnsAtOnce)
{
	FetchGate gate;
	EXPECT_TRUE(gate.Enter());
	gate.Leave();
	int sleeps = 0;
	EXPECT_TRUE(gate.Close(1000, [&](int) { sleeps++; }));
	EXPECT_EQ(sleeps, 0);
	EXPECT_TRUE(gate.Closed());
}

// [Doruk-Aksoy] The Linux update check's worker was still in a TLS handshake when exit cleaned OpenSSL up, and crashed in RAND_status.
TEST(FetchGate, ClosingWaitsForTheRunningFetchAndRefusesNewOnes)
{
	FetchGate gate;
	EXPECT_TRUE(gate.Enter());
	EXPECT_FALSE(gate.Closed());
	int sleeps = 0;
	EXPECT_TRUE(gate.Close(1000, [&](int ms) { EXPECT_EQ(ms, FetchGate::kPollMs); if (++sleeps == 3) gate.Leave(); }));
	EXPECT_EQ(sleeps, 3);
	EXPECT_FALSE(gate.Enter());
	// [Doruk-Aksoy] A refused fetch leaves nothing counted, so a second close has nothing to wait for.
	EXPECT_TRUE(gate.Close(1000, [&](int) { sleeps++; }));
	EXPECT_EQ(sleeps, 3);
}

TEST(FetchGate, ClosingGivesUpOnAFetchThatOutlastsTheTimeout)
{
	FetchGate gate;
	EXPECT_TRUE(gate.Enter());
	int sleeps = 0;
	EXPECT_FALSE(gate.Close(5 * FetchGate::kPollMs, [&](int) { sleeps++; }));
	EXPECT_EQ(sleeps, 5);
}

// [Doruk-Aksoy] A worker that stops once it sees the gate closed, as curl's transfer-info callback does.
TEST(FetchGate, AWorkerThreadThatSeesTheCloseEndsBeforeCloseReturns)
{
	FetchGate gate;
	ASSERT_TRUE(gate.Enter());
	std::atomic<bool> left{ false };
	std::thread worker([&] {
		while (!gate.Closed()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
		left = true;
		gate.Leave();
	});
	EXPECT_TRUE(gate.Close(5000, [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }));
	EXPECT_TRUE(left);
	worker.join();
}
