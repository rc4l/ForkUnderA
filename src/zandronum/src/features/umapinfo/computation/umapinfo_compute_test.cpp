// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "features/umapinfo/computation/umapinfo_compute.h"

using namespace zx::umapinfo;

namespace {

std::vector<MapEntry> Parse(const std::string &text)
{
	std::vector<MapEntry> entries;
	ParseError error;
	EXPECT_TRUE(ComputeParseUMapInfo(text.c_str(), text.size(), entries, error)) << error.message;
	return entries;
}

ParseError Fails(const std::string &text)
{
	std::vector<MapEntry> entries;
	ParseError error;
	EXPECT_FALSE(ComputeParseUMapInfo(text.c_str(), text.size(), entries, error));
	return error;
}

MapEntry One(const std::string &body)
{
	const std::vector<MapEntry> entries = Parse("map MAP01 {\n" + body + "\n}");
	EXPECT_EQ(1u, entries.size());
	return entries.empty() ? MapEntry() : entries[0];
}

} // namespace

TEST(UMapInfoParse, AnEmptyLumpHasNoMaps)
{
	EXPECT_TRUE(Parse("").empty());
	EXPECT_TRUE(Parse("  // only a comment\n/* and a block */").empty());
}

TEST(UMapInfoParse, EachMapBlockIsAnEntryInOrder)
{
	const std::vector<MapEntry> entries = Parse("MAP map01 { levelname = \"One\" }\nmap E1M2 {}");
	ASSERT_EQ(2u, entries.size());
	EXPECT_EQ("map01", entries[0].mapName);
	EXPECT_EQ("One", entries[0].levelName);
	EXPECT_EQ("E1M2", entries[1].mapName);
}

TEST(UMapInfoParse, StringKeysKeepTheirText)
{
	const MapEntry e = One("levelname = \"Entryway\"\nauthor = \"Someone\"\nlabel = \"E1\"");
	EXPECT_EQ("Entryway", e.levelName);
	EXPECT_EQ("Someone", e.author);
	EXPECT_EQ("E1", e.label);
	EXPECT_EQ("*", One("label = clear").label);
}

TEST(UMapInfoParse, LumpNamesAreUppercasedAndAtMostEightCharacters)
{
	const MapEntry e = One("next = \"map02\" nextsecret = \"map31\" levelpic = \"cwilv00\" skytexture = \"sky1\" music = \"d_runnin\""
		" exitpic = \"inter1\" enterpic = \"inter2\" exitanim = \"anim1\" enteranim = \"anim2\" interbackdrop = \"floor7_2\" intermusic = \"d_read_m\"");
	EXPECT_EQ("MAP02", e.nextMap);
	EXPECT_EQ("MAP31", e.nextSecret);
	EXPECT_EQ("CWILV00", e.levelPic);
	EXPECT_EQ("SKY1", e.skyTexture);
	EXPECT_EQ("D_RUNNIN", e.music);
	EXPECT_EQ("INTER1", e.exitPic);
	EXPECT_EQ("INTER2", e.enterPic);
	EXPECT_EQ("ANIM1", e.exitAnim);
	EXPECT_EQ("ANIM2", e.enterAnim);
	EXPECT_EQ("FLOOR7_2", e.interBackdrop);
	EXPECT_EQ("D_READ_M", e.interMusic);
	EXPECT_EQ("Expected a string constant but got 'MAP02' instead.", Fails("map MAP01 { next = MAP02 }").message);
	EXPECT_EQ("String too long. Maximum size is 8 characters.", Fails("map MAP01 { music = \"TOOLONGNAME\" }").message);
}

TEST(UMapInfoParse, TheBackdropDefaultsToDoomsFlat)
{
	EXPECT_EQ("FLOOR4_8", One("").interBackdrop);
}

