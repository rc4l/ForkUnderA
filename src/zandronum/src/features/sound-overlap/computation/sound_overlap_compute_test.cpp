// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Tests for the channel-overlap rules and the late joiner's looping-sound record.
#include "gtest/gtest.h"
#include "features/sound-overlap/computation/sound_overlap_compute.h"

namespace
{
constexpr int kWeapon = 1;
constexpr int kBody = 4;
constexpr int kSoundA = 10;
constexpr int kSoundB = 11;

int g_actorA, g_actorB;
void *const kActorA = &g_actorA;
void *const kActorB = &g_actorB;

// [Doruk-Aksoy] Starts a loop as the callers do, with the slot and its flags packed.
void Loop(std::vector<ZxLoopingSound> &list, void *actor, int channel, int sound)
{
	ComputeLoopingSoundStarted(list, actor, channel, sound, 1.f, 1.f, true);
}

// [Doruk-Aksoy] CHAN_AUTO overlaps and keeps the flags it came with; an explicit slot is left as asked.
TEST(ComputeSoundChanFlags, AutoOverlaps)
{
	EXPECT_EQ(ComputeSoundChanFlags(ZX_CHAN_AUTO, 0), ZX_CHAN_OVERLAP);
	EXPECT_EQ(ComputeSoundChanFlags(ZX_CHAN_AUTO, ZX_CHAN_LOOP), ZX_CHAN_LOOP | ZX_CHAN_OVERLAP);
	EXPECT_EQ(ComputeSoundChanFlags(kBody, ZX_CHAN_LOOP), ZX_CHAN_LOOP);
	EXPECT_EQ(ComputeSoundChanFlags(kBody, ZX_CHAN_OVERLAP), ZX_CHAN_OVERLAP);
}

// [Doruk-Aksoy] Only a sound with a source and without overlap stops its channel.
TEST(ComputeStartStopsChannel, EveryCase)
{
	EXPECT_TRUE(ComputeStartStopsChannel(0, true));
	EXPECT_FALSE(ComputeStartStopsChannel(ZX_CHAN_OVERLAP, true));
	EXPECT_FALSE(ComputeStartStopsChannel(0, false));
}

// [Doruk-Aksoy] CHAN_NOSTOP blocks only while the same sound already plays, and nothing blocks without it.
TEST(ComputeNoStopBlocks, EveryCase)
{
	EXPECT_TRUE(ComputeNoStopBlocks(ZX_CHAN_NOSTOP, true));
	EXPECT_FALSE(ComputeNoStopBlocks(ZX_CHAN_NOSTOP, false));
	EXPECT_FALSE(ComputeNoStopBlocks(ZX_CHAN_OVERLAP, true));
}

// [MGOOOOOO] A monster's idle sound waits for anything its voice plays, where CHAN_NOSTOP alone waits for the same sound.
TEST(ComputeNoStopSound, AnySoundOrTheOneStarting)
{
	EXPECT_EQ(ComputeNoStopSound(kBody | ZX_CHAN_NOSTOP, 17), 17);
	EXPECT_EQ(ComputeNoStopSound(kBody | ZX_CHAN_NOSTOP | ZX_CHAN_ANYSOUND, 17), 0);
	EXPECT_TRUE(ComputeChannelPlays(kBody, ComputeNoStopSound(ZX_CHAN_ANYSOUND, 17), kBody, 5));
	EXPECT_FALSE(ComputeChannelPlays(kBody, ComputeNoStopSound(0, 17), kBody, 5));
}

// [Doruk-Aksoy] A_StartSound keeps its slot and every channel flag it shares with the engine, and leaves CHANF_LOOP and what this engine lacks behind.
TEST(ComputeStartSoundChannel, PassesTheChannelFlags)
{
	EXPECT_EQ(ComputeStartSoundChannel(kBody, 0), kBody);
	EXPECT_EQ(ComputeStartSoundChannel(kBody, ZX_CHAN_OVERLAP | ZX_CHAN_NOSTOP), kBody | ZX_CHAN_OVERLAP | ZX_CHAN_NOSTOP);
	EXPECT_EQ(ComputeStartSoundChannel(kWeapon, ZX_CHAN_LISTENERZ | ZX_CHAN_MAYBE_LOCAL | ZX_CHAN_UI | ZX_CHAN_NOPAUSE),
		kWeapon | ZX_CHAN_LISTENERZ | ZX_CHAN_MAYBE_LOCAL | ZX_CHAN_UI | ZX_CHAN_NOPAUSE);
	EXPECT_EQ(ComputeStartSoundChannel(kBody, ZX_CHAN_SINGULAR), kBody | ZX_CHAN_SINGULAR);
	EXPECT_EQ(ComputeStartSoundChannel(kBody, ZX_CHAN_TRANSIENT | ZX_CHAN_FORCE), kBody | ZX_CHAN_TRANSIENT | ZX_CHAN_FORCE);
	EXPECT_EQ(ComputeStartSoundChannel(kBody, ZX_CHAN_LOOP | ZX_CHAN_LOCAL | ZX_CHAN_RUMBLE | ZX_CHAN_NORUMBLE), kBody);
	EXPECT_EQ(ComputeStartSoundChannel(12, 0), kBody);
}

// [Doruk-Aksoy] While sound is paused a plain one-shot never starts, so it cannot burst out on unpause; CHANF_FORCE starts it anyway.
TEST(ComputePauseBlocksStart, OnlyAPlainOneShotWaitsOutThePause)
{
	EXPECT_FALSE(ComputePauseBlocksStart(0, false));
	EXPECT_FALSE(ComputePauseBlocksStart(ZX_CHAN_FORCE, false));
	EXPECT_TRUE(ComputePauseBlocksStart(0, true));
	EXPECT_TRUE(ComputePauseBlocksStart(ZX_CHAN_OVERLAP | ZX_CHAN_TRANSIENT, true));
	EXPECT_FALSE(ComputePauseBlocksStart(ZX_CHAN_FORCE, true));
	EXPECT_FALSE(ComputePauseBlocksStart(ZX_CHAN_LOOP, true));
	EXPECT_FALSE(ComputePauseBlocksStart(ZX_CHAN_UI, true));
	EXPECT_FALSE(ComputePauseBlocksStart(ZX_CHAN_NOPAUSE, true));
}

// [Doruk-Aksoy] A savegame keeps every playing channel but forgettable, UI and CHANF_TRANSIENT ones, so a transient loop is gone after a load.
TEST(ComputeChannelSaved, TransientChannelsAreLeftOutOfTheSave)
{
	EXPECT_TRUE(ComputeChannelSaved(0));
	EXPECT_TRUE(ComputeChannelSaved(ZX_CHAN_LOOP | ZX_CHAN_FORCE | ZX_CHAN_NOPAUSE));
	EXPECT_FALSE(ComputeChannelSaved(ZX_CHAN_TRANSIENT));
	EXPECT_FALSE(ComputeChannelSaved(ZX_CHAN_LOOP | ZX_CHAN_TRANSIENT));
	EXPECT_FALSE(ComputeChannelSaved(ZX_CHAN_UI));
	EXPECT_FALSE(ComputeChannelSaved(ZX_CHAN_FORGETTABLE));
}

// [Doruk-Aksoy] Without overlap a new loop replaces the slot's, as clients replace it.
TEST(ComputeLoopingSoundStarted, PlainLoopReplacesTheSlot)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody, kSoundA);
	Loop(list, kActorA, kBody, kSoundB);
	ASSERT_EQ(list.size(), 1u);
	EXPECT_EQ(list[0].soundId, kSoundB);
}

