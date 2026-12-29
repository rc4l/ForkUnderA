// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-finale/computation/finale_compute.h"

#include <gtest/gtest.h>

#include <string>

using namespace zx::id24finale;

namespace {

// [Doruk-Aksoy] A finale lump of the given data members.
std::string Lump(const std::string &data, const std::string &type = "finale", const std::string &version = "1.0.0")
{
	return "{\"type\":\"" + type + "\",\"version\":\"" + version + "\",\"metadata\":{},\"data\":{" + data + "}}";
}

const std::string kBase = "\"music\":\"D_DEJAVU\",\"background\":\"BOSSBACK\"";

// [Doruk-Aksoy] A cast of one member with two alive frames and two death frames, as Legacy of Rust's lump writes them.
const std::string kCast = kBase + ",\"type\":2,\"donextmap\":true,\"castrollcall\":{\"castanims\":[{\"name\":\"ID24_CC_GHOUL\",\"alertsound\":705,"
	"\"aliveframes\":[{\"lump\":\"GHULA1\",\"flipped\":false,\"duration\":0.1715,\"sound\":0},{\"lump\":\"GHULB1\",\"flipped\":true,\"duration\":0.0572,\"sound\":16}],"
	"\"deathframes\":[{\"lump\":\"GHULL0\",\"duration\":0.1429,\"sound\":708},{\"lump\":\"GHULM0\",\"duration\":0.5715}]}]}";

FinaleDef Read(const std::string &text)
{
	FinaleDef def;
	std::string error;
	EXPECT_TRUE(ComputeFinaleRead(text, 35, def, error)) << error;
	return def;
}

std::string Refusal(const std::string &text)
{
	FinaleDef def;
	def.music = "stale";
	std::string error;
	EXPECT_FALSE(ComputeFinaleRead(text, 35, def, error));
	EXPECT_TRUE(def.music.empty());
	return error;
}

} // namespace

TEST(FinaleCompute, FrameSecondsTruncateToTicsAndNeverReachZero)
{
	EXPECT_EQ(6, ComputeFinaleFrameTics(0.1715, 35));
	EXPECT_EQ(2, ComputeFinaleFrameTics(0.0572, 35));
	EXPECT_EQ(20, ComputeFinaleFrameTics(0.5715, 35));
	EXPECT_EQ(1, ComputeFinaleFrameTics(0, 35));
	EXPECT_EQ(1, ComputeFinaleFrameTics(-2, 35));
}

TEST(FinaleCompute, LegacyOfRustsCastCallReadsEveryField)
{
	const FinaleDef def = Read(Lump(kCast));
	EXPECT_EQ(kFinaleCast, def.type);
	EXPECT_EQ("D_DEJAVU", def.music);
	EXPECT_EQ("BOSSBACK", def.background);
	EXPECT_TRUE(def.musicLoops);
	EXPECT_TRUE(def.doNextMap);
	ASSERT_EQ(1u, def.cast.size());
	const CastMember &m = def.cast[0];
	EXPECT_EQ("ID24_CC_GHOUL", m.name);
	EXPECT_EQ(705, m.alertSound);
	ASSERT_EQ(2u, m.alive.size());
	EXPECT_EQ("GHULA1", m.alive[0].lump);
	EXPECT_EQ(6, m.alive[0].tics);
	EXPECT_FALSE(m.alive[0].flipped);
	EXPECT_TRUE(m.alive[1].flipped);
	EXPECT_EQ(16, m.alive[1].sound);
	ASSERT_EQ(2u, m.death.size());
	EXPECT_EQ(708, m.death[0].sound);
	EXPECT_EQ(20, m.death[1].tics);
}

TEST(FinaleCompute, TheSpecsCastmembersNameReadsAsCastanimsDoes)
{
	std::string text = kCast;
	text.replace(text.find("castanims"), 9, "castmembers");
	EXPECT_EQ(1u, Read(Lump(text)).cast.size());
}

TEST(FinaleCompute, MusicLoopsByTypeUnlessTheLumpSays)
{
	EXPECT_TRUE(Read(Lump(kBase)).musicLoops);
	EXPECT_FALSE(Read(Lump(kBase + ",\"type\":1,\"bunny\":{\"stitchimage\":\"PFUB1\"}")).musicLoops);
	EXPECT_FALSE(Read(Lump(kBase + ",\"musicloops\":false")).musicLoops);
	EXPECT_TRUE(Read(Lump(kBase + ",\"type\":1,\"musicloops\":true,\"bunny\":{\"stitchimage\":\"PFUB1\"}")).musicLoops);
}

