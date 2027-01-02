// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The ini round trip, tested on the real FConfigFile rather than a model of it.
//
// Written after a value came back from the ini shorter than it went in, and every unit test around
// it passed: the pure functions were right and the seam under them was not. ReadLine is fgets, so a
// line longer than its 256-byte buffer arrived as two, the head keeping a cut-off value and the tail
// being dropped for having no '='. Nothing reported an error, and the corruption only showed up as a
// half a URL in a mirror list.

#include "gtest/gtest.h"

#include "configfile.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{

// Somewhere writable on every platform we build for: P_tmpdir is POSIX and MSVC has no such macro.
std::string TempPath(const char *name)
{
	const char *dir = std::getenv("TMPDIR");
	if (dir == NULL) dir = std::getenv("TEMP");
	if (dir == NULL) dir = std::getenv("TMP");
	if (dir == NULL) dir = ".";
	return std::string(dir) + "/" + name;
}

// [MobiusU9B] Gives config the one setting every test here writes, and points it at path.
void SetSomeCvar(FConfigFile &config, const std::string &path, const std::string &value)
{
	config.SetSection("GlobalSettings", true);
	config.SetValueForKey("some_cvar", value.c_str());
	config.ChangePathName(path.c_str());
}

// [MobiusU9B] The value some_cvar holds in the ini at path, or a marker saying why there is none.
std::string ReadSomeCvar(const std::string &path)
{
	FConfigFile in(path.c_str());
	if (!in.SetSection("GlobalSettings"))
		return "<no section>";

	const char *got = in.GetValueForKey("some_cvar");
	return got != NULL ? got : "<no key>";
}

// A config written to a temp file and read back, which is the trip a setting actually makes.
std::string RoundTrip(const std::string &value)
{
	char name[64];
	std::snprintf(name, sizeof name, "zx_cfgtest_%d.ini", (int)value.size());
	const std::string path = TempPath(name);

	{
		FConfigFile out;
		SetSomeCvar(out, path, value);
		out.WriteConfigFile();
	}

	const std::string got = ReadSomeCvar(path);
	std::remove(path.c_str());
	return got;
}

// Seven WAD mirrors: the value whose length found this, at 250 bytes plus a 21-byte key.
const char *const kMirrorList =
	"https://static.allfearthesentinel.com/wads/ https://euroboros.net/zandronum/wads/ "
	"https://static.audrealms.org/wads/ http://grandpachuck.org/files/wads/ "
	"https://wads.doomleague.org/ https://wads.firestick.games/ "
	"https://static.action.fapnow.xyz/wads/";

} // namespace

TEST(ConfigFileRoundTrip, KeepsAValueShorterThanTheReadBuffer)
{
	const std::string value(100, 'x');

	EXPECT_EQ(value, RoundTrip(value));
}

TEST(ConfigFileRoundTrip, KeepsAValueLongerThanTheReadBuffer)
{
	// The regression: 255 bytes of line survived and everything past it was lost.
	const std::string value(400, 'x');

	EXPECT_EQ(value, RoundTrip(value));
}

TEST(ConfigFileRoundTrip, KeepsTheWholeMirrorListTheEngineShips)
{
	// The exact value that broke, so shipping an eighth mirror cannot quietly cut the seventh.
	EXPECT_EQ(std::string(kMirrorList), RoundTrip(kMirrorList));
}

TEST(ConfigFileRoundTrip, KeepsAValueOnEitherSideOfTheBufferBoundary)
{
	// The key is 9 bytes plus '=', so these straddle the 256-byte line buffer exactly.
	for (size_t len = 240; len <= 260; ++len)
	{
		const std::string value(len, 'y');

		EXPECT_EQ(value, RoundTrip(value)) << "length " << len;
	}
}

TEST(ConfigFileRoundTrip, DoesNotTurnALongValueIntoASecondKey)
{
	// How the truncation showed itself in the wild: the tail of the line came back as its own entry.
	const std::string value(400, 'z');
	const std::string path = TempPath("zx_cfgtest_tail.ini");

	{
		FConfigFile out;
		SetSomeCvar(out, path, value);
		out.WriteConfigFile();
	}

	FConfigFile in(path.c_str());
	std::remove(path.c_str());
	ASSERT_TRUE(in.SetSection("GlobalSettings"));

	int entries = 0;
	const char *key;
	const char *val;
	while (in.NextInSection(key, val))
		++entries;

	EXPECT_EQ(1, entries);
}

TEST(ConfigFileWriteTo, WritesTheCopyWhereAsked)
{
	const std::string original = TempPath("zx_cfgtest_writeto_original.ini");
	const std::string copy = TempPath("zx_cfgtest_writeto_copy.ini");
	std::remove(original.c_str());

	FConfigFile config;
	SetSomeCvar(config, original, "saved");
	ASSERT_TRUE(config.WriteConfigFileTo(copy.c_str()));

	EXPECT_EQ("saved", ReadSomeCvar(copy));
	EXPECT_EQ("<no section>", ReadSomeCvar(original)) << "writing a copy must not create the original";
	std::remove(copy.c_str());
}