TEST(UMapInfoParse, EndFlagsPickAnEndingAndOverrideTheExits)
{
	const MapEntry cast = One("next = \"MAP02\" nextsecret = \"MAP03\" endcast = true");
	EXPECT_EQ("$CAST", cast.endPic);
	EXPECT_TRUE(cast.nextMap.empty());
	EXPECT_TRUE(cast.nextSecret.empty());
	EXPECT_EQ("$BUNNY", One("endbunny = true").endPic);
	EXPECT_EQ("CREDIT", One("endpic = \"credit\"").endPic);
	EXPECT_EQ("-", One("endcast = false").endPic);
	EXPECT_EQ("-", One("endbunny = false").endPic);
	EXPECT_EQ("-", One("endgame = false").endPic);
}

TEST(UMapInfoParse, EndgameTrueOnlyClearsTheExits)
{
	const MapEntry e = One("next = \"MAP02\" endgame = true");
	EXPECT_TRUE(e.endPic.empty());
	EXPECT_TRUE(e.nextMap.empty());
	EXPECT_EQ("Expected true or false", Fails("map MAP01 { endgame = 1 }").message);
}

// [Doruk-Aksoy] Legacy of Rust's Brink: an end picture with a finale, whose next map a donextmap finale would still need.
TEST(UMapInfoParse, AFinaleIsALumpNameAndKeepsTheNextMapItMayGoOnTo)
{
	const MapEntry brink = One("next = \"map08\" endpic = \"CREDIT\" endfinale = \"xfinale1\"");
	EXPECT_EQ("XFINALE1", brink.endFinale);
	EXPECT_EQ("CREDIT", brink.endPic);
	EXPECT_TRUE(brink.nextMap.empty());
	EXPECT_EQ("MAP08", brink.finaleNextMap);

	const MapEntry plain = One("next = \"MAP08\" endpic = \"CREDIT\"");
	EXPECT_TRUE(plain.endFinale.empty());
	EXPECT_TRUE(plain.finaleNextMap.empty());
}

TEST(UMapInfoParse, NoIntermissionAndParTime)
{
	const MapEntry e = One("nointermission = true partime = 30");
	EXPECT_TRUE(e.noIntermission);
	EXPECT_EQ(30, e.parTime);
	EXPECT_FALSE(One("nointermission = false").noIntermission);
	EXPECT_EQ(-5, One("partime = -5").parTime);
	EXPECT_EQ(5, One("partime = +5").parTime);
	EXPECT_EQ("Integer constant expected", Fails("map MAP01 { partime = 1.5 }").message);
	EXPECT_EQ("Integer constant expected", Fails("map MAP01 { partime = - x }").message);
}

TEST(UMapInfoParse, InterTextJoinsItsLinesOrClears)
{
	const MapEntry e = One("intertext = \"one\", \"two\"\nintertextsecret = \"secret\"");
	EXPECT_EQ("one\ntwo", e.interText);
	EXPECT_EQ("secret", e.interTextSecret);
	EXPECT_EQ("-", One("intertext = clear").interText);
	EXPECT_EQ("-", One("intertextsecret = CLEAR").interTextSecret);
	EXPECT_EQ("Either 'clear' or string constant expected", Fails("map MAP01 { intertext = nothing }").message);
}

TEST(UMapInfoParse, AnEmptyInterTextLeavesTheEarlierOne)
{
	EXPECT_EQ("kept", One("intertext = \"kept\" intertext = \"\"").interText);
	EXPECT_EQ("kept", One("intertextsecret = \"kept\" intertextsecret = \"\"").interTextSecret);
}

TEST(UMapInfoParse, EpisodeLinesKeepTheirPictureNameAndKey)
{
	const MapEntry e = One("episode = \"M_EPI1\", \"Knee-Deep\", \"Kd\"\nepisode = clear\nepisode = \"M_EPI2\"\nepisode = \"M_EPI3\", \"Name\", \"\"");
	ASSERT_EQ(4u, e.episodes.size());
	EXPECT_FALSE(e.episodes[0].clear);
	EXPECT_EQ("M_EPI1", e.episodes[0].pic);
	EXPECT_EQ("Knee-Deep", e.episodes[0].name);
	EXPECT_EQ('k', e.episodes[0].key);
	EXPECT_TRUE(e.episodes[1].clear);
	EXPECT_EQ("M_EPI2", e.episodes[2].pic);
	EXPECT_TRUE(e.episodes[2].name.empty());
	EXPECT_EQ(0, e.episodes[2].key);
	EXPECT_EQ(0, e.episodes[3].key);
}

