// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mapinfo-id24-interlevel/computation/interlevel_compute.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace zx::interlevel;

namespace {

const int kTicRate = 35;

// [Doruk-Aksoy] The shape of Legacy of Rust's XWINTER0: a splat on a visited map, and a "you are here" blink when entering.
const char *kRustLike = R"({
  "type": "interlevel",
  "version": "1.0.0",
  "metadata": { "author": "x" },
  "data": {
    "music": "D_DM2INT",
    "backgroundimage": "XWIMAP0",
    "layers": [
      { "anims": [
          { "x": 26, "y": 186,
            "frames": [{ "image": "XWISPLAT", "type": 1, "duration": 0, "maxduration": 0 }],
            "conditions": [{ "condition": 3, "param": 1 }] } ] },
      { "conditions": [{ "condition": 7, "param": 0 }],
        "anims": [
          { "x": 21, "y": 160,
            "frames": [{ "image": "XWIURH0", "type": 2, "duration": 0.667, "maxduration": 0 },
                       { "image": "TNT1A0", "type": 2, "duration": 0.333, "maxduration": 0 }],
            "conditions": [{ "condition": 2, "param": 1 }] } ] }
    ]
  }
})";

InterlevelDef Read(const std::string &text)
{
	InterlevelDef def;
	std::string error;
	EXPECT_TRUE(ComputeInterlevelRead(text, "XW", kTicRate, def, error)) << error;
	return def;
}

std::string Refusal(const std::string &text)
{
	InterlevelDef def;
	std::string error;
	EXPECT_FALSE(ComputeInterlevelRead(text, "XW", kTicRate, def, error)) << text;
	return error;
}

// [Doruk-Aksoy] A lump around one layer's text.
std::string WithLayers(const std::string &layers)
{
	return R"({"type":"interlevel","data":{"music":"M","backgroundimage":"B","layers":)" + layers + "}}";
}

Anim AnimOf(std::vector<Frame> frames)
{
	Anim a;
	a.frames = frames;
	return a;
}

Frame FrameOf(unsigned type, int duration, int maxDuration = 0)
{
	Frame f;
	f.image = "P";
	f.type = type;
	f.duration = duration;
	f.maxDuration = maxDuration;
	return f;
}

} // namespace

TEST(InterlevelCompute, ReadsLegacyOfRustsLayersAnimsAndFrames)
{
	InterlevelDef def = Read(kRustLike);
	EXPECT_EQ("D_DM2INT", def.music);
	EXPECT_EQ("XWIMAP0", def.background);
	ASSERT_EQ(2u, def.layers.size());
	EXPECT_TRUE(def.layers[0].conditions.empty());
	ASSERT_EQ(1u, def.layers[0].anims.size());
	const Anim &splat = def.layers[0].anims[0];
	EXPECT_EQ(26, splat.x);
	EXPECT_EQ(186, splat.y);
	ASSERT_EQ(1u, splat.conditions.size());
	EXPECT_EQ(kCondVisited, splat.conditions[0].condition);
	EXPECT_EQ(1, splat.conditions[0].param);
	EXPECT_EQ("XWISPLAT", splat.frames[0].image);
	EXPECT_EQ(unsigned(kFrameInfinite), splat.frames[0].type);

	ASSERT_EQ(1u, def.layers[1].conditions.size());
	EXPECT_EQ(kCondEntering, def.layers[1].conditions[0].condition);
	const Anim &here = def.layers[1].anims[0];
	ASSERT_EQ(2u, here.frames.size());
	EXPECT_EQ(23, here.frames[0].duration);	// 0.667 s
	EXPECT_EQ(12, here.frames[1].duration);	// 0.333 s
	EXPECT_EQ("TNT1A0", here.frames[1].image);
}

TEST(InterlevelCompute, ALumpWithoutLayersIsJustItsBackground)
{
	InterlevelDef def = Read(R"({"type":"interlevel","data":{"music":"M","backgroundimage":"B","layers":null}})");
	EXPECT_EQ("B", def.background);
	EXPECT_TRUE(def.layers.empty());
	EXPECT_TRUE(Read(R"({"type":"interlevel","data":{"music":"M","backgroundimage":"B"}})").layers.empty());
}