TEST(ConfigFileWriteTo, LeavesLaterSavesOnTheOriginalPath)
{
	// [MobiusU9B] The regression: after `writeini other.ini`, the config's own path pointed at the copy, so every later save went there.
	const std::string original = TempPath("zx_cfgtest_keep_original.ini");
	const std::string copy = TempPath("zx_cfgtest_keep_copy.ini");

	FConfigFile config;
	SetSomeCvar(config, original, "first");
	ASSERT_TRUE(config.WriteConfigFileTo(copy.c_str()));
	EXPECT_EQ(original, config.GetPathName());

	config.SetValueForKey("some_cvar", "second");
	ASSERT_TRUE(config.WriteConfigFile());

	EXPECT_EQ("second", ReadSomeCvar(original));
	EXPECT_EQ("first", ReadSomeCvar(copy));
	std::remove(original.c_str());
	std::remove(copy.c_str());
}

TEST(ConfigFileWriteTo, ReportsAPathItCannotWrite)
{
	const std::string original = TempPath("zx_cfgtest_unwritable_original.ini");

	FConfigFile config;
	SetSomeCvar(config, original, "value");

	EXPECT_FALSE(config.WriteConfigFileTo(TempPath("zx_no_such_dir/zx_cfgtest.ini").c_str()));
	EXPECT_EQ(original, config.GetPathName());
}

namespace
{

// [Doruk-Aksoy] A config at path with the volume and the bind a player had saved, as a server and its client both find it.
void SeedSharedConfig(const std::string &path)
{
	FConfigFile out;
	out.ChangePathName(path.c_str());
	out.SetSection("GlobalSettings", true);
	out.SetValueForKey("snd_sfxvolume", "0.075");
	out.SetSection("Doom.Bindings", true);
	out.SetValueForKey("k", "showpop 2");
	out.WriteConfigFile();
}

// [Doruk-Aksoy] One run of the engine on the shared file: it reads the file when it starts.
struct SharedRun
{
	FConfigFile config;

	SharedRun(const std::string &path, bool merge) : config(path.c_str())
	{
		if (merge)
			config.EnableMergeOnWrite();
	}

	void Set(const char *section, const char *key, const char *value)
	{
		config.SetSection(section, true);
		config.SetValueForKey(key, value);
	}
};

std::string ReadValue(const std::string &path, const char *section, const char *key)
{
	FConfigFile in(path.c_str());
	if (!in.SetSection(section))
		return "<no section>";
	const char *got = in.GetValueForKey(key);
	return got != NULL ? got : "<no key>";
}

std::string ReadWholeFile(const std::string &path)
{
	std::string text;
	FILE *file = std::fopen(path.c_str(), "r");
	if (file == NULL)
		return text;
	char buf[512];
	size_t got;
	while ((got = std::fread(buf, 1, sizeof buf, file)) > 0)
		text.append(buf, got);
	std::fclose(file);
	return text;
}

} // namespace

TEST(ConfigFileMerge, AServerClosedAfterItsClientKeepsTheClientsVolumeAndBind)
{
	// [Doruk-Aksoy] The report: a hosted server's exit save put back the volume and keys its client had just saved.
	const std::string path = TempPath("zx_cfgtest_merge_server.ini");
	SeedSharedConfig(path);
	SharedRun server(path, true);
	SharedRun client(path, true);

	client.Set("GlobalSettings", "snd_sfxvolume", "0.5");
	client.Set("Doom.Bindings", "k", "kill");
	ASSERT_TRUE(client.config.WriteConfigFile());
	ASSERT_TRUE(server.config.WriteConfigFile());

	EXPECT_EQ("0.5", ReadValue(path, "GlobalSettings", "snd_sfxvolume"));
	EXPECT_EQ("kill", ReadValue(path, "Doom.Bindings", "k"));
	std::remove(path.c_str());
}

TEST(ConfigFileMerge, WithoutMergeTheLastWriterPutsBackWhatItRead)
{
	// [Doruk-Aksoy] Configs other than the game's keep the old rule, the one the report fell to.
	const std::string path = TempPath("zx_cfgtest_merge_off.ini");
	SeedSharedConfig(path);
	SharedRun server(path, false);
	SharedRun client(path, false);

	client.Set("GlobalSettings", "snd_sfxvolume", "0.5");
	ASSERT_TRUE(client.config.WriteConfigFile());
	ASSERT_TRUE(server.config.WriteConfigFile());

	EXPECT_EQ("0.075", ReadValue(path, "GlobalSettings", "snd_sfxvolume"));
	std::remove(path.c_str());
}

TEST(ConfigFileMerge, AValueTheLastWriterChangedIsTheOneSaved)
{
	const std::string path = TempPath("zx_cfgtest_merge_both.ini");
	SeedSharedConfig(path);
	SharedRun first(path, true);
	SharedRun second(path, true);

	first.Set("GlobalSettings", "snd_sfxvolume", "0.5");
	ASSERT_TRUE(first.config.WriteConfigFile());
	second.Set("GlobalSettings", "snd_sfxvolume", "0.2");
	ASSERT_TRUE(second.config.WriteConfigFile());

	EXPECT_EQ("0.2", ReadValue(path, "GlobalSettings", "snd_sfxvolume"));
	std::remove(path.c_str());
}

