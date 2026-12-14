// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-merge/computation/configmerge_compute.h"

#include "gtest/gtest.h"

#include <initializer_list>
#include <string>

using zx::configmerge::ComputeConfigMerge;
using zx::configmerge::ConfigEntryText;
using zx::configmerge::ConfigSectionText;
using zx::configmerge::ConfigText;

namespace
{

ConfigSectionText Section(const std::string &name, std::initializer_list<ConfigEntryText> entries)
{
	ConfigSectionText section;
	section.name = name;
	section.entries = entries;
	return section;
}

// [Doruk-Aksoy] The merged section's entries as "key=value;" text, or "<none>" when the section is gone.
std::string Entries(const ConfigText &text, const std::string &name)
{
	for (const ConfigSectionText &section : text)
	{
		if (section.name == name)
		{
			std::string out;
			for (const ConfigEntryText &entry : section.entries)
				out += entry.key + "=" + entry.value + ";";
			return out;
		}
	}
	return "<none>";
}

std::string Names(const ConfigText &text)
{
	std::string out;
	for (const ConfigSectionText &section : text)
		out += section.name + ";";
	return out;
}

} // namespace

TEST(ConfigMergeCompute, AServerClosedLastKeepsTheVolumeTheClientSaved)
{
	const ConfigText base = { Section("GlobalSettings", { { "snd_sfxvolume", "0.075" } }) };
	const ConfigText theirs = { Section("GlobalSettings", { { "snd_sfxvolume", "0.5" } }) };
	EXPECT_EQ("snd_sfxvolume=0.5;", Entries(ComputeConfigMerge(base, base, theirs), "GlobalSettings"));
}

TEST(ConfigMergeCompute, ABindTheClientSavedSurvivesAServerThatNeverLoadedIt)
{
	const ConfigText base = { Section("Doom.Bindings", { { "k", "showpop 2" } }) };
	const ConfigText theirs = { Section("Doom.Bindings", { { "k", "kill" } }) };
	EXPECT_EQ("k=kill;", Entries(ComputeConfigMerge(base, base, theirs), "Doom.Bindings"));
}

TEST(ConfigMergeCompute, AValueThisRunChangedIsWritten)
{
	const ConfigText base = { Section("GlobalSettings", { { "snd_sfxvolume", "0.075" } }) };
	const ConfigText ours = { Section("GlobalSettings", { { "snd_sfxvolume", "0.5" } }) };
	EXPECT_EQ("snd_sfxvolume=0.5;", Entries(ComputeConfigMerge(base, ours, base), "GlobalSettings"));
}

TEST(ConfigMergeCompute, TwoRunsChangingDifferentKeysKeepBoth)
{
	const ConfigText base = { Section("GlobalSettings", { { "a", "1" }, { "b", "1" } }) };
	const ConfigText ours = { Section("GlobalSettings", { { "a", "2" }, { "b", "1" } }) };
	const ConfigText theirs = { Section("GlobalSettings", { { "a", "1" }, { "b", "3" } }) };
	EXPECT_EQ("a=2;b=3;", Entries(ComputeConfigMerge(base, ours, theirs), "GlobalSettings"));
}

TEST(ConfigMergeCompute, TwoRunsChangingOneKeyLeaveTheSavingRunsValue)
{
	const ConfigText base = { Section("GlobalSettings", { { "a", "1" } }) };
	const ConfigText ours = { Section("GlobalSettings", { { "a", "2" } }) };
	const ConfigText theirs = { Section("GlobalSettings", { { "a", "3" } }) };
	EXPECT_EQ("a=2;", Entries(ComputeConfigMerge(base, ours, theirs), "GlobalSettings"));
}

TEST(ConfigMergeCompute, AKeyThisRunAddedIsAppendedAfterTheDisksKeys)
{
	const ConfigText base = { Section("Doom.Bindings", { { "w", "+forward" } }) };
	const ConfigText ours = { Section("Doom.Bindings", { { "w", "+forward" }, { "k", "kill" } }) };
	const ConfigText theirs = { Section("Doom.Bindings", { { "w", "+forward" }, { "j", "+jump" } }) };
	EXPECT_EQ("w=+forward;j=+jump;k=kill;", Entries(ComputeConfigMerge(base, ours, theirs), "Doom.Bindings"));
}