TEST(InterlevelCompute, EntriesThatAreNoObjectsAndALayerWithoutAnimsAreSkipped)
{
	InterlevelDef def = Read(WithLayers(R"([1, {"conditions":null}, {"anims":[2, {"x":"7", "frames":[3, {"image":"P"}],
		"conditions":[4, {"condition":6}]}]}])"));
	ASSERT_EQ(2u, def.layers.size());
	EXPECT_TRUE(def.layers[0].anims.empty());
	ASSERT_EQ(1u, def.layers[1].anims.size());
	EXPECT_EQ(1u, def.layers[1].anims[0].frames.size());
	EXPECT_EQ(0, def.layers[1].anims[0].x);
	ASSERT_EQ(1u, def.layers[1].anims[0].conditions.size());
	EXPECT_EQ(kCondTally, def.layers[1].anims[0].conditions[0].condition);
	EXPECT_EQ(0, def.layers[1].anims[0].conditions[0].param);
}

TEST(InterlevelCompute, BrokenLumpsAreNamedInUZDoomsWords)
{
	EXPECT_EQ("line 1: a value was expected", Refusal(""));
	EXPECT_EQ("Interlevel lump XW is not interlevel!", Refusal(R"({"type":"finale"})"));
	EXPECT_EQ("Interlevel lump XW is not interlevel!", Refusal(R"({"type":1})"));
	EXPECT_EQ("No data in intermission animation XW!", Refusal(R"({"type":"interlevel"})"));
	EXPECT_EQ("No data in intermission animation XW!", Refusal(R"({"type":"interlevel","data":[]})"));
	EXPECT_EQ("No music lump specified for intermission animation XW!",
		Refusal(R"({"type":"interlevel","data":{"backgroundimage":"B"}})"));
	EXPECT_EQ("No background image specified for intermission animation XW!",
		Refusal(R"({"type":"interlevel","data":{"music":"M"}})"));
	EXPECT_EQ("Zero-length 'layers' array in XW", Refusal(WithLayers("[]")));
	EXPECT_EQ("Condition array empty and not null for layer 1 in lump XW", Refusal(WithLayers(R"([{"conditions":[]}])")));
	EXPECT_EQ("No animations defined for layer 2 in lump XW", Refusal(WithLayers(R"([{}, {"anims":[]}])")));
	EXPECT_EQ("Condition array empty and not null for anim 1, layer 1 in lump XW",
		Refusal(WithLayers(R"([{"anims":[{"conditions":[]}]}])")));
	EXPECT_EQ("No frames defined for anim 1, layer 1 in lump XW", Refusal(WithLayers(R"([{"anims":[{}]}])")));
	EXPECT_EQ("No frames defined for anim 2, layer 1 in lump XW",
		Refusal(WithLayers(R"([{"anims":[{"frames":[{"image":"P"}]}, {"frames":[]}]}])")));
	EXPECT_EQ("No image defined for frame 2, anim 1, layer 1 in lump XW",
		Refusal(WithLayers(R"([{"anims":[{"frames":[{"image":"P"}, {"image":""}]}]}])")));
}

TEST(InterlevelCompute, AFrameAskingForAnyTimeLastsAtLeastATic)
{
	EXPECT_EQ(0, ComputeInterFrameTics(0, kTicRate));
	EXPECT_EQ(-35, ComputeInterFrameTics(-1, kTicRate));	// [Doruk-Aksoy] as UZDoom rounds it; it moves on every tic either way
	EXPECT_EQ(1, ComputeInterFrameTics(0.001, kTicRate));
	EXPECT_EQ(35, ComputeInterFrameTics(1.0, kTicRate));
	EXPECT_EQ(23, ComputeInterFrameTics(0.667, kTicRate));
}