// [Doruk-Aksoy] Overlapping loops on one slot are all kept, with the flag a resend needs.
TEST(ComputeLoopingSoundStarted, OverlappingLoopsShareTheSlot)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA);
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundB);
	ASSERT_EQ(list.size(), 2u);
	EXPECT_EQ(list[0].channel, kBody);
	EXPECT_EQ(list[0].flags, ZX_CHAN_OVERLAP);
}

// [Doruk-Aksoy] CHAN_AUTO loops overlap too, where the old record kept only the last.
TEST(ComputeLoopingSoundStarted, AutoLoopsShareChannelZero)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, ZX_CHAN_AUTO, kSoundA);
	Loop(list, kActorA, ZX_CHAN_AUTO, kSoundB);
	EXPECT_EQ(list.size(), 2u);
}

// [Doruk-Aksoy] The same overlapping loop started again replaces itself rather than doubling.
TEST(ComputeLoopingSoundStarted, SameLoopReplacesItself)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA);
	ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA, 0.5f, 2.f, true);
	ASSERT_EQ(list.size(), 1u);
	EXPECT_FLOAT_EQ(list[0].volume, 0.5f);
	EXPECT_FLOAT_EQ(list[0].attenuation, 2.f);
}

// [Doruk-Aksoy] A one-shot sound stops the slot's loops unless it overlaps them.
TEST(ComputeLoopingSoundStarted, OneShotStopsOnlyWithoutOverlap)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA);
	ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA, 1.f, 1.f, false);
	EXPECT_EQ(list.size(), 1u);
	ComputeLoopingSoundStarted(list, kActorA, kBody, kSoundB, 1.f, 1.f, false);
	EXPECT_TRUE(list.empty());
}

