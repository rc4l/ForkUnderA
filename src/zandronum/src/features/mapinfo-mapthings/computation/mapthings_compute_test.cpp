#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "features/mapinfo-mapthings/computation/mapthings_compute.h"

using namespace zx::mapthings;

namespace {

Token N(int v) { return Token{ true, v, std::to_string(v) }; }
Token W(const char *s) { return Token{ false, 0, s }; }

void ExpectArgs(const Tail &t, std::vector<int> want)
{
	ASSERT_EQ(t.argCount, int(want.size()));
	for (int i = 0; i < 5; i++) EXPECT_EQ(t.args[i], i < int(want.size()) ? want[i] : 0) << "arg " << i;
}

} // namespace

// [Doruk-Aksoy] A bare class defines no args, so the map thing keeps its own.
TEST(DoomEdNums, BareClass)
{
	const Tail t = ComputeDoomEdTail({});
	EXPECT_FALSE(t.noSkillFlags);
	EXPECT_EQ(t.argsDefined, 0);
	EXPECT_TRUE(t.specialName.empty());
	EXPECT_TRUE(t.error.empty());
}

// [Doruk-Aksoy] Args fill in order, every one of them, where ours took every other and wanted a second comma after a special.
TEST(DoomEdNums, ArgsInOrder)
{
	const Tail t = ComputeDoomEdTail({ N(1), N(2), N(3), N(-4), N(5) });
	ExpectArgs(t, { 1, 2, 3, -4, 5 });
	EXPECT_EQ(t.argsDefined, 5);
	EXPECT_TRUE(t.error.empty());
	const Tail s = ComputeDoomEdTail({ W("Door_Open"), N(7), N(16) });
	EXPECT_EQ(s.specialName, "Door_Open");
	ExpectArgs(s, { 7, 16 });
	EXPECT_EQ(s.argsDefined, 5);
}

// [Doruk-Aksoy] A special without args still defines them, all zero.
TEST(DoomEdNums, SpecialWithoutArgs)
{
	const Tail t = ComputeDoomEdTail({ W("Exit_Normal") });
	EXPECT_EQ(t.specialName, "Exit_Normal");
	ExpectArgs(t, {});
	EXPECT_EQ(t.argsDefined, 5);
}

// [Doruk-Aksoy] `+` after an arg defines only the args before it, as the stock ambient sounds' `AmbientSound, 1, +`.
TEST(DoomEdNums, PlusKeepsTheMapsLaterArgs)
{
	const Tail t = ComputeDoomEdTail({ N(1), W("+") });
	ExpectArgs(t, { 1 });
	EXPECT_EQ(t.argsDefined, 1);
	EXPECT_TRUE(t.error.empty());
	EXPECT_EQ(ComputeDoomEdTail({ W("Thing_Hate"), N(1), N(2), W("+") }).argsDefined, 2);
	EXPECT_EQ(ComputeDoomEdTail({ N(1), W("+"), N(2) }).error, "Nothing may follow +");
}

// [Doruk-Aksoy] noskillflags alone leaves the args undefined; with more after it, they read as without it.
TEST(DoomEdNums, NoSkillFlags)
{
	const Tail alone = ComputeDoomEdTail({ W("NoSkillFlags") });
	EXPECT_TRUE(alone.noSkillFlags);
	EXPECT_EQ(alone.argsDefined, 0);
	const Tail more = ComputeDoomEdTail({ W("noskillflags"), W("Door_Open"), N(3) });
	EXPECT_TRUE(more.noSkillFlags);
	EXPECT_EQ(more.specialName, "Door_Open");
	ExpectArgs(more, { 3 });
	EXPECT_FALSE(ComputeDoomEdTail({ W("noskillflag") }).noSkillFlags);
	EXPECT_FALSE(ComputeDoomEdTail({ W("noskillflagsx") }).noSkillFlags);
	EXPECT_FALSE(ComputeDoomEdTail({ N(0) }).noSkillFlags);
}

// [Doruk-Aksoy] A word where an arg belongs, or a sixth arg, is an error.
TEST(DoomEdNums, Errors)
{
	EXPECT_EQ(ComputeDoomEdTail({ N(1), W("two") }).error, "Number expected, got two");
	EXPECT_EQ(ComputeDoomEdTail({ W("Door_Open"), W("x") }).error, "Number expected, got x");
	EXPECT_EQ(ComputeDoomEdTail({ N(1), N(2), N(3), N(4), N(5), N(6) }).error, "More than 5 args");
}

// [Doruk-Aksoy] A thing spawns on a skill its bits include, or on any skill when its entry is noskillflags.
TEST(DoomEdNums, SpawnsOnSkill)
{
	EXPECT_TRUE(ComputeSpawnsOnSkill(0x3, 0x2, false));
	EXPECT_FALSE(ComputeSpawnsOnSkill(0x1, 0x2, false));
	EXPECT_TRUE(ComputeSpawnsOnSkill(0x0, 0x2, true));
}

// [Doruk-Aksoy] Deathmatch and netgames keep their own filters; a singleplayer skill's SpawnMulti adds the cooperative things and SpawnMultiCoopOnly takes only them.
TEST(MapThings, GameTypeMask)
{
	EXPECT_EQ(ComputeGameTypeMask({ true, true, true, true, true }), kMtfDeathmatch);
	EXPECT_EQ(ComputeGameTypeMask({ false, true, false, true, true }), kMtfCooperative);
	EXPECT_EQ(ComputeGameTypeMask({ false, true, true, false, false }), kMtfSingle);
	EXPECT_EQ(ComputeGameTypeMask({ false, false, false, false, false }), kMtfSingle);
	EXPECT_EQ(ComputeGameTypeMask({ false, false, false, true, false }), kMtfCooperative | kMtfSingle);
	EXPECT_EQ(ComputeGameTypeMask({ false, false, false, true, true }), kMtfCooperative);
	EXPECT_EQ(ComputeGameTypeMask({ false, false, false, false, true }), kMtfCooperative);
}
