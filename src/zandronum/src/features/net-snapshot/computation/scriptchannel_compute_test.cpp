// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Tests for scriptchannel_compute: changed fields sent by audience, acknowledged or resent after a loss, cut by the budget and given up when too large, and rows let go.
#include <gtest/gtest.h>
#include "scriptchannel_compute.h"

using namespace zx::netsnapshot;

namespace {

const auto Always = [](uint32_t) { return true; };
const ScriptViewer Player0 = { 0, 0 };

struct Channel : ScriptChannel
{
	int a = 0, b = 0;
	// [rc4l] One pass noting an actor of player owner, its fields' defaults "0".
	void Pass(uint32_t key, const void *holder, int owner, std::vector<std::string> values, std::vector<uint8_t> audiences = {})
	{
		BeginPass();
		Note(key, holder, owner, values, std::vector<std::string>(values.size(), "0"), audiences);
		EndPass();
	}
};

std::vector<uint64_t> Masks(const std::vector<ScriptSend> &sends)
{
	std::vector<uint64_t> out;
	for (const auto &s : sends) out.push_back(s.mask);
	return out;
}

} // namespace

TEST(ScriptChannel, AFieldReachesEveryoneOrItsOwnerAndWhoeverWatchesThem)
{
	EXPECT_TRUE(ComputeScriptFieldReaches(SCRIPTAUD_ALL, -1, { 3, 3 }));
	EXPECT_TRUE(ComputeScriptFieldReaches(SCRIPTAUD_OWNER, 2, { 2, 2 }));
	EXPECT_TRUE(ComputeScriptFieldReaches(SCRIPTAUD_OWNER, 2, { 5, 2 }));
	EXPECT_FALSE(ComputeScriptFieldReaches(SCRIPTAUD_OWNER, 2, { 5, 5 }));
	EXPECT_FALSE(ComputeScriptFieldReaches(SCRIPTAUD_OWNER, -1, { -1, -1 }));
}

TEST(ScriptChannel, ANewRowSendsOnlyWhatDiffersFromItsDefaults)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "0", "7", "0" });
	const auto sends = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(1u, sends.size());
	EXPECT_EQ(5u, sends[0].key);
	EXPECT_EQ(0x2u, sends[0].mask);
	EXPECT_EQ(std::string("\x02" "7"), sends[0].payload);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
	EXPECT_EQ(1u, ch.Rows());
}

TEST(ScriptChannel, AChangedFieldGoesAgainAndAnUnchangedOneDoesNot)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1", "7" });
	ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.Pass(5, &ch.a, -1, { "1", "8" });
	EXPECT_EQ(std::vector<uint64_t>{ 0x2 }, Masks(ch.Due(0, Player0, Always, 1000, 2, 200)));
	ch.Pass(5, &ch.a, -1, { "1", "8" });
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
}

TEST(ScriptChannel, ALostEventIsResentAndAnAcknowledgedOneIsNot)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1", "7" });
	const auto first = ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.Lost(0, first[0].token);
	const auto again = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(1u, again.size());
	EXPECT_EQ(0x3u, again[0].mask);
	ch.Acked(0, again[0].token);
	ch.Lost(0, again[0].token);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
}

TEST(ScriptChannel, ALossBehindANewerSendLeavesItAndOneAfterAnAckFallsBackToIt)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1" });
	const auto first = ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.Acked(0, first[0].token);
	ch.Pass(5, &ch.a, -1, { "2" });
	const auto second = ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.Pass(5, &ch.a, -1, { "3" });
	const auto third = ch.Due(0, Player0, Always, 1000, 2, 200);
	// [rc4l] The second's loss is behind the third, which carries the field.
	ch.Lost(0, second[0].token);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
	ch.Lost(0, third[0].token);
	const auto resent = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(1u, resent.size());
	EXPECT_EQ(std::string("\x01" "3"), resent[0].payload);
}