// [Doruk-Aksoy] A CHAN_NOSTOP sound clients skip, as the same loop plays, keeps the loop; another sound still replaces it.
TEST(ComputeLoopingSoundStarted, NoStopKeepsTheSameLoop)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody, kSoundA);
	ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_NOSTOP, kSoundA, 1.f, 1.f, false);
	ASSERT_EQ(list.size(), 1u);
	ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_NOSTOP, kSoundB, 1.f, 1.f, false);
	EXPECT_TRUE(list.empty());
}

// [Doruk-Aksoy] Another actor's or another slot's loops are never touched, and a loop flag in the channel stays out of the slot.
TEST(ComputeLoopingSoundStarted, OtherActorsAndSlotsStay)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kWeapon, kSoundA);
	Loop(list, kActorB, kBody, kSoundA);
	Loop(list, kActorA, kBody | ZX_CHAN_LOOP, kSoundB);
	ASSERT_EQ(list.size(), 3u);
	EXPECT_EQ(list[2].channel, kBody);
	EXPECT_EQ(list[2].flags, ZX_CHAN_LOOP);
}

// [Kaori-Chani] Only a one-shot that drops a loop says it cut one: not one that overlaps, finds no
// loop, is held off by CHAN_NOSTOP or is another actor's, nor a loop replacing a loop.
TEST(ComputeLoopingSoundStarted, SaysWhenAOneShotCutsALoop)
{
	std::vector<ZxLoopingSound> list;
	EXPECT_FALSE(ComputeLoopingSoundStarted(list, kActorA, kBody, kSoundB, 1.f, 1.f, false));
	Loop(list, kActorA, kBody, kSoundA);
	EXPECT_FALSE(ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundB, 1.f,
		1.f, false));
	EXPECT_FALSE(ComputeLoopingSoundStarted(list, kActorA, kBody | ZX_CHAN_NOSTOP, kSoundA, 1.f,
		1.f, false));
	EXPECT_FALSE(ComputeLoopingSoundStarted(list, kActorB, kBody, kSoundB, 1.f, 1.f, false));
	EXPECT_FALSE(ComputeLoopingSoundStarted(list, kActorA, kBody, kSoundB, 1.f, 1.f, true));
	ASSERT_EQ(list.size(), 1u);
	EXPECT_TRUE(ComputeLoopingSoundStarted(list, kActorA, kBody, kSoundA, 1.f, 1.f, false));
	EXPECT_TRUE(list.empty());
}

// [Kaori-Chani] A server's actor sound is reported as a one-shot only when a client would start it.
TEST(ComputeOneShotReported, NotALoopWithASoundAndAVolume)
{
	EXPECT_TRUE(ComputeOneShotReported(kBody, kSoundA, 1.f));
	EXPECT_TRUE(ComputeOneShotReported(kBody | ZX_CHAN_OVERLAP, kSoundA, 0.5f));
	EXPECT_FALSE(ComputeOneShotReported(kBody | ZX_CHAN_LOOP, kSoundA, 1.f));
	EXPECT_FALSE(ComputeOneShotReported(kBody, 0, 1.f));
	EXPECT_FALSE(ComputeOneShotReported(kBody, kSoundA, 0.f));
}

