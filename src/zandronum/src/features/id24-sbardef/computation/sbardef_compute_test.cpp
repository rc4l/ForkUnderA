// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-sbardef/computation/sbardef_compute.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace zx::sbardef;

namespace {

// [Doruk-Aksoy] A lump around the given data members.
std::string Lump(const std::string &data, const std::string &head = "\"type\": \"statusbar\", \"version\": \"1.0.0\"")
{
	return "{" + head + ", \"metadata\": null, \"data\": {" + data + "}}";
}

const char *kFonts = "\"numberfonts\": [{\"name\": \"BigRed\", \"type\": 0, \"stem\": \"STT\"}]";

// [Doruk-Aksoy] A lump of one font and one 32-high bar holding the given children.
std::string Bar(const std::string &children)
{
	return Lump(std::string(kFonts) + ", \"statusbars\": [{\"height\": 32, \"fullscreenrender\": false, \"fillflat\": null, \"children\": [" + children + "]}]");
}

// [Doruk-Aksoy] An element of type with the common fields and the given extra ones.
std::string El(const std::string &type, const std::string &extra = "", const std::string &common = "\"x\": 1, \"y\": 2, \"alignment\": 0")
{
	return "{\"" + type + "\": {" + common + (extra.empty() ? "" : ", " + extra) + "}}";
}

// [Doruk-Aksoy] The error a lump gives, or "ok".
std::string ErrorOf(const std::string &text)
{
	SbarDef def;
	std::string error;
	return ComputeSbarDefRead(text, def, error) ? "ok" : error;
}

SbarDef Read(const std::string &text)
{
	SbarDef def;
	std::string error;
	EXPECT_TRUE(ComputeSbarDefRead(text, def, error)) << error;
	return def;
}

} // namespace

TEST(SbarDefRead, LegacyOfRustsClassicBarReads)
{
	const SbarDef def = Read(Bar(
		El("graphic", "\"patch\": \"STBAR\", \"tranmap\": null, \"translation\": null, \"conditions\": null, \"children\": null", "\"x\": 160, \"y\": 0, \"alignment\": 1") + ", " +
		El("facebackground", "\"conditions\": [{\"condition\": 15, \"param\": 0}]", "\"x\": 143, \"y\": 1, \"alignment\": 0") + ", " +
		El("face") + ", " +
		El("number", "\"font\": \"BigRed\", \"type\": 4, \"param\": 0, \"maxlength\": 3", "\"x\": 44, \"y\": 3, \"alignment\": 2") + ", " +
		El("percent", "\"font\": \"BigRed\", \"type\": 0, \"param\": 0, \"maxlength\": 3") + ", " +
		El("canvas", "\"children\": [" + El("animation", "\"frames\": [{\"lump\": \"A\", \"duration\": 0.5}, {\"lump\": \"B\", \"duration\": 1}]") + "]")));
	ASSERT_EQ(def.fonts.size(), 1u);
	EXPECT_EQ(def.fonts[0].name, "BigRed");
	EXPECT_EQ(def.fonts[0].stem, "STT");
	ASSERT_EQ(def.bars.size(), 1u);
	EXPECT_EQ(def.bars[0].height, 32);
	EXPECT_FALSE(def.bars[0].fullscreen);
	EXPECT_EQ(def.bars[0].fillFlat, "");
	const std::vector<Elem> &c = def.bars[0].children;
	ASSERT_EQ(c.size(), 6u);
	EXPECT_EQ(c[0].type, ElemType::Graphic);
	EXPECT_EQ(c[0].patch, "STBAR");
	EXPECT_EQ(c[0].x, 160);
	EXPECT_EQ(c[0].alignment, kAlignHMiddle);
	EXPECT_EQ(c[1].type, ElemType::FaceBackground);
	ASSERT_EQ(c[1].conditions.size(), 1u);
	EXPECT_EQ(c[1].conditions[0].type, 15);
	EXPECT_EQ(c[2].type, ElemType::Face);
	EXPECT_EQ(c[3].type, ElemType::Number);
	EXPECT_EQ(c[3].font, 0);
	EXPECT_EQ(c[3].numberType, 4);
	EXPECT_EQ(c[3].maxLength, 3);
	EXPECT_EQ(c[4].type, ElemType::Percent);
	EXPECT_EQ(c[5].type, ElemType::Canvas);
	ASSERT_EQ(c[5].children.size(), 1u);
	const Elem &anim = c[5].children[0];
	EXPECT_EQ(anim.type, ElemType::Animation);
	ASSERT_EQ(anim.frames.size(), 2u);
	EXPECT_EQ(anim.frames[0].lump, "A");
	EXPECT_EQ(anim.frames[0].tics, 17);
	EXPECT_EQ(anim.frames[1].tics, 35);
	EXPECT_EQ(anim.frame, 0);
	EXPECT_EQ(anim.ticsLeft, 17);
}