TEST(InterlevelCompute, TallyAndEnteringSplitTheTwoScreens)
{
	ConditionState tally;
	tally.tally = true;
	ConditionState entering;
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondTally, 0 } }, tally));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondTally, 0 } }, entering));
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondEntering, 0 } }, entering));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondEntering, 0 } }, tally));
	EXPECT_TRUE(ComputeInterConditionsMet({}, tally));
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondNone, 5 }, { 99, 5 } }, tally));
}

TEST(InterlevelCompute, MapNumberConditionsNeedTheMap)
{
	ConditionState s;
	s.levelNum = 5;
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondEqual, 5 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondGreater, 1 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondNotSecret, 0 } }, s));
	s.haveLevel = true;
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondEqual, 5 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondEqual, 4 } }, s));
	// [Doruk-Aksoy] Greater means the map's number is above the parameter, where UZDoom compares for inequality.
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondGreater, 4 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondGreater, 5 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondGreater, 6 } }, s));
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondNotSecret, 0 } }, s));
	s.levelSecret = true;
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondNotSecret, 0 } }, s));
}

TEST(InterlevelCompute, VisitedAsksTheFirstMapWithThatNumber)
{
	ConditionState s;
	s.levels = { { 1, true }, { 2, false }, { 2, true } };
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondVisited, 1 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondVisited, 2 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondVisited, 3 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondSecretVisited, 0 } }, s));
	s.secretVisited = true;
	EXPECT_TRUE(ComputeInterConditionsMet({ { kCondSecretVisited, 0 } }, s));
	EXPECT_FALSE(ComputeInterConditionsMet({ { kCondVisited, 1 }, { kCondVisited, 2 } }, s));
}

TEST(InterlevelCompute, AnInfiniteFirstFrameNeverMoves)
{
	Anim a = AnimOf({ FrameOf(kFrameInfinite, 0), FrameOf(kFrameFixed, 5) });
	AnimRun run = ComputeInterAnimStart(a, 0);
	EXPECT_TRUE(run.frozen);
	ComputeInterAnimTick(a, run, 100, 0);
	EXPECT_EQ(0, run.ctr);
}

TEST(InterlevelCompute, FixedFramesBlinkAtTheirLengths)
{
	Anim a = AnimOf({ FrameOf(kFrameFixed, 23), FrameOf(kFrameFixed, 12) });
	AnimRun run = ComputeInterAnimStart(a, 0);
	EXPECT_FALSE(run.frozen);
	EXPECT_EQ(24, run.nexttic);
	ComputeInterAnimTick(a, run, 23, 0);
	EXPECT_EQ(0, run.ctr);
	ComputeInterAnimTick(a, run, 24, 0);
	EXPECT_EQ(1, run.ctr);
	EXPECT_EQ(36, run.nexttic);
	ComputeInterAnimTick(a, run, 36, 0);
	EXPECT_EQ(0, run.ctr);
	EXPECT_EQ(59, run.nexttic);
}

TEST(InterlevelCompute, RandomFramesDrawBetweenTheirTwoLengths)
{
	Anim a = AnimOf({ FrameOf(kFrameRandom, 10, 20), FrameOf(kFrameRandom, 10, 20) });
	EXPECT_EQ(1 + 3 + 10, ComputeInterAnimStart(a, 3).nexttic);
	EXPECT_EQ(1 + 0 + 10, ComputeInterAnimStart(a, 11).nexttic);	// 11 % 11
	AnimRun run = ComputeInterAnimStart(a, 0);
	ComputeInterAnimTick(a, run, 11, 7);
	EXPECT_EQ(1, run.ctr);
	EXPECT_EQ(11 + 7 + 10, run.nexttic);

	// [Doruk-Aksoy] A maximum below the minimum leaves no room to draw in, where UZDoom divides by zero.
	Anim b = AnimOf({ FrameOf(kFrameRandom, 10, 2) });
	EXPECT_EQ(11, ComputeInterAnimStart(b, 12345).nexttic);
}