// [Kaori-Chani] A cut names one actor's slot in one tic, whatever flags the asking channel carries.
TEST(ComputeLoopCutNow, OneActorsSlotInOneTic)
{
	const ZxLoopCut cut = { kActorA, kBody, 7 };
	EXPECT_TRUE(ComputeLoopCutNow(cut, kActorA, kBody, 7));
	EXPECT_TRUE(ComputeLoopCutNow(cut, kActorA, kBody | ZX_CHAN_NOSTOP, 7));
	EXPECT_FALSE(ComputeLoopCutNow(cut, kActorB, kBody, 7));
	EXPECT_FALSE(ComputeLoopCutNow(cut, kActorA, kWeapon, 7));
	EXPECT_FALSE(ComputeLoopCutNow(cut, kActorA, kBody, 8));
	const ZxLoopCut none = { nullptr, 0, 0 };
	EXPECT_FALSE(ComputeLoopCutNow(none, nullptr, 0, 0));
}

// [Doruk-Aksoy] Stopping a slot drops every loop on it, overlapped or not, for that actor alone.
TEST(ComputeLoopingSoundStopped, ClearsTheWholeSlot)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA);
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundB);
	Loop(list, kActorA, kWeapon, kSoundA);
	Loop(list, kActorB, kBody, kSoundA);
	ComputeLoopingSoundStopped(list, kActorA, kBody);
	ASSERT_EQ(list.size(), 2u);
	EXPECT_EQ(list[0].channel, kWeapon);
	EXPECT_EQ(list[1].actor, kActorB);
}

// [Doruk-Aksoy] A negative slot drops every loop of that actor alone, as UZDoom's StopSound on a negative channel.
TEST(ComputeLoopingSoundStopped, NegativeSlotClearsEverySlot)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody, kSoundA);
	Loop(list, kActorA, kWeapon, kSoundA);
	Loop(list, kActorB, kBody, kSoundA);
	ComputeLoopingSoundStopped(list, kActorA, -1);
	ASSERT_EQ(list.size(), 1u);
	EXPECT_EQ(list[0].actor, kActorB);
}

// [Doruk-Aksoy] SoundVolume changes the loops a joiner is sent: on its slot, or every slot for -1, and that actor's alone.
TEST(ComputeLoopingSoundVolume, SetsTheSlotOrEverySlot)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody, kSoundA);
	Loop(list, kActorA, kWeapon, kSoundB);
	Loop(list, kActorB, kBody, kSoundA);
	ComputeLoopingSoundVolume(list, kActorA, kBody, 0.25f);
	EXPECT_FLOAT_EQ(list[0].volume, 0.25f);
	EXPECT_FLOAT_EQ(list[1].volume, 1.f);
	EXPECT_FLOAT_EQ(list[2].volume, 1.f);
	ComputeLoopingSoundVolume(list, kActorA, -1, 0.5f);
	EXPECT_FLOAT_EQ(list[0].volume, 0.5f);
	EXPECT_FLOAT_EQ(list[1].volume, 0.5f);
	EXPECT_FLOAT_EQ(list[2].volume, 1.f);
}

// [Doruk-Aksoy] A loop keeps the pitch it started with, and A_SoundPitch changes that actor's loops on the one slot it names.
TEST(ComputeLoopingSoundPitch, KeepsTheStartAndSetsOneSlot)
{
	std::vector<ZxLoopingSound> list;
	ComputeLoopingSoundStarted(list, kActorA, kBody, kSoundA, 1.f, 1.f, true, 192);
	Loop(list, kActorA, kWeapon, kSoundB);
	Loop(list, kActorB, kBody, kSoundA);
	EXPECT_EQ(list[0].pitch, 192);
	EXPECT_EQ(list[1].pitch, -1);
	ComputeLoopingSoundPitch(list, kActorA, kWeapon, 64);
	EXPECT_EQ(list[0].pitch, 192);
	EXPECT_EQ(list[1].pitch, 64);
	EXPECT_EQ(list[2].pitch, -1);
	ComputeLoopingSoundPitch(list, kActorA, -1, 32);
	EXPECT_EQ(list[0].pitch, 192);
	EXPECT_EQ(list[1].pitch, 64);
}

