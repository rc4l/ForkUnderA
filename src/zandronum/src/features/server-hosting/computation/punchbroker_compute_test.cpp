// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/server-hosting/computation/punchbroker_compute.h"

using namespace zx;

namespace
{

const int kMax = 5;

// Everything in order: a listed server that can punch, and a requester that proved its address.
PunchAsk Good()
{
	return PunchAsk( true, true, true, 0 );
}

} // namespace

// ---------------------------------------------------------------- brokering

TEST(PunchBroker, BrokersWhenEverythingChecksOut)
{
	EXPECT_EQ(PunchVerdict::Broker, DecidePunch(Good(), kMax));
}

TEST(PunchBroker, RefusesAServerThatCannotPunch)
{
	// The answer almost every request gets, and the reason the existing ecosystem keeps working.
	PunchAsk ask = Good();
	ask.serverSupportsPunch = false;
	EXPECT_EQ(PunchVerdict::NoSupport, DecidePunch(ask, kMax));
}

TEST(PunchBroker, RefusesAServerWeHaveNotVerified)
{
	// The shape of the attack: a stranger naming an address and asking us to dial it.
	PunchAsk ask = Good();
	ask.serverListed = false;
	EXPECT_EQ(PunchVerdict::NotListed, DecidePunch(ask, kMax));
}

TEST(PunchBroker, RefusesARequesterThatNeverEchoedTheCookie)
{
	// Without this the observed source could be forged and the host aimed at somebody who never
	// asked for a packet.
	PunchAsk ask = Good();
	ask.cookieProven = false;
	EXPECT_EQ(PunchVerdict::BadCookie, DecidePunch(ask, kMax));
}

TEST(PunchBroker, RefusesOnceTheRateIsExceeded)
{
	PunchAsk ask = Good();
	ask.recentRequests = kMax;
	EXPECT_EQ(PunchVerdict::RateLimited, DecidePunch(ask, kMax));
}

TEST(PunchBroker, TheLastRequestInsideTheWindowStillPasses)
{
	PunchAsk ask = Good();
	ask.recentRequests = kMax - 1;
	EXPECT_EQ(PunchVerdict::Broker, DecidePunch(ask, kMax));
}

TEST(PunchBroker, AZeroLimitMeansNoLimit)
{
	// So the cap can be turned off without the check inverting into "refuse everything".
	PunchAsk ask = Good();
	ask.recentRequests = 100000;
	EXPECT_EQ(PunchVerdict::Broker, DecidePunch(ask, 0));
}

// ---------------------------------------------------------------- the order of refusals

TEST(PunchBroker, RateIsCheckedBeforeAnythingIsLookedUp)
{
	// It protects us rather than informing the caller, so a flood is turned away before we do work
	// on its behalf.
	const PunchAsk ask( false, false, false, kMax );
	EXPECT_EQ(PunchVerdict::RateLimited, DecidePunch(ask, kMax));
}

TEST(PunchBroker, SupportIsAnsweredBeforeListing)
{
	// The commonest refusal comes first among the informative ones, so the answer that covers the
	// whole existing ecosystem is the cheapest to reach.
	const PunchAsk ask( false, false, false, 0 );
	EXPECT_EQ(PunchVerdict::NoSupport, DecidePunch(ask, kMax));
}

TEST(PunchBroker, ListingIsAnsweredBeforeTheCookie)
{
	const PunchAsk ask( false, true, false, 0 );
	EXPECT_EQ(PunchVerdict::NotListed, DecidePunch(ask, kMax));
}

TEST(PunchBroker, NoRefusalIsEverMistakenForConsent)
{
	// The property that matters more than any particular ordering: nothing but a fully good ask may
	// ever come back as Broker, because Broker is what causes a packet to be sent at somebody.
	for (int i = 0; i < 16; ++i)
	{
		const bool listed = (( i & 1 ) != 0 );
		const bool supports = (( i & 2 ) != 0 );
		const bool proven = (( i & 4 ) != 0 );
		const int recent = (( i & 8 ) != 0 ) ? kMax : 0;

		const PunchVerdict v = DecidePunch(PunchAsk( listed, supports, proven, recent ), kMax);
		const bool allGood = listed && supports && proven && ( recent < kMax );

		EXPECT_EQ(allGood, ( v == PunchVerdict::Broker )) << "case " << i;
	}
}