TEST(ConfigMergeCompute, AKeyThisRunUnboundIsRemovedFromTheDisksSection)
{
	const ConfigText base = { Section("Doom.Bindings", { { "w", "+forward" }, { "k", "kill" } }) };
	const ConfigText ours = { Section("Doom.Bindings", { { "w", "+forward" } }) };
	const ConfigText theirs = { Section("Doom.Bindings", { { "k", "kill" }, { "w", "+forward" }, { "j", "+jump" } }) };
	EXPECT_EQ("w=+forward;j=+jump;", Entries(ComputeConfigMerge(base, ours, theirs), "Doom.Bindings"));
}

TEST(ConfigMergeCompute, AKeyThisRunUnboundThatTheDiskAlreadyLacksStaysAbsent)
{
	const ConfigText base = { Section("Doom.Bindings", { { "w", "+forward" }, { "k", "kill" } }) };
	const ConfigText ours = { Section("Doom.Bindings", { { "w", "+back" } }) };
	const ConfigText theirs = { Section("Doom.Bindings", { { "w", "+forward" } }) };
	EXPECT_EQ("w=+back;", Entries(ComputeConfigMerge(base, ours, theirs), "Doom.Bindings"));
}

TEST(ConfigMergeCompute, AKeyTheOtherRunUnboundStaysUnbound)
{
	const ConfigText base = { Section("Doom.Bindings", { { "w", "+forward" }, { "k", "kill" } }) };
	const ConfigText ours = { Section("Doom.Bindings", { { "w", "+back" }, { "k", "kill" } }) };
	const ConfigText theirs = { Section("Doom.Bindings", { { "w", "+forward" } }) };
	EXPECT_EQ("w=+back;", Entries(ComputeConfigMerge(base, ours, theirs), "Doom.Bindings"));
}

TEST(ConfigMergeCompute, ASectionThisRunAddedComesAfterTheDisksSections)
{
	const ConfigText ours = { Section("New", { { "a", "1" } }), Section("Old", { { "b", "1" } }) };
	const ConfigText theirs = { Section("Old", { { "b", "1" } }) };
	const ConfigText merged = ComputeConfigMerge(ConfigText(), ours, theirs);
	EXPECT_EQ("Old;New;", Names(merged));
	EXPECT_EQ("a=1;", Entries(merged, "New"));
}

TEST(ConfigMergeCompute, ASectionTheOtherRunAddedIsKept)
{
	const ConfigText base = { Section("Old", { { "b", "1" } }) };
	const ConfigText theirs = { Section("Old", { { "b", "1" } }), Section("Theirs", { { "c", "1" } }) };
	EXPECT_EQ("c=1;", Entries(ComputeConfigMerge(base, base, theirs), "Theirs"));
}

TEST(ConfigMergeCompute, ASectionBothRunsAddedMergesByKey)
{
	const ConfigText ours = { Section("Both", { { "a", "1" }, { "b", "1" } }) };
	const ConfigText theirs = { Section("Both", { { "b", "2" }, { "c", "2" } }) };
	EXPECT_EQ("b=1;c=2;a=1;", Entries(ComputeConfigMerge(ConfigText(), ours, theirs), "Both"));
}

TEST(ConfigMergeCompute, ASectionThisRunDeletedIsDroppedWhenTheDiskStillHasItAsLoaded)
{
	const ConfigText base = { Section("Gone", { { "a", "1" } }) };
	EXPECT_EQ("<none>", Entries(ComputeConfigMerge(base, ConfigText(), base), "Gone"));
}

TEST(ConfigMergeCompute, ASectionThisRunDeletedIsKeptWhenTheOtherRunChangedIt)
{
	const ConfigText base = { Section("Gone", { { "a", "1" } }) };
	const ConfigText theirs = { Section("Gone", { { "a", "2" } }) };
	EXPECT_EQ("a=2;", Entries(ComputeConfigMerge(base, ConfigText(), theirs), "Gone"));
}

TEST(ConfigMergeCompute, ASectionGoneFromDiskThatThisRunChangedIsWritten)
{
	const ConfigText base = { Section("Mine", { { "a", "1" } }) };
	const ConfigText ours = { Section("Mine", { { "a", "2" } }) };
	EXPECT_EQ("a=2;", Entries(ComputeConfigMerge(base, ours, ConfigText()), "Mine"));
}

TEST(ConfigMergeCompute, ASectionGoneFromDiskThatThisRunNeverTouchedStaysGone)
{
	const ConfigText base = { Section("Mine", { { "a", "1" } }) };
	EXPECT_EQ("<none>", Entries(ComputeConfigMerge(base, base, ConfigText()), "Mine"));
}