TEST(UMapInfoParse, AnEpisodeOfDashClearsAndAnEmptyOneIsIgnored)
{
	EXPECT_TRUE(One("episode = \"-\"").episodes[0].clear);
	EXPECT_TRUE(One("episode = \"\"").episodes.empty());
}

TEST(UMapInfoParse, AnEpisodeNameIsUnescapedTwice)
{
	EXPECT_EQ("a\nb", One("episode = \"P\", \"a\\\\nb\"").episodes[0].name);
}

TEST(UMapInfoParse, BossActionsKeepTaggedOnesAndUntaggedExits)
{
	const MapEntry e = One("bossaction = Cyberdemon, 23, 666\nbossaction = BaronOfHell, 11, 0\nbossaction = Fatso, 23, 0");
	ASSERT_EQ(2u, e.bossActions.size());
	EXPECT_EQ("Cyberdemon", e.bossActions[0].type);
	EXPECT_EQ(23, e.bossActions[0].special);
	EXPECT_EQ(666, e.bossActions[0].tag);
	EXPECT_EQ("BaronOfHell", e.bossActions[1].type);
	EXPECT_FALSE(e.bossCleared);
}

TEST(UMapInfoParse, BossActionClearEmptiesTheListAndMarksIt)
{
	const MapEntry e = One("bossaction = Cyberdemon, 23, 666\nbossaction = clear\nbossaction = Fatso, 38, 667");
	ASSERT_EQ(1u, e.bossActions.size());
	EXPECT_EQ("Fatso", e.bossActions[0].type);
	EXPECT_TRUE(e.bossCleared);
	EXPECT_EQ("Expected ',' but got '23' instead.", Fails("map MAP01 { bossaction = Fatso 23, 1 }").message);
	EXPECT_EQ("Expected an identifier but got \"Fatso\" instead.", Fails("map MAP01 { bossaction = \"Fatso\", 23, 1 }").message);
}

TEST(UMapInfoParse, PlayerActionsReadTheirThreeValues)
{
	const MapEntry e = One("jumping = disallow crouching = Allow freeaim = REQUIRE");
	EXPECT_EQ(PlayerAction::Disallow, e.jumping);
	EXPECT_EQ(PlayerAction::Allow, e.crouching);
	EXPECT_EQ(PlayerAction::Require, e.freeAim);
	EXPECT_EQ(PlayerAction::Unset, One("").jumping);
	EXPECT_EQ("One of 'disallow', 'allow', or 'require' expected.", Fails("map MAP01 { jumping = maybe }").message);
}

TEST(UMapInfoParse, UnknownKeysSkipEveryValueKind)
{
	const MapEntry e = One("future = 1, -2, 3.5, .5, 1e3, 2e-1f, 0x1F, 010u, word, \"text\", true, false\nlevelname = \"After\"");
	EXPECT_EQ("After", e.levelName);
	EXPECT_EQ("Identifier or value expected", Fails("map MAP01 { future = ; }").message);
	EXPECT_EQ("Identifier or value expected", Fails("map MAP01 { future = ").message);
	EXPECT_EQ("Identifier or value expected", Fails("map MAP01 { future = .x }").message);
}

TEST(UMapInfoParse, NumbersReadInEveryBase)
{
	EXPECT_EQ(31, One("partime = 0x1f").parTime);
	EXPECT_EQ(8, One("partime = 010").parTime);
	EXPECT_EQ(12, One("partime = 12UL").parTime);
	// [rc4l] '0x' without digits is the number 0 followed by the identifier 'x', as the engine's scanner reads it.
	EXPECT_EQ("Expected '=' but got '}' instead.", Fails("map MAP01 { partime = 0x }").message);
	EXPECT_EQ("Expected '=' but got end of file instead.", Fails("map MAP01 { partime = 0x").message);
	// [rc4l] '1e' without digits is the number 1 followed by the identifier 'e'.
	EXPECT_EQ("Expected '=' but got '}' instead.", Fails("map MAP01 { partime = 1e }").message);
	EXPECT_EQ("Expected '=' but got '+' instead.", Fails("map MAP01 { partime = 1e+ }").message);
}