TEST(SbarDefRead, AFullscreenBarWithNoChildrenAndItsFillFlatRead)
{
	const SbarDef def = Read(Lump(std::string(kFonts) + ", \"statusbars\": [{\"height\": 0, \"fullscreenrender\": true, \"fillflat\": \"FLOOR7_2\", \"children\": null}]"));
	ASSERT_EQ(def.bars.size(), 1u);
	EXPECT_TRUE(def.bars[0].fullscreen);
	EXPECT_EQ(def.bars[0].fillFlat, "FLOOR7_2");
	EXPECT_TRUE(def.bars[0].children.empty());
}

TEST(SbarDefRead, OnlyTheFirstElementTypeCounts)
{
	const SbarDef def = Read(Bar("{\"canvas\": null, \"graphic\": {\"x\": 0, \"y\": 0, \"alignment\": 0, \"patch\": \"P\"}, \"face\": {\"x\": 0, \"y\": 0, \"alignment\": 0}}"));
	ASSERT_EQ(def.bars[0].children.size(), 1u);
	EXPECT_EQ(def.bars[0].children[0].type, ElemType::Graphic);
}

TEST(SbarDefRead, WoofsOwnElementTypesAreLeftOut)
{
	const SbarDef def = Read(Bar("{\"component\": {\"x\": 0}}, " + El("face")));
	ASSERT_EQ(def.bars[0].children.size(), 1u);
	EXPECT_EQ(def.bars[0].children[0].type, ElemType::Face);
}

TEST(SbarDefRead, ATranmapOrTranslationIsNoted)
{
	const SbarDef def = Read(Bar(El("face", "\"tranmap\": \"TRANMAP\"") + ", " + El("face", "\"translation\": \"CRGOLD\"")));
	EXPECT_TRUE(def.bars[0].children[0].tranmap);
	EXPECT_FALSE(def.bars[0].children[0].translation);
	EXPECT_FALSE(def.bars[0].children[1].tranmap);
	EXPECT_TRUE(def.bars[0].children[1].translation);
}

TEST(SbarDefRead, AConditionWithoutParamTakesZero)
{
	const SbarDef def = Read(Bar(El("face", "\"conditions\": [{\"condition\": 18}]")));
	EXPECT_EQ(def.bars[0].children[0].conditions[0].param, 0);
}

TEST(SbarDefRead, TheSpecsErrorConditionsRefuseTheLump)
{
	EXPECT_EQ(ErrorOf(Bar(El("face", "\"conditions\": []"))), "SBARDEF: conditions is an empty array or no array");
	EXPECT_EQ(ErrorOf(Bar(El("face", "\"conditions\": 5"))), "SBARDEF: conditions is an empty array or no array");
	EXPECT_EQ(ErrorOf(Bar(El("face", "\"children\": []"))), "SBARDEF: children is an empty array or no array");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": [{\"height\": 0, \"fullscreenrender\": true, \"children\": []}]")), "SBARDEF: children is an empty array or no array");
	EXPECT_EQ(ErrorOf(Bar(El("animation", "\"frames\": []"))), "SBARDEF: an animation's frames are not an array of at least one frame");
	EXPECT_EQ(ErrorOf(Bar(El("animation", "\"frames\": {}"))), "SBARDEF: an animation's frames are not an array of at least one frame");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [], \"statusbars\": [{}]")), "SBARDEF: numberfonts or statusbars is null or empty");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": null")), "SBARDEF: numberfonts or statusbars is null or empty");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": []")), "SBARDEF: numberfonts or statusbars is null or empty");
	EXPECT_EQ(ErrorOf(Lump("\"statusbars\": [{}]")), "SBARDEF: numberfonts or statusbars is null or empty");
}