TEST(ConfigFileMerge, ASecondSaveStillKeepsTheOtherRunsChange)
{
	// [Doruk-Aksoy] A run saves mid-game and at exit; its unchanged values must not count as changes the second time.
	const std::string path = TempPath("zx_cfgtest_merge_twice.ini");
	SeedSharedConfig(path);
	SharedRun server(path, true);
	SharedRun client(path, true);

	client.Set("GlobalSettings", "snd_sfxvolume", "0.5");
	ASSERT_TRUE(client.config.WriteConfigFile());
	ASSERT_TRUE(server.config.WriteConfigFile());
	ASSERT_TRUE(server.config.WriteConfigFile());

	EXPECT_EQ("0.5", ReadValue(path, "GlobalSettings", "snd_sfxvolume"));
	std::remove(path.c_str());
}

TEST(ConfigFileMerge, AFileDeletedSinceTheRunReadItIsWrittenWhole)
{
	const std::string path = TempPath("zx_cfgtest_merge_deleted.ini");
	SeedSharedConfig(path);
	SharedRun run(path, true);
	std::remove(path.c_str());

	ASSERT_TRUE(run.config.WriteConfigFile());

	EXPECT_EQ("0.075", ReadValue(path, "GlobalSettings", "snd_sfxvolume"));
	EXPECT_EQ("showpop 2", ReadValue(path, "Doom.Bindings", "k"));
	std::remove(path.c_str());
}

TEST(ConfigFileMerge, ACopyWrittenElsewhereTakesTheRunsSettingsAlone)
{
	// [Doruk-Aksoy] writeini <name> writes this run's settings, whatever the copy's file held before.
	const std::string path = TempPath("zx_cfgtest_merge_src.ini");
	const std::string copy = TempPath("zx_cfgtest_merge_copy.ini");
	SeedSharedConfig(path);
	{
		FConfigFile old;
		old.ChangePathName(copy.c_str());
		old.SetSection("Stale", true);
		old.SetValueForKey("a", "1");
		old.WriteConfigFile();
	}
	SharedRun run(path, true);

	ASSERT_TRUE(run.config.WriteConfigFileTo(copy.c_str()));

	EXPECT_EQ("<no section>", ReadValue(copy, "Stale", "a"));
	EXPECT_EQ("0.075", ReadValue(copy, "GlobalSettings", "snd_sfxvolume"));
	std::remove(path.c_str());
	std::remove(copy.c_str());
}

TEST(ConfigFileMerge, AMergedSaveKeepsMultiLineValuesAndSectionNotes)
{
	const std::string path = TempPath("zx_cfgtest_merge_lines.ini");
	SeedSharedConfig(path);
	SharedRun server(path, true);
	SharedRun client(path, true);

	client.Set("Doom.ConsoleAliases", "Name", "first line\nsecond line");
	ASSERT_TRUE(client.config.WriteConfigFile());
	server.config.SetSectionNote("GlobalSettings", "# Settings every game shares\n");
	ASSERT_TRUE(server.config.WriteConfigFile());

	EXPECT_EQ("first line\nsecond line", ReadValue(path, "Doom.ConsoleAliases", "Name"));
	EXPECT_NE(std::string::npos, ReadWholeFile(path).find("# Settings every game shares\n[GlobalSettings]"));
	std::remove(path.c_str());
}

// [Doruk-Aksoy] features/config-import: sections are read and replaced as text, and a config knows whether it had a file.
TEST(ConfigFileSectionText, ReplacesOneSectionAndLeavesTheOthers)
{
	FConfigFile config;
	config.SetSection("Other", true);
	config.SetValueForKey("kept", "1");
	config.SetSection("Doom.Bindings", true);
	config.SetValueForKey("x", "+old");

	config.SetSectionText({ "Doom.Bindings", { { "j", "+jump" }, { "Path", "a" }, { "Path", "b" } } });
	config.SetSectionText({ "New", { { "k", "v" } } });

	const zx::configmerge::ConfigText text = config.ToConfigText();
	ASSERT_EQ(text.size(), 3u);
	EXPECT_EQ(text[0].name, "Other");
	EXPECT_EQ(text[0].entries.size(), 1u);
	EXPECT_EQ(text[1].name, "Doom.Bindings");
	ASSERT_EQ(text[1].entries.size(), 3u);
	EXPECT_EQ(text[1].entries[0].key, "j");
	EXPECT_EQ(text[1].entries[2].value, "b");
	EXPECT_EQ(text[2].name, "New");
}

TEST(ConfigFileSectionText, KnowsWhetherItsFileExisted)
{
	const std::string path = TempPath("zx_cfgtest_existed.ini");
	std::remove(path.c_str());
	EXPECT_FALSE(FConfigFile(path.c_str()).ExistedOnDisk());
	{
		FConfigFile out;
		SetSomeCvar(out, path, "1");
		out.WriteConfigFile();
	}
	EXPECT_TRUE(FConfigFile(path.c_str()).ExistedOnDisk());
	std::remove(path.c_str());
}
