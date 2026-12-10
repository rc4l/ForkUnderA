// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>
#include <string>

#include "features/change-model/computation/changemodel_compute.h"

using namespace zx::changemodel;

namespace {

ChangeArgs Args(int modelIndex, const std::string &model, int skinIndex, const std::string &skin, int flags = 0, int generator = -1)
{
	ChangeArgs a;
	a.modelDef = "ZxBase";
	a.modelIndex = modelIndex;
	a.modelPath = "models/zx";
	a.model = model;
	a.skinIndex = skinIndex;
	a.skinPath = "skins/";
	a.skin = skin;
	a.flags = flags;
	a.generator = generator;
	return a;
}

bool Same(const FileRef &ref, const char *path, const char *name)
{
	return ref.path == path && ref.name == name;
}

ModelSpec FullSpec()
{
	ModelSpec spec;
	spec.modelDef = "ZxBase";
	spec.overrideFlags = true;
	spec.flagsSet = 64;
	spec.flagsClear = 1;
	Slot hidden;
	hidden.state = kSlotHidden;
	Slot model;
	model.state = kSlotModel;
	model.model = FileRef { "models/zx/", "cube.obj" };
	model.generator = 0;
	model.surfaceSkins.push_back(FileRef());
	model.surfaceSkins.push_back(FileRef { "skins/", "red.png" });
	spec.slots.push_back(hidden);
	spec.slots.push_back(model);
	spec.skins.push_back(FileRef { "skins/", "blue.png" });
	spec.skins.push_back(FileRef());
	return spec;
}

} // namespace

TEST(ChangeModel, APathGainsOneSlashAsUzdoomAddsIt)
{
	EXPECT_EQ(ComputeModelPath(""), "");
	EXPECT_EQ(ComputeModelPath("models/"), "models/");
	EXPECT_EQ(ComputeModelPath("models"), "models/");
}

TEST(ChangeModel, TheFirstChangeAddsItsSlotAndSkin)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "cube.obj", 0, "red.png"), true, true));
	EXPECT_EQ(spec.modelDef, "ZxBase");
	ASSERT_EQ(spec.slots.size(), 1u);
	EXPECT_EQ(spec.slots[0].state, kSlotModel);
	EXPECT_TRUE(Same(spec.slots[0].model, "models/zx/", "cube.obj"));
	EXPECT_EQ(spec.slots[0].generator, -1);
	EXPECT_TRUE(spec.slots[0].surfaceSkins.empty());
	ASSERT_EQ(spec.skins.size(), 1u);
	EXPECT_TRUE(Same(spec.skins[0], "skins/", "red.png"));
}

TEST(ChangeModel, NegativeIndicesAreSlotZero)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(-3, "cube.obj", -1, "red.png"), true, true));
	EXPECT_EQ(spec.slots.size(), 1u);
	EXPECT_EQ(spec.skins.size(), 1u);
}

TEST(ChangeModel, AnIndexPastOurSlotsOrSurfacesChangesNothing)
{
	ModelSpec spec;
	EXPECT_FALSE(ComputeChangeModel(spec, Args(kMaxSlots, "cube.obj", 0, ""), true, true));
	EXPECT_FALSE(ComputeChangeModel(spec, Args(0, "cube.obj", kMaxSlots, "red.png"), true, true));
	EXPECT_FALSE(ComputeChangeModel(spec, Args(0, "", kMaxSurfaces, "red.png", kCmdlUseSurfaceSkin), true, true));
	EXPECT_TRUE(ComputeSpecEmpty(spec));
	EXPECT_TRUE(ComputeChangeModel(spec, Args(kMaxSlots - 1, "", kMaxSurfaces - 1, "red.png", kCmdlUseSurfaceSkin), true, true));
	EXPECT_EQ(spec.slots[kMaxSlots - 1].surfaceSkins.size(), std::size_t(kMaxSurfaces));
}