TEST(FinaleCompute, AnArtScreenNeedsOnlyItsMusicAndBackground)
{
	const FinaleDef def = Read(Lump(kBase + ",\"type\":0,\"bunny\":null,\"castrollcall\":null"));
	EXPECT_EQ(kFinaleArt, def.type);
	EXPECT_FALSE(def.doNextMap);
	EXPECT_TRUE(def.cast.empty());
	EXPECT_EQ(kFinaleArt, Read(Lump(kBase)).type);
}

TEST(FinaleCompute, ABunnyReadsItsStitchAndOverlay)
{
	const FinaleDef def = Read(Lump(kBase + ",\"type\":1,\"bunny\":{\"stitchimage\":\"PFUB1\",\"overlay\":\"END%d\",\"overlaycount\":7,"
		"\"overlaysound\":1,\"overlayx\":108,\"overlayy\":68}"));
	EXPECT_EQ(kFinaleBunny, def.type);
	EXPECT_EQ("PFUB1", def.bunny.stitchImage);
	EXPECT_EQ("END%d", def.bunny.overlay);
	EXPECT_EQ(7, def.bunny.overlayCount);
	EXPECT_EQ(1, def.bunny.overlaySound);
	EXPECT_EQ(108, def.bunny.overlayX);
	EXPECT_EQ(68, def.bunny.overlayY);
}

TEST(FinaleCompute, ALumpThatIsNoFinaleIsRefusedWithWhy)
{
	EXPECT_NE(std::string::npos, Refusal("{").find("finale: "));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase, "skydefs")).find("not a finale lump"));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase, "finale", "2.0.0")).find("not a finale lump"));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":3")).find("type"));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":\"2\"")).find("type"));
	EXPECT_NE(std::string::npos, Refusal(Lump("\"background\":\"BOSSBACK\"")).find("music"));
	EXPECT_NE(std::string::npos, Refusal(Lump("\"music\":\"D_DEJAVU\"")).find("background"));
}

TEST(FinaleCompute, APartForAnotherTypeIsAnError)
{
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":0,\"bunny\":{}")).find("no bunny scroller"));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":1,\"castrollcall\":{}")).find("no cast roll call"));
}

TEST(FinaleCompute, ABunnyWithoutAStitchedPictureIsRefused)
{
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":1")).find("stitchimage"));
	EXPECT_NE(std::string::npos, Refusal(Lump(kBase + ",\"type\":1,\"bunny\":{\"overlay\":\"END%d\"}")).find("stitchimage"));
}

TEST(FinaleCompute, ACastCallWithoutMembersOrFramesIsRefused)
{
	const std::string cast = kBase + ",\"type\":2";
	EXPECT_NE(std::string::npos, Refusal(Lump(cast)).find("no cast members"));
	EXPECT_NE(std::string::npos, Refusal(Lump(cast + ",\"castrollcall\":{}")).find("no cast members"));
	EXPECT_NE(std::string::npos, Refusal(Lump(cast + ",\"castrollcall\":{\"castanims\":[]}")).find("no cast members"));
	EXPECT_NE(std::string::npos, Refusal(Lump(cast + ",\"castrollcall\":{\"castanims\":[{\"name\":\"X\",\"deathframes\":[{\"lump\":\"A\"}]}]}")).find("X has no aliveframes"));
	EXPECT_NE(std::string::npos, Refusal(Lump(cast + ",\"castrollcall\":{\"castanims\":[{\"name\":\"X\",\"aliveframes\":[{\"lump\":\"A\"}],\"deathframes\":[]}]}")).find("no deathframes"));
	EXPECT_NE(std::string::npos, Refusal(Lump(cast + ",\"castrollcall\":{\"castanims\":[{\"aliveframes\":[{\"duration\":1}],\"deathframes\":[{\"lump\":\"A\"}]}]}")).find("names no lump"));
}

TEST(FinaleCompute, AFrameWithoutADurationShowsForOneTic)
{
	const FinaleDef def = Read(Lump(kBase + ",\"type\":2,\"castrollcall\":{\"castanims\":[{\"aliveframes\":[{\"lump\":\"A\"}],\"deathframes\":[{\"lump\":\"B\"}]}]}"));
	EXPECT_EQ(1, def.cast[0].alive[0].tics);
	EXPECT_EQ("", def.cast[0].name);
	EXPECT_EQ(0, def.cast[0].alertSound);
}