TEST(ScriptChannel, AnOwnerFieldGoesToItsOwnerAndWhoeverWatchesThem)
{
	Channel ch;
	ch.Pass(9, &ch.a, 1, { "4", "5" }, { SCRIPTAUD_ALL, SCRIPTAUD_OWNER });
	EXPECT_EQ(std::vector<uint64_t>{ 0x3 }, Masks(ch.Due(1, { 1, 1 }, Always, 1000, 2, 200)));
	EXPECT_EQ(std::vector<uint64_t>{ 0x3 }, Masks(ch.Due(2, { 2, 1 }, Always, 1000, 2, 200)));
	EXPECT_EQ(std::vector<uint64_t>{ 0x1 }, Masks(ch.Due(3, { 3, 3 }, Always, 1000, 2, 200)));
	// [rc4l] Watching the owner later brings the field it was not sent.
	EXPECT_EQ(std::vector<uint64_t>{ 0x2 }, Masks(ch.Due(3, { 3, 1 }, Always, 1000, 2, 200)));
}

TEST(ScriptChannel, ARowAClientMayNotHoldWaits)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1" });
	EXPECT_TRUE(ch.Due(0, Player0, [](uint32_t) { return false; }, 1000, 2, 200).empty());
	EXPECT_EQ(1u, ch.Due(0, Player0, Always, 1000, 2, 200).size());
}

TEST(ScriptChannel, AnObjectsEventNamesItsIndex)
{
	Channel ch;
	ch.Pass(ScriptChannel::ObjectKey(3), &ch.a, -1, { "1" });
	const auto sends = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(1u, sends.size());
	EXPECT_TRUE(ScriptChannel::IsObject(sends[0].key));
	EXPECT_FALSE(ScriptChannel::IsObject(ScriptChannel::ActorKey(65535)));
	EXPECT_EQ(3u, ScriptChannel::ObjectIndex(sends[0].key));
	EXPECT_EQ(std::string("\x03\x01" "1"), sends[0].payload);
}

TEST(ScriptChannel, TheBudgetCutsAWalkWhichResumesAtTheRowItCut)
{
	Channel ch;
	ch.BeginPass();
	for (uint32_t key = 1; key <= 4; key++) ch.Note(key, &ch.a, -1, { "x" + std::to_string(key) }, { "0" }, {});
	ch.EndPass();
	// [rc4l] Each event is three payload bytes and two of overhead, so ten bytes carry two.
	auto first = ch.Due(0, Player0, Always, 10, 2, 200);
	ASSERT_EQ(2u, first.size());
	EXPECT_EQ(1u, first[0].key);
	EXPECT_EQ(2u, first[1].key);
	auto second = ch.Due(0, Player0, Always, 10, 2, 200);
	ASSERT_EQ(2u, second.size());
	EXPECT_EQ(3u, second[0].key);
	EXPECT_EQ(4u, second[1].key);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 2, 2, 200).empty());
}

TEST(ScriptChannel, ARowLargerThanTheBudgetLeftGoesInParts)
{
	Channel ch;
	ch.Pass(1, &ch.a, -1, { "aaaa", "bbbb", "cccc" });
	// [rc4l] Six bytes of payload room a frame: the mask and one field.
	auto first = ch.Due(0, Player0, Always, 8, 2, 200);
	EXPECT_EQ(std::vector<uint64_t>{ 0x1 }, Masks(first));
	EXPECT_EQ(std::vector<uint64_t>{ 0x2 }, Masks(ch.Due(0, Player0, Always, 8, 2, 200)));
	EXPECT_EQ(std::vector<uint64_t>{ 0x4 }, Masks(ch.Due(0, Player0, Always, 8, 2, 200)));
}

TEST(ScriptChannel, AFieldLargerThanAnyEventIsGivenUp)
{
	Channel ch;
	ch.Pass(1, &ch.a, -1, { std::string(50, 'z'), "ok" });
	const auto sends = ch.Due(0, Player0, Always, 1000, 2, 10);
	EXPECT_EQ(std::vector<uint64_t>{ 0x2 }, Masks(sends));
	EXPECT_EQ(1u, ch.Oversize());
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 10).empty());
}

TEST(ScriptChannel, AnotherObjectUnderAKeyStartsFromItsDefaults)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1", "2" });
	ch.Due(0, Player0, Always, 1000, 2, 200);
	// [rc4l] The new object's default field goes too, as the client was sent another value under the key.
	ch.Pass(5, &ch.b, -1, { "0", "3" });
	EXPECT_EQ(std::vector<uint64_t>{ 0x3 }, Masks(ch.Due(0, Player0, Always, 1000, 2, 200)));
	ch.Pass(5, &ch.b, -1, { "0", "3", "4" });
	EXPECT_EQ(std::vector<uint64_t>{ 0x6 }, Masks(ch.Due(0, Player0, Always, 1000, 2, 200)));
}