TEST(ChangeModel, ANameThatWouldBreakTheSavedTextIsRefused)
{
	const char *bad[] = { "a\tb", "a\nb" };
	for (const char *b : bad)
	{
		ModelSpec spec;
		ChangeArgs a = Args(0, "cube.obj", 0, "red.png");
		ChangeArgs defName = a, path = a, model = a, skinPath = a, skin = a;
		defName.modelDef = b;
		path.modelPath = b;
		model.model = b;
		skinPath.skinPath = b;
		skin.skin = b;
		EXPECT_FALSE(ComputeChangeModel(spec, defName, true, true));
		EXPECT_FALSE(ComputeChangeModel(spec, path, true, true));
		EXPECT_FALSE(ComputeChangeModel(spec, model, true, true));
		EXPECT_FALSE(ComputeChangeModel(spec, skinPath, true, true));
		EXPECT_FALSE(ComputeChangeModel(spec, skin, true, true));
		EXPECT_TRUE(ComputeSpecEmpty(spec));
	}
}

TEST(ChangeModel, HideModelHidesTheSlotWhateverItNames)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "cube.obj", 0, "", kCmdlHideModel), true, true));
	EXPECT_EQ(spec.slots[0].state, kSlotHidden);
	EXPECT_TRUE(Same(spec.slots[0].model, "", ""));
}

TEST(ChangeModel, AModelNotNamedOrNotFoundKeepsTheFramesOwn)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "missing.obj", 0, "missing.png"), false, false));
	EXPECT_EQ(spec.slots[0].state, kSlotKeep);
	EXPECT_TRUE(Same(spec.slots[0].model, "", ""));
	EXPECT_TRUE(Same(spec.skins[0], "", ""));
	ASSERT_TRUE(ComputeChangeModel(spec, Args(1, "", 1, ""), true, true));
	EXPECT_EQ(spec.slots[1].state, kSlotKeep);
	EXPECT_TRUE(Same(spec.skins[1], "", ""));
}

TEST(ChangeModel, ASlotPastTheEndFillsTheOnesBeforeItWithKeeps)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(2, "cube.obj", 2, "red.png"), true, true));
	ASSERT_EQ(spec.slots.size(), 3u);
	EXPECT_EQ(spec.slots[0].state, kSlotKeep);
	EXPECT_EQ(spec.slots[1].generator, -1);
	EXPECT_EQ(spec.slots[2].state, kSlotModel);
	ASSERT_EQ(spec.skins.size(), 3u);
	EXPECT_TRUE(Same(spec.skins[0], "", ""));
	EXPECT_TRUE(Same(spec.skins[2], "skins/", "red.png"));
}

TEST(ChangeModel, AnExistingSlotKeepsWhatTheChangeLeavesOut)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "cube.obj", 0, "red.png", 0, 2), true, true));
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "", 0, "blue.png"), true, true));
	EXPECT_EQ(spec.slots[0].state, kSlotModel);
	EXPECT_TRUE(Same(spec.slots[0].model, "models/zx/", "cube.obj"));
	EXPECT_EQ(spec.slots[0].generator, 2);
	EXPECT_TRUE(Same(spec.skins[0], "skins/", "blue.png"));

	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "", 0, "", kCmdlHideModel, 1), true, true));
	EXPECT_EQ(spec.slots[0].state, kSlotHidden);
	EXPECT_EQ(spec.slots[0].generator, 1);
	EXPECT_TRUE(Same(spec.skins[0], "", ""));
}

