// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehThing, ANegativeValueStaysNegativeAndAnUnsignedOneFits)
{
	int64_t v = 0;
	char *end = nullptr;
	// [Doruk-Aksoy] Windows' 32-bit strtoul made "-65536" 4294901760, a fixed-point speed of nearly 65536 units.
	EXPECT_TRUE(ComputeDehNumber("-65536", v, &end));
	EXPECT_EQ(-65536, v);
	EXPECT_TRUE(ComputeDehNumber("4294967295", v, &end));
	EXPECT_EQ(4294967295LL, v);
	EXPECT_TRUE(ComputeDehNumber("-2147483648", v, &end));
}

TEST(DehThing, AValueOutsideEveryIntIsRefusedAndTextLeavesEndAtTheStart)
{
	int64_t v = 0;
	char *end = nullptr;
	EXPECT_FALSE(ComputeDehNumber("4294967296", v, &end));
	EXPECT_FALSE(ComputeDehNumber("-2147483649", v, &end));
	char text[] = "weapons/pistol";
	EXPECT_TRUE(ComputeDehNumber(text, v, &end));
	EXPECT_EQ(0, v);
	EXPECT_EQ(text, end);
}

TEST(DehThing, BloodColorTakesUZDoomsNineColours)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(0));
	EXPECT_EQ(0xffcccccc, ComputeDehBloodColor(1));
	EXPECT_EQ(0xff63af57, ComputeDehBloodColor(2));
	EXPECT_EQ(0xffff8000, ComputeDehBloodColor(8));
}

TEST(DehThing, AHealthBonusCapDoublesDehackedsMaxHealthUnlessCompatDehHealth)
{
	EXPECT_EQ(200, ComputeHealthBonusMax(200, 100, false));
	EXPECT_EQ(300, ComputeHealthBonusMax(-1, 150, false));
	EXPECT_EQ(150, ComputeHealthBonusMax(-1, 150, true));
}

TEST(DehThing, BloodColorOutsideTheTableIsDoomsRed)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(9));
	EXPECT_EQ(0u, ComputeDehBloodColor(-1));
}

// [Doruk-Aksoy] NT2F_FIN.wad's chaingunner calls A_Fall twice in its gib sequence and dropped two chainguns.
TEST(DehThing, OnlyADeHackEdThingDropsOnceADeath)
{
	EXPECT_TRUE(ComputeDropsItems(true, false));
	EXPECT_FALSE(ComputeDropsItems(true, true));
	EXPECT_TRUE(ComputeDropsItems(false, false));
	EXPECT_TRUE(ComputeDropsItems(false, true));
}

// [Doruk-Aksoy] A patched key becomes a DehackedPickup, which the automap skipped as no key.
TEST(DehThing, TheAutomapDrawsAPatchedKeyByWhatItReplaces)
{
	EXPECT_TRUE(ComputeAutomapDrawsKey(true, false, false));
	EXPECT_FALSE(ComputeAutomapDrawsKey(false, false, false));
	EXPECT_TRUE(ComputeAutomapDrawsKey(false, true, true));
	EXPECT_FALSE(ComputeAutomapDrawsKey(false, true, false));
}

TEST(DehThing, AnId24PickupMessageNamesItsLanguageString)
{
	EXPECT_EQ("$ID24_GOTINCINERATOR", ComputeDehPickupMessage("ID24_GOTINCINERATOR"));
	EXPECT_EQ("$GOTPLASMA", ComputeDehPickupMessage("$GOTPLASMA"));
}

// [Doruk-Aksoy] Legacy of Rust re-skins the plasma rifle and BFG, naming the ID24 weapons' pickup messages; the switch showed "Plasma Rifle".
TEST(DehThing, ARePatchedWeaponTakesTheTagOfTheWeaponWhoseMessageItGot)
{
	const std::vector<DehTagDonor> donors = {
		{ "$GOTPLASMA", "$TAG_PLASMARIFLE" },
		{ "$ID24_GOTINCINERATOR", "$TAG_ID24INCINERATOR" },
		{ "$ID24_GOTCALAMITYBLADE", "$TAG_ID24CALAMITYBLADE" },
	};
	EXPECT_EQ("$TAG_ID24INCINERATOR", ComputeDehPickupTag(donors, "$id24_gotincinerator"));
	EXPECT_EQ("$TAG_ID24CALAMITYBLADE", ComputeDehPickupTag(donors, "$ID24_GOTCALAMITYBLADE"));
}