TEST(SbarDefRead, AMissingFieldRefusesTheLump)
{
	EXPECT_EQ(ErrorOf(Bar(El("face", "", "\"x\": 1, \"y\": 2"))), "SBARDEF: an element lacks its x, y or alignment");
	EXPECT_EQ(ErrorOf(Bar(El("face", "\"conditions\": [{\"param\": 1}]"))), "SBARDEF: a condition has no condition number");
	EXPECT_EQ(ErrorOf(Bar(El("graphic"))), "SBARDEF: a graphic has no patch");
	EXPECT_EQ(ErrorOf(Bar(El("animation", "\"frames\": [{\"lump\": \"A\"}]"))), "SBARDEF: an animation frame lacks its lump or duration");
	EXPECT_EQ(ErrorOf(Bar(El("animation", "\"frames\": [{\"duration\": 1}]"))), "SBARDEF: an animation frame lacks its lump or duration");
	EXPECT_EQ(ErrorOf(Bar(El("number", "\"font\": \"Nope\", \"type\": 0, \"param\": 0, \"maxlength\": 3"))), "SBARDEF: a number's font \"Nope\" is no number font");
	EXPECT_EQ(ErrorOf(Bar(El("percent", "\"font\": \"BigRed\", \"type\": 0, \"maxlength\": 3"))), "SBARDEF: a number lacks its type, param or maxlength");
	EXPECT_EQ(ErrorOf(Bar(El("number", "\"font\": \"BigRed\", \"param\": 0, \"maxlength\": 3"))), "SBARDEF: a number lacks its type, param or maxlength");
	EXPECT_EQ(ErrorOf(Bar(El("number", "\"font\": \"BigRed\", \"type\": 0, \"param\": 0"))), "SBARDEF: a number lacks its type, param or maxlength");
	EXPECT_EQ(ErrorOf(Bar(El("canvas", "\"children\": [" + El("graphic") + "]"))), "SBARDEF: a graphic has no patch");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [{\"name\": \"A\", \"type\": 3, \"stem\": \"STT\"}], \"statusbars\": [{}]")), "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [{\"name\": \"A\", \"type\": -1, \"stem\": \"STT\"}], \"statusbars\": [{}]")), "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [{\"name\": \"A\", \"stem\": \"STT\"}], \"statusbars\": [{}]")), "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [{\"type\": 0, \"stem\": \"STT\"}], \"statusbars\": [{}]")), "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2");
	EXPECT_EQ(ErrorOf(Lump("\"numberfonts\": [{\"name\": \"A\", \"type\": 0}], \"statusbars\": [{}]")), "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": [{\"fullscreenrender\": true}]")), "SBARDEF: a status bar lacks its height or fullscreenrender");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": [{\"height\": 0}]")), "SBARDEF: a status bar lacks its height or fullscreenrender");
	EXPECT_EQ(ErrorOf(Lump(std::string(kFonts) + ", \"statusbars\": [{\"height\": 0, \"fullscreenrender\": 1}]")), "SBARDEF: a status bar lacks its height or fullscreenrender");
}

TEST(SbarDefRead, ALumpOfAnotherTypeOrVersionOrNoJsonIsRefused)
{
	const std::string broken = ErrorOf(Bar(El("face")).substr(0, 10));
	EXPECT_EQ(broken.compare(0, 9, "SBARDEF: "), 0);
	EXPECT_NE(broken, "ok");
	EXPECT_EQ(ErrorOf(Lump(kFonts, "\"type\": \"skydefs\", \"version\": \"1.0.0\"")), "SBARDEF: not a statusbar lump of version 1");
	EXPECT_EQ(ErrorOf(Lump(kFonts, "\"type\": \"statusbar\", \"version\": \"2.0.0\"")), "SBARDEF: not a statusbar lump of version 1");
}