TEST(ComputeStopSlot, LowBitsOrEverySlot)
{
	EXPECT_EQ(ComputeStopSlot(kWeapon), kWeapon);
	EXPECT_EQ(ComputeStopSlot(kBody | 8), kBody);
	EXPECT_EQ(ComputeStopSlot(-1), -1);
	EXPECT_EQ(ComputeStopSlot(-5), -1);
}

// [Doruk-Aksoy] A loop is found by actor, slot and sound together.
TEST(ComputeIsLooping, MatchesAllThree)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody | ZX_CHAN_OVERLAP, kSoundA);
	EXPECT_TRUE(ComputeIsLooping(list, kActorA, kBody, kSoundA));
	EXPECT_FALSE(ComputeIsLooping(list, kActorA, kBody, kSoundB));
	EXPECT_FALSE(ComputeIsLooping(list, kActorA, kWeapon, kSoundA));
	EXPECT_FALSE(ComputeIsLooping(list, kActorB, kBody, kSoundA));
}

// [MGOOOOOO] A server asked whether an actor plays anything said no while it looped, so A_LoopActiveSound started its loop over on every client at each call.
TEST(ComputeActorLoops, AnySoundOrAnySlotCanBeAskedAbout)
{
	std::vector<ZxLoopingSound> list;
	EXPECT_FALSE(ComputeActorLoops(list, kActorA, 0, -1));
	Loop(list, kActorA, kBody, kSoundA);
	EXPECT_TRUE(ComputeActorLoops(list, kActorA, kBody, kSoundA));
	EXPECT_TRUE(ComputeActorLoops(list, kActorA, kBody, -1));
	EXPECT_TRUE(ComputeActorLoops(list, kActorA, 0, kSoundA));
	EXPECT_FALSE(ComputeActorLoops(list, kActorA, kBody, kSoundB));
	EXPECT_FALSE(ComputeActorLoops(list, kActorA, kWeapon, -1));
	EXPECT_FALSE(ComputeActorLoops(list, kActorB, kBody, -1));
}

// [Doruk-Aksoy] Forgetting an actor keeps the others, and a null actor forgets everyone.
TEST(ComputeForgetLooping, OneActorOrAll)
{
	std::vector<ZxLoopingSound> list;
	Loop(list, kActorA, kBody, kSoundA);
	Loop(list, kActorB, kBody, kSoundA);
	ComputeForgetLooping(list, kActorA);
	ASSERT_EQ(list.size(), 1u);
	EXPECT_EQ(list[0].actor, kActorB);
	ComputeForgetLooping(list, nullptr);
	EXPECT_TRUE(list.empty());
}
}

// [Doruk-Aksoy] A crowd's tic on the game thread queued a thousand copies of one sight sound, none of which the near limit saw, so it held only once each had failed to find a voice.
TEST(SoundOverlap, AQueuedSoundCountsTowardTheNearLimitOnlyWhereTheTicAsks)
{
	EXPECT_TRUE(ComputeCountsTowardLimit(0, false));
	EXPECT_TRUE(ComputeCountsTowardLimit(ZX_CHAN_LOOP, true));
	EXPECT_FALSE(ComputeCountsTowardLimit(ZX_CHAN_EVICTED, false));
	EXPECT_FALSE(ComputeCountsTowardLimit(ZX_CHAN_EVICTED, true));
	EXPECT_FALSE(ComputeCountsTowardLimit(ZX_CHAN_EVICTED | ZX_CHAN_QUEUED, false));
	EXPECT_TRUE(ComputeCountsTowardLimit(ZX_CHAN_EVICTED | ZX_CHAN_QUEUED, true));
}

// [Doruk-Aksoy] Every sound a tic on the game thread starts is restarted at the handoff, and a $singular one found its own channel playing it and never played.
TEST(SoundOverlap, ASingularSoundIsBlockedByAnotherChannelPlayingItNotByItsOwn)
{
	EXPECT_TRUE(ComputeSingularBlocks(7, 7, false, 0));
	EXPECT_FALSE(ComputeSingularBlocks(7, 7, true, 0));
	EXPECT_FALSE(ComputeSingularBlocks(8, 7, false, 0));
	EXPECT_FALSE(ComputeSingularBlocks(8, 7, true, 0));
}

