// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/server-hosting/computation/punchbroker_compute.h"

#include <algorithm>

namespace zx
{

namespace
{

void DropLateWaits(std::vector<PunchWait> &waits, int nowMs)
{
	waits.erase(std::remove_if(waits.begin(), waits.end(),
		[nowMs](const PunchWait &wait) { return nowMs - wait.askedMs >= kPunchWaitMs; }), waits.end());
}

void DropPastTallies(std::vector<PunchTally> &tallies, long nowSeconds)
{
	tallies.erase(std::remove_if(tallies.begin(), tallies.end(),
		[nowSeconds](const PunchTally &tally) { return nowSeconds - tally.sinceSeconds >= kPunchWindowSeconds; }), tallies.end());
}

} // namespace

int ComputePunchesGiven(std::vector<PunchTally> &tallies, const std::string &address, long nowSeconds)
{
	DropPastTallies(tallies, nowSeconds);
	for (const PunchTally &tally : tallies)
	{
		if (tally.address == address)
			return tally.given;
	}
	return 0;
}

void ComputePunchGiven(std::vector<PunchTally> &tallies, const std::string &address, long nowSeconds)
{
	DropPastTallies(tallies, nowSeconds);
	for (PunchTally &tally : tallies)
	{
		if (tally.address == address)
		{
			++tally.given;
			return;
		}
	}
	tallies.push_back({ address, nowSeconds, 1 });
}

PunchVerdict DecidePunch(const PunchAsk &ask, int maxRequests)
{
	// Rate first, deliberately. It is the one refusal that exists to protect us rather than to
	// inform the caller, so somebody flooding is turned away before we look anything up for them.
	if ((maxRequests > 0) && (ask.recentRequests >= maxRequests))
		return PunchVerdict::RateLimited;

	// Then the answer almost every request gets. Every Zandronum server ever shipped, and every
	// build of ours older than this, cannot punch: there is nobody to instruct, so say so at once
	// instead of making the client wait out a timeout to learn it.
	if (!ask.serverSupportsPunch)
		return PunchVerdict::NoSupport;

	// We introduce people to servers WE have verified, not to whatever address was asked about. A
	// stranger naming an arbitrary target is the shape of the attack this whole unit is built
	// against, and refusing here is what stops the request going any further.
	if (!ask.serverListed)
		return PunchVerdict::NotListed;

	// Last, because it is the expensive one and the only one that proves anything: the requester has
	// echoed a cookie sent to the address it claims to hold. Without this the observed source could
	// be spoofed and the host would be aimed at a victim who never asked for a packet.
	if (!ask.cookieProven)
		return PunchVerdict::BadCookie;

	return PunchVerdict::Broker;
}

PunchIntent DecidePunchIntent(bool fromList, bool lan, bool registryAnswering)
{
	// Same network, so nothing is crossing a router and there is no hole to make. Asking a machine
	// on the internet to introduce two computers in the same house would be absurd, and slower.
	if (lan)
		return PunchIntent::Skip;

	// A typed or pasted address has no registry entry behind it, so the only possible answer is
	// NotListed. Skipping saves a round trip to be told what we already know.
	if (!fromList)
		return PunchIntent::Skip;

	// Nothing has been heard from the registry lately. The fallback would cover this, but paying a
	// timeout on every single join to rediscover that it is still down is not a cost worth carrying.
	if (!registryAnswering)
		return PunchIntent::Skip;

	return PunchIntent::Ask;
}

bool ComputePunchWait(std::vector<PunchWait> &waits, const PunchWait &ask)
{
	DropLateWaits(waits, ask.askedMs);

	for (PunchWait &wait : waits)
	{
		if ((wait.target == ask.target) && (wait.registry == ask.registry))
		{
			wait.askedMs = ask.askedMs;
			return true;
		}
	}

	if (waits.size() >= static_cast<size_t>(kMaxPunchWaits))
		return false;

	waits.push_back(ask);
	return true;
}

std::vector<std::string> ComputePunchTargets(std::vector<PunchWait> &waits, const std::string &registry, int nowMs)
{
	DropLateWaits(waits, nowMs);

	std::vector<std::string> targets;
	std::vector<PunchWait> others;
	for (const PunchWait &wait : waits)
	{
		if (wait.registry == registry)
			targets.push_back(wait.target);
		else
			others.push_back(wait);
	}

	waits.swap(others);
	return targets;
}

int PunchAttemptDelayMs(int attempt)
{
	// 0, 100, 300, 700, 1500. Doubling, because a punch that works almost always works on the first
	// or second try and the later attempts are there for the slow cases only. Repeating flat would
	// spend the same packets where they are least likely to help.
	if (attempt <= 0)
		return 0;

	if (attempt >= kPunchAttempts)
		attempt = kPunchAttempts - 1;

	int span = 1;
	for (int i = 0; i < attempt; ++i)
		span *= 2;

	return 100 * (span - 1);
}

PunchStep NextPunchStep(int attemptsSent, int msSinceFirst, int msSinceLastSend, bool connected)
{
	// The hole did what it was for. Game traffic keeps the mapping open from here, so anything more
	// is a packet at somebody who is already talking to us.
	if (connected)
		return PunchStep::Done;

	// A clock that runs backwards or a count past the end means the caller lost track of this entry.
	// Ending it is the safe half of that: one punch too few costs a joiner the direct connection they
	// were making anyway, and an entry that cannot expire never stops sending.
	if ((attemptsSent < 0) || (msSinceFirst < 0) || (msSinceLastSend < 0))
		return PunchStep::Done;

	if (msSinceFirst >= kPunchLifetimeMs)
		return PunchStep::Done;

	// The opening burst is scheduled from when the request arrived, not from the last packet, so a
	// tick that runs late cannot stretch the whole schedule out behind it.
	if (attemptsSent < kPunchAttempts)
		return (msSinceFirst >= PunchAttemptDelayMs(attemptsSent)) ? PunchStep::Send : PunchStep::Wait;

	// Burst over, mapping presumed open. Now it only has to not close.
	return (msSinceLastSend >= kPunchKeepaliveMs) ? PunchStep::Send : PunchStep::Wait;
}

} // namespace zx
