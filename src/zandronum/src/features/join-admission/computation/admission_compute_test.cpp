#include "features/join-admission/computation/admission_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::joinadmission;

namespace
{

constexpr int kMaybe = 2 * 35;
constexpr int kGone = 5 * 35;

SlotFacts Taken(bool sameHost, bool proven, int silentTics = 0, int waitedTics = 0)
{
	SlotFacts slot;
	slot.taken = true;
	slot.sameHost = sameHost;
	slot.proven = proven;
	slot.silentTics = silentTics;
	slot.waitedTics = waitedTics;
	return slot;
}

SlotFacts ExtraSlot(bool proven, int waitedTics)
{
	SlotFacts slot = Taken(true, proven, 0, waitedTics);
	slot.extra = true;
	return slot;
}

SlotFacts Own(SlotFacts slot)
{
	slot.own = true;
	return slot;
}

Admission Decide(const std::vector<SlotFacts> &slots, int maxPerAddress)
{
	return ComputeAdmission(slots, maxPerAddress, kMaybe, kGone);
}

}

TEST(ComputeAdmission, BelowTheLimitOrWithoutOneEveryoneComesIn)
{
	EXPECT_EQ(Decide({}, 1), Admission::Normal);
	EXPECT_EQ(Decide({SlotFacts(), Taken(false, true)}, 1), Admission::Normal);
	EXPECT_EQ(Decide({Taken(true, true)}, 2), Admission::Normal);
	EXPECT_EQ(Decide({Taken(true, true), Taken(true, true)}, 0), Admission::Normal);
}

TEST(ComputeAdmission, ARequestsOwnSlotDoesNotCount)
{
	EXPECT_EQ(Decide({Own(Taken(true, true, kGone))}, 1), Admission::Normal);
	EXPECT_EQ(Decide({Own(Taken(true, false)), Taken(true, true)}, 1), Admission::Refuse);
}

TEST(ComputeAdmission, AtTheLimitOnlyASilentProvenConnectionOpensAnExtra)
{
	EXPECT_EQ(Decide({Taken(true, true, kGone)}, 1), Admission::Extra);
	EXPECT_EQ(Decide({Taken(true, true), Taken(true, true, kGone)}, 2), Admission::Extra);
	EXPECT_EQ(Decide({Taken(true, true, kGone - 1)}, 1), Admission::EarlyExtra);
	EXPECT_EQ(Decide({Taken(true, true, kMaybe)}, 1), Admission::EarlyExtra);
	EXPECT_EQ(Decide({Taken(true, true, kMaybe - 1)}, 1), Admission::Refuse);
	EXPECT_EQ(Decide({Taken(true, true, kGone), Taken(true, true, kMaybe)}, 2), Admission::Extra);
	EXPECT_EQ(Decide({Taken(true, false, kGone)}, 1), Admission::Refuse);
	EXPECT_EQ(Decide({Taken(true, true), Taken(false, true, kGone)}, 1), Admission::Refuse);
}

TEST(ComputeAdmission, OneExtraAtATimeAndNoneOpensAnother)
{
	EXPECT_EQ(Decide({Taken(true, true, kGone), ExtraSlot(false, 0)}, 1), Admission::Refuse);
	EXPECT_EQ(Decide({Taken(true, true, kGone), Own(ExtraSlot(false, 0))}, 1), Admission::Extra);
	SlotFacts silentExtra = ExtraSlot(true, 0);
	silentExtra.silentTics = kGone;
	EXPECT_EQ(Decide({silentExtra}, 1), Admission::Refuse);
}

TEST(ComputeWhoYields, TheOldestThatDidNotProveInTime)
{
	EXPECT_EQ(ComputeWhoYields({}, false), -1);
	EXPECT_EQ(ComputeWhoYields({SlotFacts(), Taken(false, true, 0, 9999), Taken(false, false, 0, kProveTics - 1)}, false), -1);
	EXPECT_EQ(ComputeWhoYields({Taken(false, false, 0, kProveTics), Taken(false, false, 0, kProveTics + 5), Taken(false, false, 0, kProveTics + 2)}, false), 1);
}

TEST(ComputeWhoYields, AnExtraGivesWayAtOnceButNotToAnother)
{
	EXPECT_EQ(ComputeWhoYields({Taken(false, false, 0, kProveTics), ExtraSlot(false, 0)}, false), 1);
	EXPECT_EQ(ComputeWhoYields({ExtraSlot(false, 0)}, true), -1);
	EXPECT_EQ(ComputeWhoYields({ExtraSlot(false, 0), Taken(false, false, 0, kProveTics)}, true), 1);
}

TEST(ComputeExtraExpired, OnlyAnExtraThatDidNotProveInTime)
{
	EXPECT_TRUE(ComputeExtraExpired(ExtraSlot(false, kProveTics)));
	EXPECT_FALSE(ComputeExtraExpired(ExtraSlot(false, kProveTics - 1)));
	EXPECT_FALSE(ComputeExtraExpired(ExtraSlot(true, kProveTics)));
	EXPECT_FALSE(ComputeExtraExpired(Taken(true, false, 0, kProveTics)));
	EXPECT_FALSE(ComputeExtraExpired(SlotFacts()));
}

TEST(ComputeOverLimit, CountsNeitherTheExtraNorTheOneItReplaces)
{
	const std::vector<SlotFacts> slots = {Taken(true, true, kGone), ExtraSlot(true, 0), SlotFacts(), Taken(false, true)};
	EXPECT_FALSE(ComputeOverLimit(slots, 1, 0, 1));
	EXPECT_TRUE(ComputeOverLimit(slots, 1, -1, 1));
	EXPECT_FALSE(ComputeOverLimit(slots, 1, -1, 2));
	EXPECT_FALSE(ComputeOverLimit(slots, 1, -1, 0));
}