TEST(PunchBroker, AnAskWithNothingFilledInIsRefused)
{
	// The default means "we know nothing about this", and knowing nothing must never broker. A caller
	// that forgets to fill the ask in gets a refusal rather than a packet at whoever asked.
	EXPECT_EQ(PunchVerdict::NoSupport, DecidePunch(PunchAsk(), 5));
}

// ---------------------------------------------------------------- asking at all

TEST(PunchBroker, AsksForAListedServerWhileTheRegistryAnswers)
{
	EXPECT_EQ(PunchIntent::Ask, DecidePunchIntent( true, false, true ));
}

TEST(PunchBroker, SkipsOnTheLan)
{
	// Nothing crosses a router, so there is no hole to make.
	EXPECT_EQ(PunchIntent::Skip, DecidePunchIntent( true, true, true ));
}

TEST(PunchBroker, SkipsAPastedAddress)
{
	// No registry entry behind it, so the only possible answer is NotListed. Do not pay a round trip
	// to be told what we already know.
	EXPECT_EQ(PunchIntent::Skip, DecidePunchIntent( false, false, true ));
}

TEST(PunchBroker, SkipsWhileTheRegistryIsSilent)
{
	// The fallback would cover it, but paying a timeout on every join to rediscover that the
	// registry is still down is not a cost worth carrying.
	EXPECT_EQ(PunchIntent::Skip, DecidePunchIntent( true, false, false ));
}

TEST(PunchBroker, LanWinsOverEverything)
{
	EXPECT_EQ(PunchIntent::Skip, DecidePunchIntent( true, true, false ));
	EXPECT_EQ(PunchIntent::Skip, DecidePunchIntent( false, true, true ));
}

// ---------------------------------------------------------------- retrying

TEST(PunchBroker, TheFirstAttemptIsImmediate)
{
	EXPECT_EQ(0, PunchAttemptDelayMs(0));
}

TEST(PunchBroker, AttemptsBackOff)
{
	EXPECT_EQ(100, PunchAttemptDelayMs(1));
	EXPECT_EQ(300, PunchAttemptDelayMs(2));
	EXPECT_EQ(700, PunchAttemptDelayMs(3));
	EXPECT_EQ(1500, PunchAttemptDelayMs(4));
}

TEST(PunchBroker, EveryDelayIsLongerThanTheOneBefore)
{
	// One packet is not enough: the two sides act on separate messages and do not start together, so
	// the first punch can leave before the other end is listening. What matters is that the attempts
	// spread out rather than bunching.
	for (int i = 1; i < kPunchAttempts; ++i)
		EXPECT_GT(PunchAttemptDelayMs(i), PunchAttemptDelayMs(i - 1)) << "attempt " << i;
}

TEST(PunchBroker, OutOfRangeAttemptsAreClamped)
{
	EXPECT_EQ(0, PunchAttemptDelayMs(-1));
	EXPECT_EQ(PunchAttemptDelayMs(kPunchAttempts - 1), PunchAttemptDelayMs(kPunchAttempts));
	EXPECT_EQ(PunchAttemptDelayMs(kPunchAttempts - 1), PunchAttemptDelayMs(9999));
}

TEST(PunchBroker, EveryAttemptLandsInsideAJoinsPatience)
{
	// The whole sequence has to finish well inside the time somebody will wait for a server to
	// respond, or the fallback fires first and the punches were wasted.
	EXPECT_LT(PunchAttemptDelayMs(kPunchAttempts - 1), 3000);
}

TEST(PunchBroker, TheKeepaliveSitsInsideTheShortestMappingsSeenInTheWild)
{
	// NAT mappings commonly expire at 30 seconds and sometimes sooner, so refreshing must happen
	// comfortably inside that rather than near it.
	EXPECT_LT(kPunchKeepaliveMs, 30000);
	EXPECT_GT(kPunchKeepaliveMs, 0);
}

// ---------------------------------------------------------------- the life of a punch

TEST(PunchBroker, TheFirstPunchGoesOutImmediately)
{
	// Nothing to wait for. The joiner is already trying.
	EXPECT_EQ(PunchStep::Send, NextPunchStep(0, 0, 0, false));
}

