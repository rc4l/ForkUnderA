// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/computation/statesounds_compute.h"

#include <gtest/gtest.h>

using namespace zx::netreplication;

namespace {
constexpr int kVoice = 2, kWeapon = 1, kLoop = 0x100, kPain = 40, kShot = 41;
StateSound Sound(int channel, int soundId) { return { channel, soundId, 1.f, 1.f, -1, false, false, false }; }
size_t Owed(const std::vector<StateSound> &sounds, size_t first = 0)
{
	size_t n = 0;
	for (size_t i = first; i < sounds.size(); ++i)
		n += ComputeStateSoundOwed(sounds[i]) ? 1 : 0;
	return n;
}
}

TEST(StateSounds, PlayedAloneIsOwed)
{
	std::vector<StateSound> sounds;
	ComputeNoteStateSound(sounds, 0, Sound(kVoice, kPain));
	ASSERT_EQ(sounds.size(), 1u);
	EXPECT_TRUE(ComputeStateSoundOwed(sounds[0]));
	EXPECT_EQ(sounds[0].channel, kVoice);
	EXPECT_EQ(sounds[0].pitch, -1);
}

TEST(StateSounds, ItsOwnSendSettlesItInEitherOrder)
{
	std::vector<StateSound> after, before;
	ComputeNoteStateSound(after, 0, Sound(kWeapon | kLoop, kShot));
	ComputeNoteStateSoundTold(after, 0, kWeapon, kShot);
	EXPECT_EQ(after.size(), 1u);
	EXPECT_EQ(Owed(after), 0u);
	ComputeNoteStateSoundTold(before, 0, kWeapon, kShot);
	EXPECT_EQ(Owed(before), 0u);
	ComputeNoteStateSound(before, 0, Sound(kWeapon, kShot));
	EXPECT_EQ(before.size(), 1u);
	EXPECT_EQ(Owed(before), 0u);
	EXPECT_EQ(before[0].volume, 1.f);
}

TEST(StateSounds, AnotherSoundOrSlotSettlesNothing)
{
	std::vector<StateSound> sounds;
	ComputeNoteStateSound(sounds, 0, Sound(kVoice, kPain));
	ComputeNoteStateSoundTold(sounds, 0, kVoice, kShot);
	ComputeNoteStateSoundTold(sounds, 0, kWeapon, kPain);
	EXPECT_EQ(Owed(sounds), 1u);
}

TEST(StateSounds, PlayedTwiceNeedsTwoSends)
{
	std::vector<StateSound> sounds;
	ComputeNoteStateSound(sounds, 0, Sound(kVoice, kPain));
	ComputeNoteStateSound(sounds, 0, Sound(kVoice, kPain));
	EXPECT_EQ(Owed(sounds), 2u);
	ComputeNoteStateSoundTold(sounds, 0, kVoice, kPain);
	EXPECT_EQ(Owed(sounds), 1u);
	ComputeNoteStateSoundTold(sounds, 0, kVoice, kPain);
	EXPECT_EQ(Owed(sounds), 0u);
}

TEST(StateSounds, AnInnerActionKeepsToItsOwn)
{
	std::vector<StateSound> sounds;
	ComputeNoteStateSound(sounds, 0, Sound(kVoice, kPain));
	const size_t inner = sounds.size();
	ComputeNoteStateSoundTold(sounds, inner, kVoice, kPain);
	EXPECT_EQ(Owed(sounds, inner), 0u);
	EXPECT_EQ(Owed(sounds), 1u);
}