TEST(FinaleCompute, TheBunnyOverlayMaskNumbersEachPicture)
{
	EXPECT_EQ("END0", ComputeBunnyOverlayName("END%d", 0));
	EXPECT_EQ("END6", ComputeBunnyOverlayName("END%d", 6));
	EXPECT_EQ("PIC3X", ComputeBunnyOverlayName("PIC%iX", 3));
	EXPECT_EQ("LOGO", ComputeBunnyOverlayName("LOGO", 2));
}

TEST(FinaleCompute, AMemberGreetsThenLoopsItsAliveFramesWithTheirSounds)
{
	const CastMember m = Read(Lump(kCast)).cast[0];
	CastState s;
	s.done = true;
	CastSounds sounds = ComputeCastStart(m, s);
	EXPECT_FALSE(s.done);
	ASSERT_EQ(1, sounds.count);
	EXPECT_EQ(705, sounds.sound[0]);
	EXPECT_EQ(6, s.ticsLeft);
	for (int i = 0; i < 5; i++) EXPECT_EQ(0, ComputeCastTick(m, s).count);
	sounds = ComputeCastTick(m, s);
	EXPECT_EQ(1u, s.frame);
	ASSERT_EQ(1, sounds.count);
	EXPECT_EQ(16, sounds.sound[0]);
	EXPECT_EQ(0, ComputeCastTick(m, s).count);
	EXPECT_EQ(0, ComputeCastTick(m, s).count);
	EXPECT_EQ(0u, s.frame);
	EXPECT_TRUE(s.alive);
	EXPECT_FALSE(s.done);
}

TEST(FinaleCompute, AStartWhoseFirstFrameHasASoundPlaysBoth)
{
	CastMember m;
	m.alertSound = 3;
	m.alive.push_back({ "A", 4, 9, false });
	CastState s;
	const CastSounds sounds = ComputeCastStart(m, s);
	ASSERT_EQ(2, sounds.count);
	EXPECT_EQ(3, sounds.sound[0]);
	EXPECT_EQ(9, sounds.sound[1]);
	m.alertSound = 0;
	EXPECT_EQ(1, ComputeCastStart(m, s).count);
}

TEST(FinaleCompute, APressKillsOnceAndTheDeathPlaysOutToDone)
{
	const CastMember m = Read(Lump(kCast)).cast[0];
	CastState s;
	ComputeCastStart(m, s);
	CastSounds sounds = ComputeCastKill(m, s);
	EXPECT_FALSE(s.alive);
	ASSERT_EQ(1, sounds.count);
	EXPECT_EQ(708, sounds.sound[0]);
	EXPECT_EQ(5, s.ticsLeft);
	EXPECT_EQ(0, ComputeCastKill(m, s).count);
	EXPECT_EQ(5, s.ticsLeft);
	for (int i = 0; i < 5; i++) ComputeCastTick(m, s);
	EXPECT_EQ(1u, s.frame);
	EXPECT_EQ(20, s.ticsLeft);
	for (int i = 0; i < 19; i++) ComputeCastTick(m, s);
	EXPECT_FALSE(s.done);
	EXPECT_EQ(0, ComputeCastTick(m, s).count);
	EXPECT_TRUE(s.done);
	EXPECT_EQ(0, ComputeCastTick(m, s).count);
	EXPECT_TRUE(s.done);
	EXPECT_EQ(0, ComputeCastKill(m, s).count);
}

TEST(FinaleCompute, ANextMapFinalePlaysOnlyOnASinglePlayersNormalExit)
{
	EXPECT_TRUE(ComputeNextMapFinalePlays(true, false, true, false, false));
	EXPECT_FALSE(ComputeNextMapFinalePlays(false, false, true, false, false));
	EXPECT_FALSE(ComputeNextMapFinalePlays(true, true, true, false, false));
	EXPECT_FALSE(ComputeNextMapFinalePlays(true, false, false, false, false));
	EXPECT_FALSE(ComputeNextMapFinalePlays(true, false, true, true, false));
	EXPECT_FALSE(ComputeNextMapFinalePlays(true, false, true, false, true));
}