TEST(ChangeModel, SurfaceSkinsGrowAndSetPerSlotAndLeaveTheSlotSkinsAlone)
{
	ModelSpec spec;
	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "cube.obj", 2, "red.png", kCmdlUseSurfaceSkin), true, true));
	ASSERT_EQ(spec.slots[0].surfaceSkins.size(), 3u);
	EXPECT_TRUE(Same(spec.slots[0].surfaceSkins[0], "", ""));
	EXPECT_TRUE(Same(spec.slots[0].surfaceSkins[2], "skins/", "red.png"));
	EXPECT_TRUE(spec.skins.empty());

	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "", 4, "blue.png", kCmdlUseSurfaceSkin), true, true));
	ASSERT_EQ(spec.slots[0].surfaceSkins.size(), 5u);
	EXPECT_TRUE(Same(spec.slots[0].surfaceSkins[4], "skins/", "blue.png"));

	ASSERT_TRUE(ComputeChangeModel(spec, Args(0, "", 0, "blue.png", kCmdlUseSurfaceSkin), true, true));
	EXPECT_EQ(spec.slots[0].surfaceSkins.size(), 5u);
	EXPECT_TRUE(Same(spec.slots[0].surfaceSkins[0], "skins/", "blue.png"));
	EXPECT_TRUE(spec.skins.empty());
}

TEST(ChangeModel, FlagsSetClearAndResetAsUzdoomOverridesThem)
{
	ModelSpec spec;
	ComputeSetModelFlag(spec, 0);
	ComputeClearModelFlag(spec, 0);
	EXPECT_TRUE(ComputeSpecEmpty(spec));

	ComputeSetModelFlag(spec, 3);
	EXPECT_TRUE(spec.overrideFlags);
	EXPECT_EQ(spec.flagsSet, 3u);
	ComputeClearModelFlag(spec, 1);
	EXPECT_EQ(spec.flagsSet, 2u);
	EXPECT_EQ(spec.flagsClear, 1u);
	ComputeSetModelFlag(spec, 1);
	EXPECT_EQ(spec.flagsSet, 3u);
	EXPECT_EQ(spec.flagsClear, 0u);

	ComputeResetModelFlags(spec);
	EXPECT_FALSE(spec.overrideFlags);
	EXPECT_EQ(spec.flagsSet, 0u);
	EXPECT_EQ(spec.flagsClear, 0u);
	EXPECT_TRUE(ComputeSpecEmpty(spec));
}

TEST(ChangeModel, ASpecIsEmptyOnlyWhenItOverridesNothing)
{
	ModelSpec spec;
	EXPECT_TRUE(ComputeSpecEmpty(spec));
	ModelSpec def = spec, slots = spec, skins = spec, flags = spec;
	def.modelDef = "ZxBase";
	slots.slots.resize(1);
	skins.skins.resize(1);
	flags.overrideFlags = true;
	EXPECT_FALSE(ComputeSpecEmpty(def));
	EXPECT_FALSE(ComputeSpecEmpty(slots));
	EXPECT_FALSE(ComputeSpecEmpty(skins));
	EXPECT_FALSE(ComputeSpecEmpty(flags));
}

TEST(ChangeModel, TheTextReadsBackToTheSameSpec)
{
	const ModelSpec spec = FullSpec();
	ModelSpec read;
	ASSERT_TRUE(ComputeSpecRead(ComputeSpecText(spec), read));
	EXPECT_EQ(read.modelDef, "ZxBase");
	EXPECT_TRUE(read.overrideFlags);
	EXPECT_EQ(read.flagsSet, 64u);
	EXPECT_EQ(read.flagsClear, 1u);
	ASSERT_EQ(read.slots.size(), 2u);
	EXPECT_EQ(read.slots[0].state, kSlotHidden);
	EXPECT_EQ(read.slots[1].state, kSlotModel);
	EXPECT_EQ(read.slots[1].generator, 0);
	EXPECT_TRUE(Same(read.slots[1].model, "models/zx/", "cube.obj"));
	ASSERT_EQ(read.slots[1].surfaceSkins.size(), 2u);
	EXPECT_TRUE(Same(read.slots[1].surfaceSkins[1], "skins/", "red.png"));
	ASSERT_EQ(read.skins.size(), 2u);
	EXPECT_TRUE(Same(read.skins[0], "skins/", "blue.png"));
	EXPECT_EQ(ComputeSpecText(read), ComputeSpecText(spec));

	ModelSpec empty;
	ASSERT_TRUE(ComputeSpecRead(ComputeSpecText(ModelSpec()), empty));
	EXPECT_TRUE(ComputeSpecEmpty(empty));
}