TEST(ConfigMergeCompute, RepeatedKeysTakeThisRunsWholeListWhenItChanged)
{
	const ConfigText base = { Section("fua_WadFolders", { { "Path", "A" } }) };
	const ConfigText ours = { Section("fua_WadFolders", { { "Path", "A" }, { "Path", "B" } }) };
	const ConfigText theirs = { Section("fua_WadFolders", { { "Path", "C" } }) };
	EXPECT_EQ("Path=A;Path=B;", Entries(ComputeConfigMerge(base, ours, theirs), "fua_WadFolders"));
}

TEST(ConfigMergeCompute, RepeatedKeysOnDiskAloneStillTakeThisRunsChangedList)
{
	const ConfigText base = { Section("IWADSearch.Directories", { { "Path", "A" } }) };
	const ConfigText ours = { Section("IWADSearch.Directories", { { "Path", "B" } }) };
	const ConfigText theirs = { Section("IWADSearch.Directories", { { "Path", "A" }, { "Path", "C" } }) };
	EXPECT_EQ("Path=B;", Entries(ComputeConfigMerge(base, ours, theirs), "IWADSearch.Directories"));
}

TEST(ConfigMergeCompute, RepeatedKeysLoadedAloneStillTakeThisRunsChangedList)
{
	const ConfigText base = { Section("IWADSearch.Directories", { { "Path", "A" }, { "Path", "B" } }) };
	const ConfigText ours = { Section("IWADSearch.Directories", { { "Path", "A" } }) };
	const ConfigText theirs = { Section("IWADSearch.Directories", { { "Path", "C" } }) };
	EXPECT_EQ("Path=A;", Entries(ComputeConfigMerge(base, ours, theirs), "IWADSearch.Directories"));
}

TEST(ConfigMergeCompute, RepeatedKeysThisRunNeverTouchedTakeTheDisksList)
{
	const ConfigText base = { Section("fua_WadFolders", { { "Path", "A" } }) };
	const ConfigText theirs = { Section("fua_WadFolders", { { "Path", "A" }, { "Path", "C" } }) };
	EXPECT_EQ("Path=A;Path=C;", Entries(ComputeConfigMerge(base, base, theirs), "fua_WadFolders"));
}

TEST(ConfigMergeCompute, NamesMatchIgnoringCaseAsTheConfigFindsThem)
{
	const ConfigText base = { Section("doom.bindings", { { "K", "kill" } }) };
	const ConfigText ours = { Section("Doom.Bindings", { { "k", "kill" } }) };
	const ConfigText theirs = { Section("DOOM.BINDINGS", { { "k", "+use" } }) };
	EXPECT_EQ("k=+use;", Entries(ComputeConfigMerge(base, ours, theirs), "DOOM.BINDINGS"));
}

TEST(ConfigMergeCompute, AKeyOfAnotherNameOfTheSameLengthIsNotAMatch)
{
	const ConfigText base = { Section("S", { { "ab", "1" } }) };
	const ConfigText ours = { Section("S", { { "ab", "1" }, { "ac", "2" } }) };
	EXPECT_EQ("ab=1;ac=2;", Entries(ComputeConfigMerge(base, ours, base), "S"));
}

TEST(ConfigMergeCompute, ReorderedEntriesChangeNoValue)
{
	const ConfigText base = { Section("UnknownConsoleVariables", { { "a", "1" }, { "b", "1" } }) };
	const ConfigText ours = { Section("UnknownConsoleVariables", { { "b", "1" }, { "a", "1" } }) };
	const ConfigText theirs = { Section("UnknownConsoleVariables", { { "a", "2" }, { "b", "1" } }) };
	EXPECT_EQ("a=2;b=1;", Entries(ComputeConfigMerge(base, ours, theirs), "UnknownConsoleVariables"));
}

TEST(ConfigMergeCompute, ValuesDifferingOnlyInCaseAreAChange)
{
	const ConfigText base = { Section("S", { { "name", "abc" } }) };
	const ConfigText ours = { Section("S", { { "name", "ABC" } }) };
	EXPECT_EQ("name=ABC;", Entries(ComputeConfigMerge(base, ours, base), "S"));
}

TEST(ConfigMergeCompute, NothingAnywhereMergesToNothing)
{
	EXPECT_TRUE(ComputeConfigMerge(ConfigText(), ConfigText(), ConfigText()).empty());
}
