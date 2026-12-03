// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-session/computation/reliablekeepalive_compute.h"

#include <gtest/gtest.h>

using zx::net::ComputeReliableKeepalive;
using zx::net::ReliableWatch;

// [Doruk-Aksoy] A quiet client gets one keepalive a second, the first a second after its last reliable packet.
TEST(ReliableKeepalive, AQuietClientGetsOneASecond)
{
	ReliableWatch w;
	EXPECT_FALSE(ComputeReliableKeepalive(w, 5, 100, 35));
	EXPECT_FALSE(ComputeReliableKeepalive(w, 5, 134, 35));
	EXPECT_TRUE(ComputeReliableKeepalive(w, 5, 135, 35));
	EXPECT_FALSE(ComputeReliableKeepalive(w, 5, 136, 35));
	EXPECT_TRUE(ComputeReliableKeepalive(w, 5, 170, 35));
}

// [Doruk-Aksoy] Reliable traffic, a keepalive's own included, puts the next one off a second from it.
TEST(ReliableKeepalive, ReliableTrafficPutsItOff)
{
	ReliableWatch w;
	ComputeReliableKeepalive(w, 5, 100, 35);
	EXPECT_FALSE(ComputeReliableKeepalive(w, 6, 130, 35));
	EXPECT_FALSE(ComputeReliableKeepalive(w, 6, 164, 35));
	EXPECT_TRUE(ComputeReliableKeepalive(w, 6, 165, 35));
	EXPECT_FALSE(ComputeReliableKeepalive(w, 7, 166, 35));
	EXPECT_EQ(7, w.sequence);
	EXPECT_EQ(166, w.sinceTic);
}

// [Doruk-Aksoy] The first read only notes the sequence, so a client is never owed one before the server has watched it a second.
TEST(ReliableKeepalive, TheFirstReadOnlyNotes)
{
	ReliableWatch w;
	EXPECT_FALSE(ComputeReliableKeepalive(w, 0, 5000, 35));
	EXPECT_EQ(0, w.sequence);
	EXPECT_EQ(5000, w.sinceTic);
}