TEST(ChangeModel, MalformedTextIsRefusedAndLeavesTheSpecAlone)
{
	const std::string head = "ZXMDL1\nD\tZxBase\nF\t1\t2\t3\n";
	const char *bad[] = {
		"ZXMDL1\nD\t\n",
		"ZXMDL2\nD\t\nF\t0\t0\t0\n",
		"ZXMDL1\nD\t\nF\t0\t0\t0",
		"ZXMDL1\nD\na\nF\t0\t0\t0\n",
		"ZXMDL1\nX\t\nF\t0\t0\t0\n",
		"ZXMDL1\nD\t\nF\t0\t0\n",
		"ZXMDL1\nD\t\nG\t0\t0\t0\n",
		"ZXMDL1\nD\t\nF\t2\t0\t0\n",
		"ZXMDL1\nD\t\nF\t0\t-1\t0\n",
		"ZXMDL1\nD\t\nF\t0\t0\tx\n",
		"ZXMDL1\nD\t\nF\t\t0\t0\n",
	};
	for (const char *b : bad)
	{
		ModelSpec spec = FullSpec();
		EXPECT_FALSE(ComputeSpecRead(b, spec)) << b;
		EXPECT_EQ(ComputeSpecText(spec), ComputeSpecText(FullSpec()));
	}

	const char *badLines[] = {
		"S\t0\t-1\t\t\n",
		"S\t1\t-1\t\t\t0\n",
		"S\t0\t-2\t\t\t0\n",
		"S\t0\t-1\t\t\t33\n",
		"S\t0\t-1\t\t\t1\n",
		"S\t0\t-1\t\t\t0\t\t\n",
		"K\t\t\nS\t0\t-1\t\t\t0\n",
		"K\t\n",
		"K\t\t\nK\t\t\nK\t\t\nK\t\t\nK\t\t\n",
		"S\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\n",
		"Q\n",
	};
	for (const char *b : badLines)
	{
		ModelSpec spec;
		EXPECT_FALSE(ComputeSpecRead(head + b, spec)) << b;
		EXPECT_TRUE(ComputeSpecEmpty(spec));
	}

	ModelSpec most;
	EXPECT_TRUE(ComputeSpecRead(head + "S\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nS\t0\t-1\t\t\t0\nK\t\t\nK\t\t\nK\t\t\nK\t\t\n", most));
	EXPECT_EQ(most.slots.size(), std::size_t(kMaxSlots));
	EXPECT_EQ(most.skins.size(), std::size_t(kMaxSlots));
}

TEST(ChangeModel, OurFlagsMapToUzdoomsBits)
{
	EXPECT_EQ(ComputeUzdoomModelFlags(0), 0u);
	EXPECT_EQ(ComputeUzdoomModelFlags(1 | 2 | 4 | 8 | 16), 1u | 2 | 4 | 8 | 16);
	EXPECT_EQ(ComputeUzdoomModelFlags(32), (1u << 5) | (1u << 7));
	EXPECT_EQ(ComputeUzdoomModelFlags(64), 1u << 6);
	EXPECT_EQ(ComputeUzdoomModelFlags(1024), 1u << 8);
	EXPECT_EQ(ComputeUzdoomModelFlags(2048), 1u << 14);
	EXPECT_EQ(ComputeUzdoomModelFlags(8192), 1u << 10);
	EXPECT_EQ(ComputeUzdoomModelFlags(16384), 1u << 5);
	EXPECT_EQ(ComputeUzdoomModelFlags(128 | 256 | 512 | 4096), 0u);
}