TEST(InterlevelCompute, ARandomStartBeginsAnywhereInTheFirstFrame)
{
	Anim a = AnimOf({ FrameOf(kFrameRandomStart | kFrameFixed, 10), FrameOf(kFrameRandomStart | kFrameInfinite, 10) });
	AnimRun run = ComputeInterAnimStart(a, 13);
	EXPECT_FALSE(run.frozen);
	EXPECT_EQ(1 + 3, run.nexttic);
	// [Doruk-Aksoy] A later frame is read by its low bits alone.
	ComputeInterAnimTick(a, run, 4, 0);
	EXPECT_EQ(1, run.ctr);
	EXPECT_TRUE(run.frozen);
	// [Doruk-Aksoy] And with no length to draw in, it starts on the first tic.
	Anim zero = AnimOf({ FrameOf(kFrameRandomStart, 0) });
	EXPECT_EQ(1, ComputeInterAnimStart(zero, 99).nexttic);
}

TEST(InterlevelCompute, AFrameOfNoKnownTypeMovesOnEveryTic)
{
	Anim a = AnimOf({ FrameOf(0, 10), FrameOf(3, 10) });
	AnimRun run = ComputeInterAnimStart(a, 0);
	EXPECT_EQ(0, run.nexttic);
	ComputeInterAnimTick(a, run, 1, 0);
	EXPECT_EQ(1, run.ctr);
	ComputeInterAnimTick(a, run, 2, 0);
	EXPECT_EQ(0, run.ctr);
	EXPECT_EQ(0, run.nexttic);
}

TEST(InterlevelCompute, AnAnimWithoutFramesStaysPut)
{
	Anim a;
	AnimRun run = ComputeInterAnimStart(a, 0);
	ComputeInterAnimTick(a, run, 5, 0);
	EXPECT_EQ(0, run.ctr);
	EXPECT_FALSE(run.frozen);
}

TEST(InterlevelCompute, AnEpisodeMapCountsOnlyItsOwnEpisodesVisits)
{
	EXPECT_TRUE(ComputeInterSameEpisode("E2M3", "E2M1"));
	EXPECT_FALSE(ComputeInterSameEpisode("E2M3", "E1M1"));
	EXPECT_FALSE(ComputeInterSameEpisode("E2M3", "MAP01"));
	// [Doruk-Aksoy] MAPxx numbers are the whole game's, so every map counts.
	EXPECT_TRUE(ComputeInterSameEpisode("MAP08", "MAP01"));
	EXPECT_TRUE(ComputeInterSameEpisode("E1M10", "MAP01"));
	EXPECT_TRUE(ComputeInterSameEpisode("X1M1", "E2M1"));
	EXPECT_TRUE(ComputeInterSameEpisode("E1X1", "E2M1"));
}

TEST(InterlevelCompute, Id24NumbersLeaveOutTheEpisode)
{
	EXPECT_EQ(1, ComputeId24LevelNum("MAP01"));
	EXPECT_EQ(15, ComputeId24LevelNum("map15"));
	EXPECT_EQ(99, ComputeId24LevelNum("MAP99"));
	EXPECT_EQ(0, ComputeId24LevelNum("MAP00"));
	EXPECT_EQ(0, ComputeId24LevelNum("MAP100"));
	EXPECT_EQ(0, ComputeId24LevelNum("MAPXX"));
	EXPECT_EQ(0, ComputeId24LevelNum("MXP01"));
	EXPECT_EQ(0, ComputeId24LevelNum("MAX01"));
	EXPECT_EQ(3, ComputeId24LevelNum("E2M3"));
	// [Doruk-Aksoy] uzdoom@61123d8cd: E1M10 and up have no default number.
	EXPECT_EQ(0, ComputeId24LevelNum("E1M10"));
	EXPECT_EQ(0, ComputeId24LevelNum("EAM1"));
	EXPECT_EQ(0, ComputeId24LevelNum("E/M1"));
	EXPECT_EQ(0, ComputeId24LevelNum("E1X1"));
	EXPECT_EQ(0, ComputeId24LevelNum("E1MA"));
	EXPECT_EQ(0, ComputeId24LevelNum("E1M/"));
	EXPECT_EQ(0, ComputeId24LevelNum("X1M1"));
	EXPECT_EQ(0, ComputeId24LevelNum(""));
}