TEST(UMapInfoParse, ErrorsNameTheirLine)
{
	const ParseError error = Fails("map MAP01\n{\n  levelname \"x\"\n}");
	EXPECT_EQ(3, error.line);
	EXPECT_EQ("Expected '=' but got \"x\" instead.", error.message);
	EXPECT_EQ(2, Fails("/* a\n */ junk").line);
	EXPECT_EQ(3, Fails("map MAP01 { levelname = \"a\nb\nc\" next = 1 }").line);
}

TEST(UMapInfoParse, StructureErrors)
{
	EXPECT_EQ("Expected 'map' but got 'level' instead.", Fails("level MAP01 {}").message);
	EXPECT_EQ("Expected a map name but got '{' instead.", Fails("map { }").message);
	EXPECT_EQ("Expected '{' but got 'levelname' instead.", Fails("map MAP01 levelname").message);
	EXPECT_EQ("Expected a property name but got end of file instead.", Fails("map MAP01 {").message);
	EXPECT_EQ("Expected a property name but got 'true' instead.", Fails("map MAP01 { true = 1 }").message);
}

TEST(UMapInfoParse, UnclosedStringsAndCommentsEndTheLump)
{
	EXPECT_EQ("Expected a string constant but got end of file instead.", Fails("map MAP01 { levelname = \"open").message);
	EXPECT_TRUE(Parse("/* never closed").empty());
	EXPECT_TRUE(Parse("// last line without newline").empty());
}

TEST(UMapInfoParse, EscapedQuotesStayInsideTheString)
{
	EXPECT_EQ("say \"hi\"", One("levelname = \"say \\\"hi\\\"\"").levelName);
}

TEST(UMapInfoParse, TheLumpMayHoldNulsPastItsSize)
{
	const char text[] = "map MAP01 { }\0junk";
	std::vector<MapEntry> entries;
	ParseError error;
	EXPECT_TRUE(ComputeParseUMapInfo(text, strlen(text), entries, error));
	EXPECT_EQ(1u, entries.size());
}

TEST(UMapInfoUnescape, CommonEscapes)
{
	EXPECT_EQ("a\nb\tc\rd", ComputeUMapUnescape("a\\nb\\tc\\rd"));
	EXPECT_EQ(std::string("\a\b\f\v?\034"), ComputeUMapUnescape("\\a\\b\\f\\v\\?\\c"));
	EXPECT_EQ("q\\\"", ComputeUMapUnescape("\\q\\\\\\\""));
	EXPECT_EQ("ab", ComputeUMapUnescape("a\\\nb"));
	EXPECT_EQ("plain", ComputeUMapUnescape("plain"));
}

TEST(UMapInfoUnescape, HexTakesAtMostTwoDigits)
{
	EXPECT_EQ("AB", ComputeUMapUnescape("\\x41B"));
	EXPECT_EQ("J1", ComputeUMapUnescape("\\X4a1"));
	EXPECT_EQ("\x04z", ComputeUMapUnescape("\\x4z"));
	EXPECT_EQ(std::string("\x0f", 1), ComputeUMapUnescape("\\xF"));
}

TEST(UMapInfoUnescape, AZeroCharacterEndsTheString)
{
	EXPECT_EQ("a", ComputeUMapUnescape("a\\xzb"));
	EXPECT_EQ("a", ComputeUMapUnescape("a\\x00b"));
	EXPECT_EQ("a", ComputeUMapUnescape("a\\0b"));
	EXPECT_EQ("a", ComputeUMapUnescape("a\\"));
}

TEST(UMapInfoUnescape, OctalKeepsStrbinsQuirks)
{
	// [rc4l] Three digits make the character and the one after them is skipped.
	EXPECT_EQ("AC", ComputeUMapUnescape("\\101BC"));
	EXPECT_EQ("A", ComputeUMapUnescape("\\101"));
	// [rc4l] Fewer digits are shifted once more than they were read.
	EXPECT_EQ(std::string("\x08"), ComputeUMapUnescape("\\1"));
	EXPECT_EQ("8y", ComputeUMapUnescape("\\7xy"));
}