TEST(SbarDefRead, ARefusedLumpLeavesNothingBehind)
{
	SbarDef def;
	std::string error;
	ASSERT_TRUE(ComputeSbarDefRead(Bar(El("face")), def, error));
	EXPECT_FALSE(ComputeSbarDefRead(Bar(El("face") + ", " + El("graphic")), def, error));
	EXPECT_TRUE(def.fonts.empty());
	EXPECT_TRUE(def.bars.empty());
}

TEST(SbarDefFrames, AFrameShowsForItsSecondsInTicsAndAtLeastOne)
{
	EXPECT_EQ(ComputeFrameTics(0.5, 35), 17);
	EXPECT_EQ(ComputeFrameTics(2, 35), 70);
	EXPECT_EQ(ComputeFrameTics(0, 35), 1);
	EXPECT_EQ(ComputeFrameTics(-3, 35), 1);
	EXPECT_EQ(ComputeFrameTics(1e12, 35), 1000000000);
}

TEST(SbarDefFrames, AnAnimationStepsThroughItsFramesAndWraps)
{
	SbarDef def = Read(Bar(El("graphic", "\"patch\": \"P\", \"children\": [" +
		El("animation", "\"frames\": [{\"lump\": \"A\", \"duration\": 0.06}, {\"lump\": \"B\", \"duration\": 0}]") + "]")));
	std::vector<Elem> &bar = def.bars[0].children;
	const Elem &anim = bar[0].children[0];
	std::vector<int> seen;
	for (int i = 0; i < 6; ++i)
	{
		seen.push_back(anim.frame);
		ComputeSbarTick(bar);
	}
	EXPECT_EQ(seen, std::vector<int>({ 0, 0, 1, 0, 0, 1 }));
}

TEST(SbarDefWins, ALaterSbarinfoOrAnotherGameKeepsItsOwnBar)
{
	EXPECT_TRUE(ComputeSbarDefWins(true, true, 40, -1));
	EXPECT_TRUE(ComputeSbarDefWins(true, true, 40, 12));
	EXPECT_FALSE(ComputeSbarDefWins(true, true, 40, 41));
	EXPECT_FALSE(ComputeSbarDefWins(false, true, -1, -1));
	EXPECT_FALSE(ComputeSbarDefWins(true, false, 40, -1));
}

TEST(SbarDefIndex, EachHudStateShowsItsBarOrTheLast)
{
	EXPECT_EQ(ComputeSbarIndex(0, 3), 0);
	EXPECT_EQ(ComputeSbarIndex(1, 3), 1);
	EXPECT_EQ(ComputeSbarIndex(2, 3), 2);
	EXPECT_EQ(ComputeSbarIndex(2, 2), 1);
	EXPECT_EQ(ComputeSbarIndex(1, 1), 0);
	EXPECT_EQ(ComputeSbarIndex(0, 0), 0);
}

namespace {

// [Doruk-Aksoy] A Doom player holding the fist, pistol and shotgun with the pistol up, a blue card, green armor and berserk.
Facts DoomFacts()
{
	Facts f;
	f.weaponOwned = { true, true, true, false };
	f.weaponAmmoType = { -1, 0, 1, 0 };
	f.selectedWeapon = 1;
	f.selectedHasAmmoType = true;
	f.selectedAmmoType = 0;
	f.selectedAmmo = 50;
	f.ammo = { 50, 8, 0, 0 };
	f.maxAmmo = { 200, 50, 300, 50 };
	f.slotOwned[1] = f.slotOwned[2] = f.slotOwned[3] = true;
	f.selectedSlot = 2;
	f.items[kItemBlueCard] = f.items[kItemGreenArmor] = f.items[kItemBerserk] = true;
	f.featureLevel = 7;
	f.sessionType = 1;
	f.gameMode = 2;
	f.hudMode = 0;
	f.health = 87;
	f.armor = 100;
	f.frags = -2;
	return f;
}

bool Holds(int type, int param)
{
	return ComputeSbarConditions({ { type, param } }, DoomFacts());
}

} // namespace