TEST(DehThing, NoTagComesFromNoMatchAnUntaggedMatchOrADisagreement)
{
	const std::vector<DehTagDonor> donors = {
		{ "$GOTSHARED", "$TAG_ONE" },
		{ "$GOTSHARED", "$TAG_TWO" },
		{ "$GOTTWIN", "$TAG_TWIN" },
		{ "$GOTTWIN", "$tag_twin" },
		{ "$GOTBARE", "" },
		{ "$GOTLONGER", "$TAG_LONG" },
	};
	EXPECT_EQ("", ComputeDehPickupTag(donors, "$GOTNOTHING"));
	EXPECT_EQ("", ComputeDehPickupTag(donors, "$GOTBARE"));
	EXPECT_EQ("", ComputeDehPickupTag(donors, "$GOTSHARED"));
	EXPECT_EQ("$TAG_TWIN", ComputeDehPickupTag(donors, "$GOTTWIN"));
	EXPECT_EQ("", ComputeDehPickupTag(donors, "$GOTLONGE"));
	EXPECT_EQ("", ComputeDehPickupTag({}, "$GOTTWIN"));
}

// [Doruk-Aksoy] Legacy of Rust's re-skinned plasma rifle, BFG and cells gave "give all" two Incinerators and two Calamity Blades on two ammo types.
TEST(DehThing, AReSkinnedItemIsTheEngineItemOfItsKindWhoseMessageItGot)
{
	const std::vector<DehStandIn> items = {
		{ "$ID24_GOTINCINERATOR", DEH_ITEM_WEAPON },
		{ "$ID24_GOTCALAMITYBLADE", DEH_ITEM_WEAPON },
		{ "$ID24_GOTFUELCAN", DEH_ITEM_AMMO },
		{ "$ID24_GOTFUELTANK", DEH_ITEM_AMMO },
	};
	EXPECT_EQ(0, ComputeDehStandIn(items, DEH_ITEM_WEAPON, "$id24_gotincinerator"));
	EXPECT_EQ(1, ComputeDehStandIn(items, DEH_ITEM_WEAPON, "$ID24_GOTCALAMITYBLADE"));
	EXPECT_EQ(2, ComputeDehStandIn(items, DEH_ITEM_AMMO, "$ID24_GOTFUELCAN"));
	EXPECT_EQ(3, ComputeDehStandIn(items, DEH_ITEM_AMMO, "$ID24_GOTFUELTANK"));
}

// [Doruk-Aksoy] A weapon is never swapped for ammo, nor anything for an item two classes claim.
TEST(DehThing, NoStandInForAnotherKindNoMatchOrSeveral)
{
	const std::vector<DehStandIn> items = {
		{ "$GOTFUEL", DEH_ITEM_AMMO },
		{ "$GOTTWIN", DEH_ITEM_WEAPON },
		{ "$GOTTWIN", DEH_ITEM_WEAPON },
		{ "$GOTCHARM", DEH_ITEM_OTHER },
	};
	EXPECT_EQ(-1, ComputeDehStandIn(items, DEH_ITEM_WEAPON, "$GOTFUEL"));
	EXPECT_EQ(-1, ComputeDehStandIn(items, DEH_ITEM_WEAPON, "$GOTTWIN"));
	EXPECT_EQ(-1, ComputeDehStandIn(items, DEH_ITEM_WEAPON, "$GOTNOTHING"));
	EXPECT_EQ(3, ComputeDehStandIn(items, DEH_ITEM_OTHER, "$GOTCHARM"));
	EXPECT_EQ(-1, ComputeDehStandIn(items, DEH_ITEM_NONE, "$GOTCHARM"));
	EXPECT_EQ(-1, ComputeDehStandIn({}, DEH_ITEM_AMMO, "$GOTFUEL"));
}

// [Doruk-Aksoy] "FUA Bits" parts its names as "Bits" does, a '-' clearing one and a dot naming its class.
TEST(DehThing, FlagNamesSetClearAndQualify)
{
	const std::vector<DehFlagName> f = ComputeDehFlagNames("CLIENTSIDEONLY+FUA_EFFECT, -SOLID | Inventory.AUTOACTIVATE\r");
	ASSERT_EQ(4u, f.size());
	EXPECT_EQ("CLIENTSIDEONLY", f[0].name);
	EXPECT_TRUE(f[0].set);
	EXPECT_EQ("", f[0].group);
	EXPECT_EQ("FUA_EFFECT", f[1].name);
	EXPECT_EQ("SOLID", f[2].name);
	EXPECT_FALSE(f[2].set);
	EXPECT_EQ("Inventory", f[3].group);
	EXPECT_EQ("AUTOACTIVATE", f[3].name);
	EXPECT_TRUE(f[3].set);
}

// [Doruk-Aksoy] Nothing, lone separators, a lone '-' and a class without a flag name no flag.
TEST(DehThing, FlagNamesSkipWhatNamesNone)
{
	EXPECT_TRUE(ComputeDehFlagNames(NULL).empty());
	EXPECT_TRUE(ComputeDehFlagNames("").empty());
	EXPECT_TRUE(ComputeDehFlagNames(" ,+| ").empty());
	EXPECT_TRUE(ComputeDehFlagNames("- Inventory.").empty());
}