TEST(ChangeModel, UzdoomsBitsMapBackToOursKeepingOursAlone)
{
	EXPECT_EQ(ComputeOurModelFlags((1u << 5) | (1u << 7), 0), 32u);
	EXPECT_EQ(ComputeOurModelFlags(1u << 5, 0), 16384u);
	EXPECT_EQ(ComputeOurModelFlags(1u << 7, 0), 0u);
	EXPECT_EQ(ComputeOurModelFlags((1u << 9) | (1u << 11), 0), 0u);
	EXPECT_EQ(ComputeOurModelFlags((1u << 8) | (1u << 14) | (1u << 10) | (1u << 6), 0), 1024u | 2048 | 8192 | 64);
	EXPECT_EQ(ComputeOurModelFlags(0, 128 | 256 | 512 | 4096 | 1 | 32), 128u | 256 | 512 | 4096);
	for (unsigned ours = 0; ours < 32768; ours++)
	{
		const unsigned plain = (ours & 32) ? (ours & ~16384u) : ours;
		ASSERT_EQ(ComputeOurModelFlags(ComputeUzdoomModelFlags(ours), ours), plain) << ours;
	}
}

TEST(ChangeModel, TheOverrideAppliesOnlyWhileItIsOn)
{
	ModelSpec spec;
	EXPECT_EQ(ComputeEffectiveModelFlags(1 | 128, spec), 1u | 128);
	ComputeSetModelFlag(spec, 1u << 6);
	ComputeClearModelFlag(spec, 1u << 0);
	EXPECT_EQ(ComputeEffectiveModelFlags(1 | 128, spec), 64u | 128);
	ComputeResetModelFlags(spec);
	EXPECT_EQ(ComputeEffectiveModelFlags(1 | 128, spec), 1u | 128);
}

TEST(ChangeModel, AFrameTakesTheSpecsModelsFramesAndSkins)
{
	static const int m[kMaxSlots] = {}, s[kMaxSlots] = {}, ss[kMaxSlots] = {};
	static const int rm = 0, rs = 0, rss = 0;
	FrameView base;
	std::memset(&base, 0, sizeof(base));
	for (int i = 0; i < kMaxSlots; i++)
	{
		base.model[i] = &m[i];
		base.skin[i] = &s[i];
		base.surface[i][5] = &ss[i];
		base.frame[i] = 10 + i;
	}
	base.frame[3] = -1;
	base.flags = 1;

	ModelSpec spec;
	spec.slots.resize(4);
	spec.slots[0].state = kSlotHidden;
	spec.slots[1].state = kSlotModel;
	spec.slots[1].generator = 3;
	spec.slots[2].generator = 0;
	spec.slots[3].generator = kMaxSlots;
	ComputeSetModelFlag(spec, 1u << 6);

	ResolvedSpec resolved;
	std::memset(&resolved, 0, sizeof(resolved));
	resolved.model[1] = &rm;
	resolved.skin[2] = &rs;
	resolved.surface[1][5] = &rss;

	FrameView out;
	ComputeOverrideFrame(base, spec, resolved, out);
	EXPECT_EQ(out.model[0], nullptr);
	EXPECT_EQ(out.model[1], &rm);
	EXPECT_EQ(out.model[2], &m[2]);
	EXPECT_EQ(out.frame[0], 10);
	EXPECT_EQ(out.frame[1], 11);
	EXPECT_EQ(out.frame[2], 10);
	EXPECT_EQ(out.frame[3], -1);
	EXPECT_EQ(out.skin[1], &s[1]);
	EXPECT_EQ(out.skin[2], &rs);
	EXPECT_EQ(out.surface[1][5], &rss);
	EXPECT_EQ(out.surface[2][5], &ss[2]);
	EXPECT_EQ(out.flags, 1u | 64);

	ModelSpec none;
	std::memset(&resolved, 0, sizeof(resolved));
	ComputeOverrideFrame(base, none, resolved, out);
	EXPECT_EQ(std::memcmp(&out, &base, sizeof(out)), 0);
}