TEST(SbarDefConditions, WeaponsAreAskedByTheirDehackedNumbers)
{
	EXPECT_TRUE(Holds(0, 2));
	EXPECT_FALSE(Holds(0, 3));
	EXPECT_FALSE(Holds(0, 9));
	EXPECT_FALSE(Holds(0, -1));
	EXPECT_TRUE(Holds(1, 1));
	EXPECT_FALSE(Holds(1, 2));
	EXPECT_TRUE(Holds(2, 2));
	EXPECT_FALSE(Holds(2, 1));
	EXPECT_TRUE(Holds(3, 1));
	EXPECT_FALSE(Holds(3, 0));
	EXPECT_FALSE(Holds(3, 40));
	EXPECT_FALSE(Holds(3, -2));
}

TEST(SbarDefConditions, TheSelectedWeaponsAmmo)
{
	EXPECT_TRUE(Holds(4, 0));
	EXPECT_TRUE(Holds(5, 0));
	EXPECT_FALSE(Holds(5, 1));
	Facts fist = DoomFacts();
	fist.selectedHasAmmoType = false;
	fist.selectedAmmoType = -1;
	EXPECT_FALSE(ComputeSbarConditions({ { 4, 0 } }, fist));
	EXPECT_FALSE(ComputeSbarConditions({ { 5, -1 } }, fist));
}

TEST(SbarDefAmmo, Id24FuelSitsAfterTheClassicFourBothWays)
{
	for (int i = 0; i < 4; ++i)
	{
		EXPECT_EQ(i, ComputeSbarAmmoIndex(i));
		EXPECT_EQ(i, ComputeSbarAmmoNumber(i));
	}
	EXPECT_EQ(static_cast<int>(0x90000000u), kId24FuelAmmo);
	EXPECT_EQ(4, ComputeSbarAmmoIndex(kId24FuelAmmo));
	EXPECT_EQ(kId24FuelAmmo, ComputeSbarAmmoNumber(4));
	EXPECT_EQ(-1, ComputeSbarAmmoIndex(4));
	EXPECT_EQ(-1, ComputeSbarAmmoIndex(-1));
	EXPECT_EQ(-1, ComputeSbarAmmoIndex(kId24FuelAmmo + 1));
	EXPECT_EQ(-1, ComputeSbarAmmoNumber(5));
	EXPECT_EQ(-1, ComputeSbarAmmoNumber(-1));
}

TEST(SbarDefConditions, AWeaponOnId24FuelHasAmmoAndShowsTheFuelIconNotTheCells)
{
	Facts f = DoomFacts();
	f.weaponOwned.push_back(true);
	f.weaponAmmoType.push_back(kId24FuelAmmo);
	f.selectedWeapon = 4;
	f.selectedAmmoType = kId24FuelAmmo;
	EXPECT_TRUE(ComputeSbarConditions({ { 3, 4 } }, f));
	EXPECT_TRUE(ComputeSbarConditions({ { 5, kId24FuelAmmo } }, f));
	EXPECT_FALSE(ComputeSbarConditions({ { 5, 2 } }, f));
}

TEST(SbarDefNumbers, Id24FuelCountsReadTheFuelsOwnPlace)
{
	Facts f = DoomFacts();
	f.ammo.push_back(120);
	f.maxAmmo.push_back(300);
	f.weaponAmmoType.push_back(kId24FuelAmmo);
	EXPECT_EQ(120, ComputeSbarNumber(3, kId24FuelAmmo, f));
	EXPECT_EQ(300, ComputeSbarNumber(5, kId24FuelAmmo, f));
	EXPECT_EQ(120, ComputeSbarNumber(6, 4, f));
	EXPECT_EQ(300, ComputeSbarNumber(7, 4, f));
	EXPECT_EQ(0, ComputeSbarNumber(3, 4, f));
}

TEST(SbarDefConditions, SlotsOwnedAndSelected)
{
	EXPECT_TRUE(Holds(6, 3));
	EXPECT_FALSE(Holds(6, 4));
	EXPECT_FALSE(Holds(6, 10));
	EXPECT_FALSE(Holds(6, -1));
	EXPECT_TRUE(Holds(7, 4));
	EXPECT_FALSE(Holds(7, 1));
	EXPECT_TRUE(Holds(8, 2));
	EXPECT_FALSE(Holds(8, 3));
	EXPECT_TRUE(Holds(9, 3));
	EXPECT_FALSE(Holds(9, 2));
}