// [Doruk-Aksoy] Two singular loops in one tic on the game thread: the second kept an evicted channel, which refused the first its start at the handoff, so neither played.
TEST(SoundOverlap, ASingularSoundIsBlockedByAQueuedCopyNotAnEvictedOne)
{
	EXPECT_TRUE(ComputeSingularBlocks(7, 7, false, ZX_CHAN_EVICTED | ZX_CHAN_QUEUED));
	EXPECT_FALSE(ComputeSingularBlocks(7, 7, false, ZX_CHAN_EVICTED | ZX_CHAN_LOOP));
}

// [Doruk-Aksoy] uzdoom@acfe82b9a8: CHANF_SINGULAR made a sound singular for one start, which played over its own copy here.
TEST(SoundOverlap, ASoundIsSingularByItsSndinfoOrByTheStartsFlag)
{
	EXPECT_FALSE(ComputeIsSingular(false, 0));
	EXPECT_FALSE(ComputeIsSingular(false, ZX_CHAN_OVERLAP | ZX_CHAN_LOCAL));
	EXPECT_TRUE(ComputeIsSingular(true, 0));
	EXPECT_TRUE(ComputeIsSingular(false, ZX_CHAN_SINGULAR));
}

// [Doruk-Aksoy] A local sound's CHANF_NOSTOP asks about sounds with no source, which no actor's channel walk found.
TEST(SoundOverlap, AChannelPlaysTheSlotAndSoundAskedAboutOrAnyWhereNoneIsAsked)
{
	EXPECT_TRUE(ComputeChannelPlays(0, 0, kBody, kSoundA));
	EXPECT_TRUE(ComputeChannelPlays(kBody, kSoundA, kBody, kSoundA));
	EXPECT_TRUE(ComputeChannelPlays(kBody, -1, kBody, kSoundB));
	EXPECT_FALSE(ComputeChannelPlays(kWeapon, 0, kBody, kSoundA));
	EXPECT_FALSE(ComputeChannelPlays(kBody, kSoundA, kBody, kSoundB));
}

// [Kaori-Chani] Only an actor's refused one-shot that would have stopped its slot, online, cuts
// the slot's loops: not offline, one not refused, a loop, an overlap or CHAN_AUTO, nor no actor.
TEST(ComputeRefusedStartCutsLoop, AnActorsRefusedOneShotOnline)
{
	EXPECT_TRUE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED, true, true));
	EXPECT_TRUE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED | ZX_CHAN_NOSTOP, true, true));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED, true, false));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(kBody, 0, true, true));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED | ZX_CHAN_LOOP, true, true));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED | ZX_CHAN_OVERLAP, true,
		true));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(ZX_CHAN_AUTO, ZX_CHAN_EVICTED, true, true));
	EXPECT_FALSE(ComputeRefusedStartCutsLoop(kBody, ZX_CHAN_EVICTED, false, true));
}

// [MGOOOOOO] A stop ends its slot's channels, every one below slot 0 or under compat_silence.
TEST(ComputeStopEnds, TheSlotsChannelsOrAll)
{
	EXPECT_TRUE(ComputeStopEnds(kBody, false, false, kBody, 0));
	EXPECT_FALSE(ComputeStopEnds(kBody, false, false, kWeapon, 0));
	EXPECT_TRUE(ComputeStopEnds(-1, false, false, kWeapon, 0));
	EXPECT_TRUE(ComputeStopEnds(kBody, true, false, kWeapon, 0));
}

// [MGOOOOOO] A server's repeat of a stop this client ran cut the shot it had begun since, so it ends only what the server started.
TEST(ComputeStopEnds, OnlyWhatTheServerStartedWhenItRepeatsTheClientsOwn)
{
	EXPECT_FALSE(ComputeStopEnds(kWeapon, false, true, kWeapon, ZX_CHAN_LISTENERZ));
	EXPECT_FALSE(ComputeStopEnds(-1, true, true, kWeapon, 0));
	EXPECT_TRUE(ComputeStopEnds(kWeapon, false, true, kWeapon, ZX_CHAN_TOLD | ZX_CHAN_LOOP));
	EXPECT_FALSE(ComputeStopEnds(kWeapon, false, true, kBody, ZX_CHAN_TOLD));
}