TEST(UMapInfoMerge, ALaterBlockForTheSameMapReplacesItWhole)
{
	std::vector<MapEntry> pending = Parse("map MAP01 { levelname = \"Old\" author = \"A\" } map MAP02 {}");
	ComputeMergeUMapEntries(pending, Parse("map MAP01 { levelname = \"New\" } map map02 {} map MAP03 {}"));
	ASSERT_EQ(4u, pending.size());
	EXPECT_EQ("New", pending[0].levelName);
	EXPECT_TRUE(pending[0].author.empty());
	EXPECT_EQ("MAP02", pending[1].mapName);
	EXPECT_EQ("map02", pending[2].mapName);
	EXPECT_EQ("MAP03", pending[3].mapName);
}

TEST(UMapInfoLump, AMapinfoInTheSameWadOverridesIt)
{
	EXPECT_TRUE(ComputeUMapLumpUsed(false, false));
	EXPECT_FALSE(ComputeUMapLumpUsed(true, false));
	EXPECT_FALSE(ComputeUMapLumpUsed(false, true));
}

TEST(UMapInfoBossAction, KeptWhenTaggedOrAnExit)
{
	EXPECT_TRUE(ComputeUMapBossActionKept(23, 1));
	EXPECT_FALSE(ComputeUMapBossActionKept(23, 0));
	for (int exit : { 11, 51, 52, 124 }) EXPECT_TRUE(ComputeUMapBossActionKept(exit, 0)) << exit;
}

TEST(UMapInfoInterText, UnsetClearOrText)
{
	EXPECT_EQ(InterText::Unset, ComputeUMapInterText(""));
	EXPECT_EQ(InterText::Clear, ComputeUMapInterText("-"));
	EXPECT_EQ(InterText::Text, ComputeUMapInterText("words"));
}

TEST(UMapInfoEnd, CastBunnyOrPicture)
{
	EXPECT_EQ(EndKind::Cast, ComputeUMapEndKind("$cast"));
	EXPECT_EQ(EndKind::Bunny, ComputeUMapEndKind("$BUNNY"));
	EXPECT_EQ(EndKind::Pic, ComputeUMapEndKind("CREDIT"));
	EXPECT_EQ(EndKind::Pic, ComputeUMapEndKind("$CASTS"));
	EXPECT_EQ(EndKind::Pic, ComputeUMapEndKind("$CA"));
}

TEST(UMapInfoExit, AReadFinaleDecidesAndAnUnreadableOneFallsBackToTheEndPicture)
{
	EXPECT_EQ(UMapExit::FinaleEnding, ComputeUMapExit(true, true, FinaleLoad::Ending));
	EXPECT_EQ(UMapExit::FinaleThenNextMap, ComputeUMapExit(false, true, FinaleLoad::NextMap));
	EXPECT_EQ(UMapExit::EndPic, ComputeUMapExit(false, true, FinaleLoad::Failed));
	EXPECT_EQ(UMapExit::EndPic, ComputeUMapExit(true, true, FinaleLoad::None));
	EXPECT_EQ(UMapExit::NextMap, ComputeUMapExit(true, false, FinaleLoad::Failed));
	EXPECT_EQ(UMapExit::Default, ComputeUMapExit(false, false, FinaleLoad::None));
}

TEST(UMapInfoPlayerActions, SetAndClearTheirFlags)
{
	const PlayerActionBits bits = { 1u, 2u, 4u, 8u };
	const PlayerAction U = PlayerAction::Unset, D = PlayerAction::Disallow, A = PlayerAction::Allow, R = PlayerAction::Require;
	EXPECT_EQ(0x10u, ComputeUMapPlayerActionFlags(0x10u, U, U, U, bits));
	EXPECT_EQ(1u | 2u | 4u, ComputeUMapPlayerActionFlags(8u, D, D, D, bits));
	EXPECT_EQ(0u, ComputeUMapPlayerActionFlags(15u, A, A, A, bits));
	EXPECT_EQ(8u, ComputeUMapPlayerActionFlags(15u, R, R, R, bits));
}