TEST(PunchBroker, TheBurstFollowsTheBackoffSchedule)
{
	// Each attempt waits for its own delay measured from the request, and not a tick sooner.
	for (int sent = 1; sent < kPunchAttempts; ++sent)
	{
		const int due = PunchAttemptDelayMs(sent);
		EXPECT_EQ(PunchStep::Wait, NextPunchStep(sent, due - 1, due - 1, false)) << sent;
		EXPECT_EQ(PunchStep::Send, NextPunchStep(sent, due, due, false)) << sent;
	}
}

TEST(PunchBroker, TheBurstIsScheduledFromTheRequestNotTheLastPacket)
{
	// A tick that runs late must not push the rest of the schedule out behind it. With four sent and
	// the fourth delay already passed, the next one is due however recently the last packet left.
	const int due = PunchAttemptDelayMs(kPunchAttempts - 1);
	EXPECT_EQ(PunchStep::Send, NextPunchStep(kPunchAttempts - 1, due + 500, 0, false));
}

TEST(PunchBroker, OnceTheBurstIsSpentItFallsBackToTheKeepalive)
{
	// The mapping is presumed open now, so the only job left is stopping it closing.
	EXPECT_EQ(PunchStep::Wait, NextPunchStep(kPunchAttempts, 5000, kPunchKeepaliveMs - 1, false));
	EXPECT_EQ(PunchStep::Send, NextPunchStep(kPunchAttempts, 5000, kPunchKeepaliveMs, false));
}

TEST(PunchBroker, TheKeepaliveRepeatsRatherThanFiringOnce)
{
	// It is the elapsed time since the LAST packet, so it comes round again every interval for as
	// long as the entry lives. A one-shot here would let the hole close on a slow joiner.
	EXPECT_EQ(PunchStep::Send, NextPunchStep(kPunchAttempts + 3, 40000, kPunchKeepaliveMs, false));
}

TEST(PunchBroker, ConnectingEndsItEvenWhenAPacketIsDue)
{
	// Checked before anything else. Once they are talking to us, game traffic holds the mapping and
	// another punch is a packet at somebody who is already here.
	EXPECT_EQ(PunchStep::Done, NextPunchStep(0, 0, 0, true));
	EXPECT_EQ(PunchStep::Done, NextPunchStep(kPunchAttempts, 5000, kPunchKeepaliveMs, true));
}

TEST(PunchBroker, AJoinerWhoNeverArrivesIsEventuallyDroppedRatherThanPunchedForever)
{
	EXPECT_EQ(PunchStep::Done, NextPunchStep(kPunchAttempts, kPunchLifetimeMs, 0, false));
	EXPECT_EQ(PunchStep::Done, NextPunchStep(kPunchAttempts, kPunchLifetimeMs + 60000, 0, false));
}

TEST(PunchBroker, TheLifetimeOutlastsTheBurstAndHoldsForSeveralKeepalives)
{
	// Too short and it expires mid-join; unbounded and it is a leak with a timer on it.
	EXPECT_GT(kPunchLifetimeMs, PunchAttemptDelayMs(kPunchAttempts - 1));
	EXPECT_GT(kPunchLifetimeMs, 2 * kPunchKeepaliveMs);
}

TEST(PunchBroker, ALostCookieCostsNoOtherServerItsPunch)
{
	std::vector<PunchWait> waits;
	EXPECT_TRUE(ComputePunchWait(waits, { "lost", "registry", 0 }));
	EXPECT_TRUE(ComputePunchWait(waits, { "wanted", "registry", 1000 }));
	EXPECT_EQ((std::vector<std::string>{ "lost", "wanted" }), ComputePunchTargets(waits, "registry", 1100));
	EXPECT_TRUE(ComputePunchTargets(waits, "registry", 1200).empty());

	EXPECT_TRUE(ComputePunchWait(waits, { "lost", "registry", 2000 }));
	EXPECT_TRUE(ComputePunchWait(waits, { "wanted", "registry", 2000 + kPunchWaitMs }));
	EXPECT_EQ((std::vector<std::string>{ "wanted" }), ComputePunchTargets(waits, "registry", 2000 + kPunchWaitMs));
}

TEST(PunchBroker, ACookieServesOnlyTheServersOfItsOwnRegistry)
{
	std::vector<PunchWait> waits;
	EXPECT_TRUE(ComputePunchWait(waits, { "here", "one", 0 }));
	EXPECT_TRUE(ComputePunchWait(waits, { "there", "two", 0 }));
	// [MGOOOOOO] A server listed by both is asked for at each.
	EXPECT_TRUE(ComputePunchWait(waits, { "here", "two", 0 }));
	EXPECT_EQ((std::vector<std::string>{ "there", "here" }), ComputePunchTargets(waits, "two", 10));
	EXPECT_EQ((std::vector<std::string>{ "here" }), ComputePunchTargets(waits, "one", 10));
	EXPECT_TRUE(waits.empty());
}

