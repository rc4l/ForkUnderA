// [Doruk-Aksoy] Tests for lightlists_compute: lists kept and read again only where a light joined or left stay those a walk of every subsector reads.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "features/gamecopy/computation/lightlists_compute.h"

using namespace zx::gamecopy;

typedef std::vector<std::vector<int>> Lists;

// [Doruk-Aksoy] Lights joining a list's head and leaving it over many tics, each touched subsector noted once: some tics end with a scan, some fills trust it, and the kept lists match the live ones after every fill.
TEST(LightLists, KeptListsFollowTheLiveOnesThroughEveryFill)
{
	unsigned seed = 11;
	auto next = [&seed](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) & 0x7fff) % n; };
	const int n = 90;
	Lists live(n), kept(n);
	std::vector<int> noted;
	StagedLists staged;
	const auto lightsOf = [&live](int s, std::vector<int> &out) { out.insert(out.end(), live[s].begin(), live[s].end()); };
	const auto change = [&](int times) {
		for (int i = 0; i < times; i++)
		{
			const int s = next(n);
			if (!live[s].empty() && next(2) == 0) live[s].erase(live[s].begin() + next((int)live[s].size()));
			else live[s].insert(live[s].begin(), next(40));
			if (std::find(noted.begin(), noted.end(), s) == noted.end()) noted.push_back(s);
		}
	};
	for (int fill = 0; fill < 200; fill++)
	{
		// [Doruk-Aksoy] Up to three tics before one fill, as when a frame is long, each scanned.
		const int tics = next(4);
		for (int t = 0; t < tics; t++)
		{
			change(next(12));
			ComputeStageLists(noted, 0, staged, lightsOf);
		}
		const bool trusted = next(2) == 0;
		// [Doruk-Aksoy] A fill that does not trust the scan reads what changed since it too, wherever that is.
		if (!trusted) change(next(6));
		ComputeStageLists(noted, trusted ? staged.end.size() : 0, staged, lightsOf);
		ComputeTakeStaged(noted, staged, kept);
		noted.clear();
		ASSERT_EQ(live, kept) << "fill " << fill;
		ASSERT_TRUE(staged.end.empty() && staged.items.empty());
	}
}

// [Doruk-Aksoy] A trusted fill keeps the runs the tic's end read and reads only the subsectors noted since.
TEST(LightLists, ATrustedFillReadsOnlyWhatWasNotedSinceTheScan)
{
	std::vector<int> read, noted = { 4, 1 };
	StagedLists staged;
	const auto lightsOf = [&read](int s, std::vector<int> &out) { read.push_back(s); out.push_back(10 * s); };
	ComputeStageLists(noted, 0, staged, lightsOf);
	EXPECT_EQ(std::vector<int>({ 4, 1 }), read);
	noted.push_back(2);
	read.clear();
	ComputeStageLists(noted, staged.end.size(), staged, lightsOf);
	EXPECT_EQ(std::vector<int>({ 2 }), read);
	read.clear();
	ComputeStageLists(noted, 1, staged, lightsOf);
	EXPECT_EQ(std::vector<int>({ 1, 2 }), read);
	Lists lists(5);
	ComputeTakeStaged(noted, staged, lists);
	EXPECT_EQ((Lists{ {}, { 10 }, { 20 }, {}, { 40 } }), lists);
}

// [Doruk-Aksoy] A subsector outside the lists changes none, and the runs after it still land in their own.
TEST(LightLists, ASubsectorOutsideTheListsIsIgnored)
{
	StagedLists staged;
	const std::vector<int> noted = { -1, 7, 1 };
	ComputeStageLists(noted, 0, staged, [](int s, std::vector<int> &out) { out.push_back(s); out.push_back(s); });
	Lists lists(2);
	ComputeTakeStaged(noted, staged, lists);
	EXPECT_EQ((Lists{ {}, { 1, 1 } }), lists);
}

// [Doruk-Aksoy] Each slot names the record that holds it now, one a gone light left names none, and a record with no slot is left out.
TEST(LightLists, SlotsNameTheRecordsThatHoldThem)
{
	std::vector<int> places;
	const std::vector<int> before = { 3, 0, -1, 5 }, after = { 5, 3 };
	ComputePlacesOfSlots((int)before.size(), [&before](int i) { return before[i]; }, places);
	EXPECT_EQ(std::vector<int>({ 1, -1, -1, 0, -1, 3 }), places);
	ComputePlacesOfSlots((int)after.size(), [&after](int i) { return after[i]; }, places);
	EXPECT_EQ(std::vector<int>({ -1, -1, -1, 1, -1, 0 }), places);
	ComputePlacesOfSlots(0, [](int) { return 0; }, places);
	EXPECT_EQ(std::vector<int>(6, -1), places);
}