TEST(ScriptChannel, ARowNotNotedIsDroppedAndAForgottenOneGoesAgain)
{
	Channel ch;
	ch.Pass(5, &ch.a, -1, { "1" });
	const auto first = ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.BeginPass();
	ch.EndPass();
	EXPECT_EQ(0u, ch.Rows());
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
	ch.Acked(0, first[0].token);
	ch.Pass(5, &ch.a, -1, { "1" });
	EXPECT_EQ(1u, ch.Due(0, Player0, Always, 1000, 2, 200).size());
	ch.ForgetKey(0, 5);
	EXPECT_EQ(1u, ch.Due(0, Player0, Always, 1000, 2, 200).size());
	ch.ForgetClient(0);
	EXPECT_EQ(1u, ch.Due(0, Player0, Always, 1000, 2, 200).size());
	ch.Clear();
	EXPECT_EQ(0u, ch.Rows());
	EXPECT_EQ(0u, ch.Oversize());
}

TEST(ScriptChannel, ForgettingOneKeyKeepsAnotherKeysFlight)
{
	Channel ch;
	ch.BeginPass();
	ch.Note(5, &ch.a, -1, { "1" }, { "0" }, {});
	ch.Note(6, &ch.b, -1, { "2" }, { "0" }, {});
	ch.EndPass();
	const auto sends = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(2u, sends.size());
	const ScriptSend &six = sends[0].key == 6 ? sends[0] : sends[1];
	ch.ForgetKey(0, 5);
	ch.Lost(0, six.token);
	const auto again = ch.Due(0, Player0, Always, 1000, 2, 200);
	ASSERT_EQ(2u, again.size());
	EXPECT_EQ(5u + 6u, again[0].key + again[1].key);
}

TEST(ScriptChannel, AnAckOrLossForNoFlightChangesNothing)
{
	Channel ch;
	ch.Acked(7, 1);
	ch.Lost(7, 1);
	ch.ForgetKey(7, 1);
	ch.Pass(5, &ch.a, -1, { "1" });
	const auto first = ch.Due(0, Player0, Always, 1000, 2, 200);
	ch.Acked(0, 99);
	ch.Lost(0, 99);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
	ch.Acked(0, first[0].token);
	EXPECT_TRUE(ch.Due(0, Player0, Always, 1000, 2, 200).empty());
}

TEST(ScriptWaitList, AnEventLandsOnARetryOrExpiresAfterItsTries)
{
	ScriptWaitList list;
	list.Hold(7, "a", 1);
	list.Hold(8, "b", 2);
	std::vector<std::string> seen;
	EXPECT_EQ(list.Retry([&](uint16_t id, uint8_t type, const std::string &payload) { seen.push_back(std::to_string(id) + payload + std::to_string(type)); return id == 7; }), 1u);
	EXPECT_EQ(seen, std::vector<std::string>({ "7a1", "8b2" }));
	EXPECT_EQ(list.Size(), 1u);
	for (unsigned t = 1; t < ScriptWaitList::MaxTries; t++) EXPECT_EQ(list.Retry([](uint16_t, uint8_t, const std::string &) { return false; }), 0u);
	EXPECT_EQ(list.Size(), 0u);
	EXPECT_EQ(list.Expired(), 1u);
}

TEST(ScriptWaitList, AFullListDropsItsOldestAndClearEmptiesIt)
{
	ScriptWaitList list;
	for (size_t i = 0; i <= ScriptWaitList::MaxHeld; i++) list.Hold(uint16_t(i), "x", 0);
	EXPECT_EQ(list.Size(), ScriptWaitList::MaxHeld);
	EXPECT_EQ(list.Expired(), 1u);
	uint16_t first = 0xFFFF;
	list.Retry([&](uint16_t id, uint8_t, const std::string &) { if (first == 0xFFFF) first = id; return true; });
	EXPECT_EQ(first, 1u);
	list.Hold(1, "y", 0);
	list.Clear();
	EXPECT_EQ(list.Size(), 0u);
}