TEST(SbarDefConditions, ItemsByTheirPickupType)
{
	EXPECT_TRUE(Holds(10, kItemBlueCard));
	EXPECT_FALSE(Holds(10, kItemRedSkull));
	EXPECT_TRUE(Holds(10, kItemGreenArmor));
	EXPECT_FALSE(Holds(10, kItemBlueArmor));
	EXPECT_FALSE(Holds(10, 9));
	EXPECT_FALSE(Holds(10, -1));
	EXPECT_FALSE(Holds(10, 99));
	EXPECT_TRUE(Holds(11, kItemRedCard));
	EXPECT_FALSE(Holds(11, kItemBerserk));
}

TEST(SbarDefConditions, FeatureLevelSessionModeAndHud)
{
	EXPECT_TRUE(Holds(12, 7));
	EXPECT_FALSE(Holds(12, 8));
	EXPECT_TRUE(Holds(13, 8));
	EXPECT_FALSE(Holds(13, 7));
	EXPECT_TRUE(Holds(14, 1));
	EXPECT_FALSE(Holds(14, 0));
	EXPECT_TRUE(Holds(15, 2));
	EXPECT_FALSE(Holds(15, 1));
	EXPECT_TRUE(Holds(16, 2));
	EXPECT_FALSE(Holds(16, 0));
	EXPECT_TRUE(Holds(17, 0));
	EXPECT_FALSE(Holds(17, 2));
	EXPECT_TRUE(Holds(18, 0));
	EXPECT_FALSE(Holds(18, 1));
}

TEST(SbarDefConditions, AllMustHoldAndNoneOrAnUnknownOneHolds)
{
	EXPECT_TRUE(ComputeSbarConditions({}, DoomFacts()));
	EXPECT_TRUE(Holds(99, 0));
	EXPECT_TRUE(ComputeSbarConditions({ { 0, 1 }, { 10, kItemBlueCard } }, DoomFacts()));
	EXPECT_FALSE(ComputeSbarConditions({ { 0, 1 }, { 10, kItemRedCard } }, DoomFacts()));
}

TEST(SbarDefConditions, SessionGameModeAndHudModeFromTheGame)
{
	EXPECT_EQ(ComputeSessionType(true, false), 0);
	EXPECT_EQ(ComputeSessionType(false, false), 1);
	EXPECT_EQ(ComputeSessionType(false, true), 2);
	EXPECT_EQ(ComputeSessionType(true, true), 2);
	EXPECT_EQ(ComputeGameMode(true, false), 2);
	EXPECT_EQ(ComputeGameMode(false, true), 1);
	EXPECT_EQ(ComputeGameMode(false, false), 0);
	EXPECT_EQ(ComputeHudMode(16.0 / 9.0), 0);
	EXPECT_EQ(ComputeHudMode(double(float(4.0 / 3.0))), 0);
	EXPECT_EQ(ComputeHudMode(5.0 / 4.0), 1);
}

TEST(SbarDefNumbers, EachTypeResolves)
{
	const Facts f = DoomFacts();
	EXPECT_EQ(ComputeSbarNumber(0, 0, f), 87);
	EXPECT_EQ(ComputeSbarNumber(1, 0, f), 100);
	EXPECT_EQ(ComputeSbarNumber(2, 0, f), -2);
	EXPECT_EQ(ComputeSbarNumber(3, 1, f), 8);
	EXPECT_EQ(ComputeSbarNumber(3, 4, f), 0);
	EXPECT_EQ(ComputeSbarNumber(3, -1, f), 0);
	EXPECT_EQ(ComputeSbarNumber(4, 0, f), 50);
	EXPECT_EQ(ComputeSbarNumber(5, 2, f), 300);
	EXPECT_EQ(ComputeSbarNumber(6, 2, f), 8);
	EXPECT_EQ(ComputeSbarNumber(6, 0, f), 0);
	EXPECT_EQ(ComputeSbarNumber(7, 2, f), 50);
	EXPECT_EQ(ComputeSbarNumber(7, 12, f), 0);
	EXPECT_EQ(ComputeSbarNumber(8, 0, f), 0);
}