TEST(PunchBroker, AFullListRefusesOnlyUntilItsAsksAreTooOld)
{
	std::vector<PunchWait> waits;
	for (int i = 0; i < kMaxPunchWaits; ++i)
		EXPECT_TRUE(ComputePunchWait(waits, { std::to_string(i), "registry", 0 }));
	EXPECT_FALSE(ComputePunchWait(waits, { "one more", "registry", 10 }));

	// [MGOOOOOO] An ask made again waits once, from the later time on.
	EXPECT_TRUE(ComputePunchWait(waits, { "3", "registry", 20 }));
	EXPECT_EQ(static_cast<size_t>(kMaxPunchWaits), waits.size());

	EXPECT_TRUE(ComputePunchWait(waits, { "one more", "registry", kPunchWaitMs }));
	EXPECT_EQ((std::vector<std::string>{ "3", "one more" }), ComputePunchTargets(waits, "registry", kPunchWaitMs));
}

TEST(PunchBroker, ANonsenseEntryIsEndedRatherThanGuessedAt)
{
	// A backwards clock or a count past the end means the caller lost track. Ending is the safe half:
	// one punch too few costs a joiner nothing they were not already doing, and an entry that cannot
	// expire never stops sending.
	EXPECT_EQ(PunchStep::Done, NextPunchStep(-1, 0, 0, false));
	EXPECT_EQ(PunchStep::Done, NextPunchStep(0, -1, 0, false));
	EXPECT_EQ(PunchStep::Done, NextPunchStep(0, 0, -1, false));
}

// [MGOOOOOO] The registry counted the cookies an address held, at most four, against a limit of five, so no number of asks was ever too many.
TEST(PunchTally, AnAddressIsTurnedAwayOnceItHadItsWindowsShare)
{
	std::vector<PunchTally> tallies;
	int given = 0;
	for (int i = 0; i < kMaxPunchesPerWindow + 20; ++i)
	{
		const PunchAsk ask(true, true, true, ComputePunchesGiven(tallies, "203.0.113.7", 100));
		if (DecidePunch(ask, kMaxPunchesPerWindow) != PunchVerdict::Broker)
			continue;
		++given;
		ComputePunchGiven(tallies, "203.0.113.7", 100);
	}
	EXPECT_EQ(kMaxPunchesPerWindow, given);
	EXPECT_EQ(static_cast<size_t>(1), tallies.size());
}

TEST(PunchTally, AWindowEndsAndTheNextStartsAtNone)
{
	std::vector<PunchTally> tallies;
	ComputePunchGiven(tallies, "203.0.113.7", 100);
	ComputePunchGiven(tallies, "203.0.113.7", 100 + kPunchWindowSeconds - 1);
	EXPECT_EQ(2, ComputePunchesGiven(tallies, "203.0.113.7", 100 + kPunchWindowSeconds - 1));
	EXPECT_EQ(0, ComputePunchesGiven(tallies, "203.0.113.7", 100 + kPunchWindowSeconds));
	EXPECT_TRUE(tallies.empty());
}

TEST(PunchTally, OneAddressesShareIsNoOtherOnes)
{
	std::vector<PunchTally> tallies;
	ComputePunchGiven(tallies, "203.0.113.7", 100);
	ComputePunchGiven(tallies, "203.0.113.8", 100);
	ComputePunchGiven(tallies, "203.0.113.8", 101);
	EXPECT_EQ(1, ComputePunchesGiven(tallies, "203.0.113.7", 101));
	EXPECT_EQ(2, ComputePunchesGiven(tallies, "203.0.113.8", 101));
	EXPECT_EQ(0, ComputePunchesGiven(tallies, "203.0.113.9", 101));
}

// [MGOOOOOO] The browser's kMaxPunchesPerSweep, by four players behind one router who refresh twice.
TEST(PunchTally, AHouseholdRefreshingStaysUnderTheShare)
{
	EXPECT_LT(4 * 2 * 4, kMaxPunchesPerWindow);
}