TEST(SbarDefPlace, APatchsOffsetAppliesUnlessCentredOrIgnored)
{
	const PatchSize p = { 20, 10, 3, 4 };
	int left = 0, top = 0;
	ComputePatchPlace(100, 50, p, 0, left, top);
	EXPECT_EQ(left, 97);
	EXPECT_EQ(top, 46);
	ComputePatchPlace(100, 50, p, kAlignHMiddle | kAlignVMiddle, left, top);
	EXPECT_EQ(left, 90);
	EXPECT_EQ(top, 45);
	ComputePatchPlace(100, 50, p, kAlignHRight | kAlignVBottom, left, top);
	EXPECT_EQ(left, 77);
	EXPECT_EQ(top, 36);
	ComputePatchPlace(100, 50, p, kAlignIgnoreXOffset | kAlignIgnoreYOffset, left, top);
	EXPECT_EQ(left, 100);
	EXPECT_EQ(top, 50);
}

namespace {

// [Doruk-Aksoy] Doom's STTNUM: digits 14 wide and 16 high, a 14-wide minus and a 14-wide percent, no offsets.
FontGlyphs BigRed()
{
	FontGlyphs f;
	for (int g = 0; g < kGlyphCount; ++g)
	{
		f.glyphs[g] = { 14, 16, 0, 0 };
		f.has[g] = true;
	}
	return f;
}

std::vector<int> Glyphs(const std::vector<GlyphPlace> &places)
{
	std::vector<int> out;
	for (const GlyphPlace &p : places) out.push_back(p.glyph);
	return out;
}

std::vector<int> Lefts(const std::vector<GlyphPlace> &places)
{
	std::vector<int> out;
	for (const GlyphPlace &p : places) out.push_back(p.left);
	return out;
}

// [Doruk-Aksoy] The layout into a vector that held an earlier number, as a status bar reuses one every frame.
std::vector<GlyphPlace> Layout(const FontGlyphs &font, int value, int maxLength, bool percent, int x, int y, int alignment)
{
	std::vector<GlyphPlace> out = { { 7, 7, 7 }, { 7, 7, 7 }, { 7, 7, 7 }, { 7, 7, 7 } };
	ComputeNumberLayout(font, value, maxLength, percent, x, y, alignment, out);
	return out;
}

} // namespace

TEST(SbarDefArmor, TheArmorClassFollowsWhatItSaves)
{
	EXPECT_EQ(ComputeArmorClass(0, 0.5), 0);
	EXPECT_EQ(ComputeArmorClass(100, 1.0 / 3.0), 1);
	EXPECT_EQ(ComputeArmorClass(200, 0.5), 2);
	EXPECT_EQ(ComputeArmorClass(200, 0.8), 2);
}

TEST(SbarDefNumberLayout, TheAmmoCountEndsAtItsTransformWhenRightAligned)
{
	const std::vector<GlyphPlace> p = Layout(BigRed(), 100, 3, false, 44, 3, kAlignHRight);
	EXPECT_EQ(Glyphs(p), std::vector<int>({ 1, 0, 0 }));
	EXPECT_EQ(Lefts(p), std::vector<int>({ 2, 16, 30 }));
	EXPECT_EQ(p[0].top, 3);
}

TEST(SbarDefNumberLayout, APercentAddsItsGlyphOnTheRight)
{
	const std::vector<GlyphPlace> p = Layout(BigRed(), 87, 3, true, 104, 3, kAlignHRight);
	EXPECT_EQ(Glyphs(p), std::vector<int>({ 8, 7, kGlyphPercent }));
	EXPECT_EQ(Lefts(p), std::vector<int>({ 62, 76, 90 }));
	FontGlyphs noPercent = BigRed();
	noPercent.has[kGlyphPercent] = false;
	EXPECT_EQ(Glyphs(Layout(noPercent, 87, 3, true, 0, 0, 0)), std::vector<int>({ 8, 7 }));
}

TEST(SbarDefNumberLayout, MaxLengthClampsAndTheMinusTakesADigitsRoom)
{
	EXPECT_EQ(Glyphs(Layout(BigRed(), 1000, 3, false, 0, 0, 0)), std::vector<int>({ 9, 9, 9 }));
	EXPECT_EQ(Glyphs(Layout(BigRed(), -5, 3, false, 0, 0, 0)), std::vector<int>({ kGlyphMinus, 5 }));
	EXPECT_EQ(Glyphs(Layout(BigRed(), -999, 3, false, 0, 0, 0)), std::vector<int>({ kGlyphMinus, 9, 9 }));
	EXPECT_EQ(Glyphs(Layout(BigRed(), -5, 0, false, 0, 0, 0)), std::vector<int>({ 0 }));
	EXPECT_EQ(Glyphs(Layout(BigRed(), 5, 0, false, 0, 0, 0)), std::vector<int>({ 0 }));
	EXPECT_EQ(Glyphs(Layout(BigRed(), 123456789, 20, false, 0, 0, 0)).size(), 9u);
	FontGlyphs noMinus = BigRed();
	noMinus.has[kGlyphMinus] = false;
	EXPECT_EQ(Glyphs(Layout(noMinus, -5, 3, false, 0, 0, 0)), std::vector<int>({ 0 }));
}

TEST(SbarDefNumberLayout, AProportionalFontStepsEachGlyphByItsWidth)
{
	FontGlyphs f = BigRed();
	f.type = kFontProportional;
	f.glyphs[1].width = 6;
	const std::vector<GlyphPlace> p = Layout(f, 110, 3, false, 0, 0, kAlignHMiddle);
	EXPECT_EQ(Lefts(p), std::vector<int>({ -13, -7, -1 }));
}

TEST(SbarDefNumberLayout, MonoFontsStepByTheZeroOrTheWidestGlyph)
{
	FontGlyphs f = BigRed();
	f.glyphs[0].width = 10;
	f.glyphs[kGlyphPercent].width = 20;
	EXPECT_EQ(Lefts(Layout(f, 11, 3, false, 0, 0, 0)), std::vector<int>({ 0, 10 }));
	// [Doruk-Aksoy] The wider percent still ends where the number does, so right alignment keeps it inside the transform.
	EXPECT_EQ(Lefts(Layout(f, 11, 3, true, 40, 0, kAlignHRight)), std::vector<int>({ 0, 10, 20 }));
	f.type = kFontMonoWidest;
	EXPECT_EQ(Lefts(Layout(f, 11, 3, false, 0, 0, 0)), std::vector<int>({ 0, 20 }));
	f.has[kGlyphPercent] = false;
	EXPECT_EQ(Lefts(Layout(f, 11, 3, false, 0, 0, 0)), std::vector<int>({ 0, 14 }));
}

TEST(SbarDefNumberLayout, AMissingDigitLeavesItsRoom)
{
	FontGlyphs f = BigRed();
	f.has[0] = false;
	const std::vector<GlyphPlace> mono = Layout(f, 101, 3, false, 0, 0, 0);
	EXPECT_EQ(Glyphs(mono), std::vector<int>({ 1, 1 }));
	EXPECT_EQ(Lefts(mono), std::vector<int>({ 0, 8 }));
	f.type = kFontProportional;
	EXPECT_EQ(Lefts(Layout(f, 101, 3, false, 0, 0, 0)), std::vector<int>({ 0, 18 }));
}

TEST(SbarDefNumberLayout, VerticalAlignmentUsesTheTallestDigitAndOffsetsApply)
{
	FontGlyphs f = BigRed();
	f.glyphs[3].height = 20;
	f.glyphs[3].topOffset = 2;
	f.glyphs[3].leftOffset = 1;
	const std::vector<GlyphPlace> bottom = Layout(f, 3, 3, false, 10, 40, kAlignVBottom);
	EXPECT_EQ(bottom[0].left, 9);
	EXPECT_EQ(bottom[0].top, 18);
	const std::vector<GlyphPlace> middle = Layout(f, 3, 3, false, 10, 40, kAlignVMiddle | kAlignHMiddle);
	EXPECT_EQ(middle[0].left, 3);
	EXPECT_EQ(middle[0].top, 30);
}
