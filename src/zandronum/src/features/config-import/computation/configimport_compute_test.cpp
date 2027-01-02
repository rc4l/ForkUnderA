// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-import/computation/configimport_compute.h"

#include "gtest/gtest.h"

#include <map>
#include <string>
#include <vector>

using namespace zx::configimport;
using zx::configmerge::ConfigEntryText;

namespace
{

typedef std::vector<std::string> Names;

// [Doruk-Aksoy] The settings the tests' engine has, each by the name it is looked up under.
const std::map<std::string, SettingInfo> kOurs = {
	{ "mouse_sensitivity", { "mouse_sensitivity", SettingHome::Global, "1" } },
	{ "m_pitch", { "m_pitch", SettingHome::Global, "1" } },
	{ "m_noprescale", { "m_noprescale", SettingHome::Global, "false" } },
	{ "snd_sfxvolume", { "snd_sfxvolume", SettingHome::Global, "1" } },
	{ "snd_musicvolume", { "snd_musicvolume", SettingHome::Global, "0.5" } },
	{ "snd_channels", { "snd_channels", SettingHome::Global, "128" } },
	{ "fullscreen", { "fullscreen", SettingHome::Global, "true" } },
	{ "vid_defwidth", { "vid_defwidth", SettingHome::Global, "640" } },
	{ "vid_defheight", { "vid_defheight", SettingHome::Global, "480" } },
	{ "vid_backend", { "vid_backend", SettingHome::Global, "1" } },
	{ "vid_renderer", { "vid_renderer", SettingHome::Global, "1" } },
	{ "gl_texture_filter", { "r_texture_filter", SettingHome::Global, "0" } },
	{ "gl_texture_hqresize", { "r_texture_hqresize", SettingHome::Global, "0" } },
	{ "gl_lightmode", { "r_lightmode", SettingHome::Console, "8" } },
	{ "gl_fuzztype", { "r_fuzztype", SettingHome::Console, "0" } },
	{ "freelook", { "freelook", SettingHome::Console, "true" } },
	{ "crosshair", { "crosshair", SettingHome::Console, "0" } },
	{ "fluid_patchset", { "fluid_patchset", SettingHome::Global, "bundled" } },
	{ "sv_cheats", { "sv_cheats", SettingHome::None, "false" } },
	{ "secret", { "secret", SettingHome::None, "" } },
	{ "name", { "name", SettingHome::Player, "Player" } },
	{ "in_mouse", { "in_mouse", SettingHome::Global, "0" } },
	{ "cl_clientflags", { "cl_clientflags", SettingHome::Player, "1" } },
};

ImportOptions Options()
{
	ImportOptions options;
	options.includeUntouched = false;
	options.windows = true;
	options.carried = false;
	options.game = "Doom";
	options.lookup = [](const std::string &name, SettingInfo &info)
	{
		const auto found = kOurs.find(name);
		if (found != kOurs.end()) info = found->second;
		return found != kOurs.end();
	};
	options.folderExists = [](const std::string &folder) { return folder.find("gone") == std::string::npos; };
	return options;
}

const ImportSource kZandronum = { SourceKind::Zandronum, 210 };
const ImportSource kUZDoom = { SourceKind::GZDoom, 234 };

// [Doruk-Aksoy] One planned section as "key=value;" text, or "<none>" when the import leaves it alone.
std::string Section(const ImportPlan &plan, const std::string &name)
{
	for (const ConfigSectionText &section : plan.sections)
	{
		if (section.name != name) continue;
		std::string out;
		for (const ConfigEntryText &entry : section.entries) out += entry.key + "=" + entry.value + ";";
		return out;
	}
	return "<none>";
}

ImportPlan Global(const ImportSource &from, const std::vector<ConfigEntryText> &entries, const ImportOptions &options = Options())
{
	return ComputeImportPlan({ { "GlobalSettings", entries } }, from, {}, options);
}

ImportPlan Console(const ImportSource &from, const std::vector<ConfigEntryText> &entries, const ImportOptions &options = Options())
{
	return ComputeImportPlan({ { "Doom.ConsoleVariables", entries } }, from, {}, options);
}

} // namespace

TEST(ConfigImportSource, KnowsThePortByItsMarkersThenItsName)
{
	const ConfigText zan = { { "LastRun", { { "Version", "210" }, { "Version-ZANDRONUM", "181" } } }, { "Doom.Bindings", {} } };
	EXPECT_EQ(ComputeImportSource(zan, "", "my.ini").kind, SourceKind::Zandronum);
	EXPECT_EQ(ComputeImportSource(zan, "", "my.ini").version, 210);
	const ConfigText bare = { { "Doom.ConsoleVariables", {} } };
	EXPECT_EQ(ComputeImportSource(bare, "", "Zandronum-Ann.ini").kind, SourceKind::Zandronum);
	EXPECT_EQ(ComputeImportSource(bare, "", "uzdoom.ini").kind, SourceKind::GZDoom);
	EXPECT_EQ(ComputeImportSource(bare, "", "uzdoom.ini").version, 0);
}

TEST(ConfigImportSource, RefusesOurOwnIniAndFilesThatAreNone)
{
	EXPECT_EQ(ComputeImportSource({ { "LastRun", { { "Version-fua", "8" } } }, { "Doom.Bindings", {} } }, "", "x.ini").kind, SourceKind::Own);
	EXPECT_EQ(ComputeImportSource({ { "LastRun", { { "Other", "1" } } } }, "", "zandronum.ini").kind, SourceKind::Unknown);
	EXPECT_EQ(ComputeImportSource({}, "", "zandronum.ini").kind, SourceKind::Unknown);
}

TEST(ConfigImportValue, ComparesNumbersBooleansAndText)
{
	EXPECT_TRUE(ComputeSameSettingValue("0.5", "0.500000"));
	EXPECT_TRUE(ComputeSameSettingValue("true", "1"));
	EXPECT_TRUE(ComputeSameSettingValue("False", "0"));
	EXPECT_TRUE(ComputeSameSettingValue("Ann", "ann"));
	EXPECT_FALSE(ComputeSameSettingValue("1", "2"));
	EXPECT_FALSE(ComputeSameSettingValue("2", "1"));
	EXPECT_FALSE(ComputeSameSettingValue("1", "Ann"));
	EXPECT_FALSE(ComputeSameSettingValue("", "0"));
	EXPECT_FALSE(ComputeSameSettingValue("1x", "1"));
}

TEST(ConfigImport, PutsEachSettingInOurOwnSectionUnderOurOwnName)
{
	const ConfigText source = {
		{ "GlobalSettings", { { "freelook", "false" }, { "mouse_sensitivity", "2.5" } } },
		{ "Doom.Player", { { "name", "Ann" } } },
		{ "Doom.ConsoleVariables", { { "gl_lightmode", "2" } } },
		{ "Heretic.ConsoleVariables", { { "crosshair", "3" } } },
	};
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, {}, Options());
	EXPECT_EQ(Section(plan, "GlobalSettings"), "mouse_sensitivity=2.5;");
	EXPECT_EQ(Section(plan, "Doom.Player"), "name=Ann;");
	EXPECT_EQ(Section(plan, "Doom.ConsoleVariables"), "freelook=false;r_lightmode=2;");
	EXPECT_EQ(Section(plan, "Heretic.ConsoleVariables"), "freelook=false;crosshair=3;");
	EXPECT_EQ(plan.settings.size(), 5u);
}

TEST(ConfigImport, OneValueForEveryGameComesFromTheGameBeingPlayed)
{
	const ConfigText source = {
		{ "Heretic.ConsoleVariables", { { "mouse_sensitivity", "3" } } },
		{ "Doom.ConsoleVariables", { { "mouse_sensitivity", "2" } } },
	};
	EXPECT_EQ(Section(ComputeImportPlan(source, kZandronum, {}, Options()), "GlobalSettings"), "mouse_sensitivity=2;");
	ImportOptions hexen = Options();
	hexen.game = "Hexen";
	EXPECT_EQ(Section(ComputeImportPlan(source, kZandronum, {}, hexen), "GlobalSettings"), "mouse_sensitivity=3;");
}

TEST(ConfigImport, AKnownSectionOutranksTheUnknownOne)
{
	const ConfigText source = {
		{ "GlobalSettings.Unknown", { { "mouse_sensitivity", "9" } } },
		{ "GlobalSettings", { { "mouse_sensitivity", "2" } } },
		{ "Doom.UnknownConsoleVariables", { { "crosshair", "4" } } },
	};
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, {}, Options());
	EXPECT_EQ(Section(plan, "GlobalSettings"), "mouse_sensitivity=2;");
	EXPECT_EQ(Section(plan, "Doom.ConsoleVariables"), "crosshair=4;");
}

TEST(ConfigImport, KeepsOurOtherSettingsAndCountsOnlyWhatChanges)
{
	const ConfigText current = { { "GlobalSettings", { { "cl_fua_mine", "1" }, { "mouse_sensitivity", "2" } } } };
	const ConfigText source = { { "GlobalSettings", { { "mouse_sensitivity", "2.0" }, { "snd_sfxvolume", "0.3" }, { "fullscreen", "1" } } } };
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, current, Options());
	EXPECT_EQ(Section(plan, "GlobalSettings"), "cl_fua_mine=1;mouse_sensitivity=2;snd_sfxvolume=0.3;");
	ASSERT_EQ(plan.settings.size(), 1u);
	EXPECT_EQ(plan.settings[0].name, "snd_sfxvolume");
}

TEST(ConfigImport, LeavesOutWhatHasNoUseHere)
{
	const ImportPlan plan = Global(kZandronum, { { "vid_renderer", "0" }, { "sv_cheats", "1" }, { "botdebug_x", "1" }, { "secret", "x" }, { "no_such", "1" } });
	EXPECT_TRUE(plan.sections.empty());
	EXPECT_EQ(plan.unavailable, 5u);
}

TEST(ConfigImport, ANameHoldingAnotherKindOfValueIsLeftOutForThatPortOnly)
{
	ImportOptions options = Options();
	options.lookup = [](const std::string &name, SettingInfo &info)
	{
		info = { name, SettingHome::Global, "9" };
		return true;
	};
	EXPECT_EQ(Global(kUZDoom, { { "crosshairscale", "0.5" } }, options).unavailable, 1u);
	EXPECT_EQ(Section(Global(kZandronum, { { "crosshairscale", "1" } }, options), "GlobalSettings"), "crosshairscale=1;");
}

TEST(ConfigImport, AFileSettingNeedsAFullPath)
{
	EXPECT_EQ(Global(kZandronum, { { "fluid_patchset", "zandronum" } }).unavailable, 1u);
	EXPECT_EQ(Global(kZandronum, { { "fluid_patchset", "" } }).unavailable, 1u);
	EXPECT_EQ(Global(kZandronum, { { "fluid_patchset", "C:rel.sf2" } }).unavailable, 1u);
	for (const char *path : { "C:/sf/my.sf2", "C:\\sf\\my.sf2", "/usr/my.sf2", "\\\\nas\\my.sf2" })
		EXPECT_EQ(Section(Global(kZandronum, { { "fluid_patchset", path } }), "GlobalSettings"), std::string("fluid_patchset=") + path + ";");
}

TEST(ConfigImport, AnUntouchedOldDefaultStaysOutUnlessAskedFor)
{
	const std::vector<ConfigEntryText> entries = { { "snd_channels", "32" } };
	const ImportPlan plan = Global(kZandronum, entries);
	EXPECT_TRUE(plan.sections.empty());
	EXPECT_EQ(plan.untouched, Names{ "snd_channels" });
	ImportOptions all = Options();
	all.includeUntouched = true;
	EXPECT_EQ(Section(Global(kZandronum, entries, all), "GlobalSettings"), "snd_channels=32;");
	EXPECT_EQ(Section(Global(kZandronum, { { "snd_channels", "64" } }), "GlobalSettings"), "snd_channels=64;");
}

TEST(ConfigImport, AnUntouchedDefaultOfSeveralGamesIsNamedOnce)
{
	const ConfigText source = { { "Doom.ConsoleVariables", { { "gl_lightmode", "3" } } }, { "Hexen.ConsoleVariables", { { "gl_lightmode", "3" } } } };
	EXPECT_EQ(ComputeImportPlan(source, kZandronum, {}, Options()).untouched, Names{ "r_lightmode" });
}

TEST(ConfigImportMouse, KeepsEachAxisSpeedOnWindows)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_x", "3" }, { "m_sensitivity_y", "1.5" }, { "m_pitch", "2" } }), "GlobalSettings"), "mouse_sensitivity=1.5;m_pitch=2;");
}

TEST(ConfigImportMouse, KeepsEachAxisSpeedElsewhere)
{
	ImportOptions options = Options();
	options.windows = false;
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_x", "3" }, { "m_sensitivity_y", "2" } }, options), "GlobalSettings"), "mouse_sensitivity=2;m_pitch=0.5;");
}

TEST(ConfigImportMouse, AnOlderGZDoomCountedTurningTwice)
{
	EXPECT_EQ(Section(Global({ SourceKind::GZDoom, 222 }, { { "m_sensitivity_x", "8" }, { "m_sensitivity_y", "2" } }), "GlobalSettings"), "mouse_sensitivity=2;");
	EXPECT_EQ(Section(Global({ SourceKind::GZDoom, 0 }, { { "m_sensitivity_x", "8" }, { "m_sensitivity_y", "4" } }), "GlobalSettings"), "mouse_sensitivity=4;");
}

TEST(ConfigImportMouse, LeavesOursAloneWithoutAChange)
{
	EXPECT_TRUE(Global(kUZDoom, { { "m_sensitivity_x", "2" }, { "m_sensitivity_y", "2" }, { "mouse_sensitivity", "7" } }).sections.empty());
	EXPECT_TRUE(Global(kUZDoom, { { "m_sensitivity_x", "0" }, { "m_sensitivity_y", "2" } }).sections.empty());
}

TEST(ConfigImportVolume, TheMasterVolumeGoesIntoTheOtherTwo)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "snd_mastervolume", "0.8" }, { "snd_sfxvolume", "0.5" }, { "snd_musicvolume", "0.25" } }), "GlobalSettings"), "snd_sfxvolume=0.4;snd_musicvolume=0.2;");
	EXPECT_EQ(Section(Global(kUZDoom, { { "snd_mastervolume", "0.25" } }), "GlobalSettings"), "snd_sfxvolume=0.25;snd_musicvolume=0.25;");
	EXPECT_TRUE(Global(kUZDoom, { { "snd_mastervolume", "0.5" }, { "snd_sfxvolume", "1" }, { "snd_musicvolume", "1" } }).sections.empty());
	EXPECT_EQ(Section(Global(kUZDoom, { { "snd_sfxvolume", "0.7" } }), "GlobalSettings"), "snd_sfxvolume=0.7;");
}

TEST(ConfigImportVideo, AWindowBringsItsSizeAndAFullScreenNone)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "vid_fullscreen", "false" }, { "win_w", "1280" }, { "win_h", "720" }, { "vid_defwidth", "320" } }), "GlobalSettings"), "fullscreen=0;vid_defwidth=1280;vid_defheight=720;");
	EXPECT_TRUE(Global(kUZDoom, { { "vid_fullscreen", "true" }, { "win_w", "1280" }, { "win_h", "720" }, { "vid_defwidth", "320" } }).sections.empty());
	EXPECT_EQ(Section(Global(kUZDoom, { { "vid_fullscreen", "false" }, { "win_w", "1280" } }), "GlobalSettings"), "fullscreen=0;");
	EXPECT_EQ(Section(Global(kUZDoom, { { "vid_fullscreen", "false" } }), "GlobalSettings"), "fullscreen=0;");
	EXPECT_EQ(Section(Global(kZandronum, { { "vid_defwidth", "1920" }, { "vid_defheight", "1080" } }), "GlobalSettings"), "vid_defwidth=1920;vid_defheight=1080;");
}

TEST(ConfigImportVideo, TheRendererKeepsItsMeaning)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "vid_preferbackend", "0" } }), "GlobalSettings"), "vid_backend=3;");
	EXPECT_EQ(Section(Global(kUZDoom, { { "vid_preferbackend", "2" } }), "GlobalSettings"), "vid_backend=3;");
	EXPECT_TRUE(Global(kUZDoom, { { "vid_preferbackend", "1" } }).sections.empty());
}

TEST(ConfigImportVideo, TheUpscalerIsOneNumberHere)
{
	const auto with = [](const char *mode, const char *factor)
	{
		return Section(Global(kUZDoom, { { "gl_texture_hqresizemode", mode }, { "gl_texture_hqresizemult", factor } }), "GlobalSettings");
	};
	EXPECT_EQ(with("1", "2"), "r_texture_hqresize=1;");
	EXPECT_EQ(with("2", "4"), "r_texture_hqresize=6;");
	EXPECT_EQ(with("3", "3"), "r_texture_hqresize=5;");
	EXPECT_EQ(with("0", "4"), "<none>");
	EXPECT_EQ(with("1", "1"), "<none>");
	EXPECT_EQ(with("1", "6"), "<none>");
	EXPECT_EQ(with("4", "2"), "<none>");
	EXPECT_EQ(with("-1", "2"), "<none>");
}

TEST(ConfigImportVideo, LightModesFollowTheVersionsNumbering)
{
	EXPECT_EQ(Section(Console(kUZDoom, { { "gl_lightmode", "0" } }), "Doom.ConsoleVariables"), "r_lightmode=2;");
	EXPECT_EQ(Section(Console(kUZDoom, { { "gl_lightmode", "2" } }), "Doom.ConsoleVariables"), "r_lightmode=16;");
	EXPECT_EQ(Section(Console(kUZDoom, { { "gl_lightmode", "1" } }), "Doom.ConsoleVariables"), "<none>");
	EXPECT_EQ(Section(Console({ SourceKind::GZDoom, 0 }, { { "gl_lightmode", "2" } }), "Doom.ConsoleVariables"), "r_lightmode=16;");
	EXPECT_EQ(Section(Console({ SourceKind::GZDoom, 222 }, { { "gl_lightmode", "3" } }), "Doom.ConsoleVariables"), "r_lightmode=3;");
}

TEST(ConfigImportVideo, ValuesPastOursTakeTheNearestOrStayOut)
{
	ImportOptions all = Options();
	all.includeUntouched = true;
	EXPECT_EQ(Section(Global(kUZDoom, { { "gl_texture_filter", "6" } }, all), "GlobalSettings"), "r_texture_filter=5;");
	EXPECT_EQ(Global(kUZDoom, { { "gl_texture_filter", "6" } }).untouched, Names{ "r_texture_filter" });
	EXPECT_EQ(Section(Global(kUZDoom, { { "gl_texture_filter", "4" } }), "GlobalSettings"), "r_texture_filter=4;");
	EXPECT_TRUE(Console(kUZDoom, { { "gl_fuzztype", "8" } }).sections.empty());
	EXPECT_EQ(Section(Console(kUZDoom, { { "gl_fuzztype", "3" } }), "Doom.ConsoleVariables"), "r_fuzztype=3;");
}

TEST(ConfigImportKeys, TheOldKeysReplaceOursButForOurOwnCommandsOnFreeKeys)
{
	const ConfigText source = { { "Doom.Bindings", { { "w", "+forward" }, { "Key_200", "+use" }, { ",", "+speed" } } }, { "Doom.DoubleBindings", {} } };
	const ConfigText current = { { "Doom.Bindings", { { "W", "fua_clip" }, { ",", "fua_clip" }, { "k", "fua_clip" }, { "z", "+zoom" } } } };
	const ImportPlan plan = ComputeImportPlan(source, kUZDoom, current, Options());
	EXPECT_EQ(Section(plan, "Doom.Bindings"), "w=+forward;#200=+use;,=+speed;k=fua_clip;");
	EXPECT_EQ(Section(plan, "Doom.DoubleBindings"), "<none>");
	EXPECT_EQ(plan.keys, 3u);
}

TEST(ConfigImportKeys, AModsKeysComeWithoutTheModLoaded)
{
	const ConfigText source = {
		{ "Doom.DNDKEYS.Bindings", { { "f", "+dnd_cast" } } }, { "Doom.DNDKEYS.DoubleBindings", { { "g", "dnd_menu" } } }, { "Doom.Other.Bindings", {} },
	};
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, {}, Options());
	EXPECT_EQ(Section(plan, "Doom.DNDKEYS.Bindings"), "f=+dnd_cast;");
	EXPECT_EQ(Section(plan, "Doom.DNDKEYS.DoubleBindings"), "g=dnd_menu;");
	EXPECT_EQ(plan.modKeySections, Names{ "DNDKEYS" });
}

TEST(ConfigImportMods, ModSettingsAndWeaponOrderJoinOurs)
{
	const ConfigText source = {
		{ "Doom.Player.Mod", { { "dnd_color", "3" } } }, { "Doom.LocalServerInfo.Mod", { { "dnd_hard", "1" } } },
		{ "Doom.NetServerInfo.Mod", { { "dnd_net", "1" } } }, { "Doom.PreferredWeaponOrder", { { "BFG9000", "5" } } },
		{ "Doom.LocalServerInfo", { { "dmflags", "4" } } }, { ".Odd", { { "a", "b" } } }, { "Loose", { { "a", "b" } } },
	};
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, { { "Doom.Player.Mod", { { "other", "1" }, { "dnd_color", "1" } } } }, Options());
	EXPECT_EQ(Section(plan, "Doom.Player.Mod"), "other=1;dnd_color=3;");
	EXPECT_EQ(Section(plan, "Doom.LocalServerInfo.Mod"), "dnd_hard=1;");
	EXPECT_EQ(Section(plan, "Doom.PreferredWeaponOrder"), "BFG9000=5;");
	EXPECT_EQ(plan.sections.size(), 3u);
	EXPECT_EQ(plan.modSettings, 2u);
}

TEST(ConfigImportAliases, JoinOursByName)
{
	const ConfigText source = { { "Doom.ConsoleAliases", { { "Command", "lost" }, { "Name", "zoom" }, { "Command", "fov 40" }, { "Name", "new" }, { "Command", "say hi" }, { "Other", "x" } } } };
	const ConfigText current = { { "Doom.ConsoleAliases", { { "Name", "mine" }, { "Command", "quit" }, { "Name", "Zoom" }, { "Command", "fov 20" } } } };
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, current, Options());
	EXPECT_EQ(Section(plan, "Doom.ConsoleAliases"), "Name=mine;Command=quit;Name=Zoom;Command=fov 40;Name=new;Command=say hi;");
	EXPECT_EQ(plan.aliases, 2u);
	EXPECT_TRUE(ComputeImportPlan({ { "Doom.ConsoleAliases", {} } }, kZandronum, {}, Options()).sections.empty());
}

TEST(ConfigImportFolders, TakesFoldersThatExistAndAreNotListed)
{
	ImportOptions options = Options();
	options.sourceFolder = "C:/Zan";
	const ConfigText source = {
		{ "IWADSearch.Directories", { { "Path", "." }, { "Path", "$PROGDIR" }, { "Path", "$PROGDIR\\wads" }, { "Path", "D:\\Wads\\" }, { "Path", "D:/gone" }, { "Path", "$HOME" }, { "Other", "D:/x" } } },
		{ "FileSearch.Directories", { { "Path", "D:/Wads" } } },
	};
	const ConfigText current = { { "IWADSearch.Directories", { { "Path", "$PROGDIR" }, { "Path", "c:/zan" } } } };
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, current, options);
	EXPECT_EQ(Section(plan, "IWADSearch.Directories"), "Path=$PROGDIR;Path=c:/zan;Path=C:/Zan/wads;Path=D:/Wads;");
	EXPECT_EQ(Section(plan, "FileSearch.Directories"), "Path=D:/Wads;");
	EXPECT_EQ(plan.folders, (Names{ "C:/Zan/wads", "D:/Wads" }));
}

TEST(ConfigImportFolders, AnUnknownProgramFolderIsLeftOutAndCaseCountsElsewhere)
{
	ImportOptions options = Options();
	options.windows = false;
	const ConfigText source = { { "IWADSearch.Directories", { { "Path", "$PROGDIR" }, { "Path", "/wads" }, { "Path", "/Doom" } } } };
	const ConfigText current = { { "IWADSearch.Directories", { { "Path", "/Wads" }, { "Path", "/Doom" } } } };
	EXPECT_EQ(Section(ComputeImportPlan(source, kUZDoom, current, options), "IWADSearch.Directories"), "Path=/Wads;Path=/Doom;Path=/wads;");
}

TEST(ConfigImportText, SaysWhatComesOverAndWhatStaysOut)
{
	ImportPlan plan;
	EXPECT_EQ(ComputeImportSummary(plan), "nothing");
	EXPECT_EQ(ComputeImportReview(plan), Names{ "Brings nothing" });
	plan.settings.resize(1);
	plan.keys = 61;
	plan.modSettings = 1;
	plan.aliases = 2;
	plan.folders = { "a" };
	plan.modKeySections = { "A", "B", "C", "D" };
	plan.unavailable = 12;
	plan.untouched = { "x", "y" };
	EXPECT_EQ(ComputeImportSummary(plan), "1 setting, 61 keys, 1 mod setting, 2 aliases, 1 folder");
	EXPECT_EQ(ComputeImportReview(plan), (Names{ "Brings 1 setting, 61 keys, 1 mod setting, 2 aliases, 1 folder", "Mod keys: A, B, C and 1 more",
		"Left out, no use here: 12", "Left out, never changed there: 2" }));
}

TEST(ConfigImport, AnUntouchedDefaultThatIsOursTooIsNoLoss)
{
	ImportOptions options = Options();
	options.lookup = [](const std::string &name, SettingInfo &info)
	{
		info = { name, SettingHome::Global, "32" };
		return true;
	};
	EXPECT_TRUE(Global(kZandronum, { { "snd_channels", "32" } }, options).untouched.empty());
}

TEST(ConfigImport, EachGameKeepsItsOwnValueAndTheSettingCountsOnce)
{
	const ConfigText source = {
		{ "Doom.ConsoleVariables", { { "crosshair", "2" }, { "gl_fuzztype", "8" } } },
		{ "Hexen.ConsoleVariables", { { "crosshair", "3" }, { "gl_fuzztype", "4" } } },
		{ "Doom.Player", { { "name", "Ann" } } },
	};
	const ImportPlan plan = ComputeImportPlan(source, kUZDoom, {}, Options());
	EXPECT_EQ(Section(plan, "Doom.ConsoleVariables"), "crosshair=2;");
	EXPECT_EQ(Section(plan, "Hexen.ConsoleVariables"), "crosshair=3;r_fuzztype=4;");
	EXPECT_EQ(plan.settings.size(), 3u);
}

TEST(ConfigImportMouse, OneChangedAxisBringsBoth)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_x", "2" }, { "m_sensitivity_y", "3" } }), "GlobalSettings"), "m_pitch=3;");
}

TEST(ConfigImportMouse, AnUnreadableValueCountsAsTheOldDefault)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_x", "fast" }, { "m_sensitivity_y", "3" } }), "GlobalSettings"), "m_pitch=3;");
}

TEST(ConfigImportVolume, AnUntouchedMasterAloneBringsNothingAndAChangedSoundBoth)
{
	EXPECT_TRUE(Global(kUZDoom, { { "snd_mastervolume", "0.5" } }).sections.empty());
	EXPECT_EQ(Section(Global(kUZDoom, { { "snd_mastervolume", "0.5" }, { "snd_sfxvolume", "0.6" } }), "GlobalSettings"), "snd_sfxvolume=0.3;");
}

TEST(ConfigImportSource, OneGameSectionIsEnough)
{
	EXPECT_EQ(ComputeImportSource({ { "Doom.ConsoleVariables", {} }, { "Doom.Player", {} } }, "", "x.ini").kind, SourceKind::GZDoom);
}

TEST(ConfigImportSource, TheFirstLineNamesTheWriter)
{
	const auto kind = [](const std::string &writer) { return ComputeImportSource({}, "# This file was generated by " + writer, "").kind; };
	EXPECT_EQ(kind("ForkUnderA v0.3.2 on Mon Dec 28"), SourceKind::Own);
	EXPECT_EQ(kind("Zandronum 3.1 on Mon Dec 28"), SourceKind::Zandronum);
	EXPECT_EQ(kind("UZDoom 5.0.1 on 2026-09-15"), SourceKind::GZDoom);
	EXPECT_EQ(kind("gzdoom g4.3.3 on 2026-08-04"), SourceKind::GZDoom);
	EXPECT_EQ(kind("Notepad"), SourceKind::Unknown);
}

TEST(ConfigImportSource, WithoutANameOnlyItsVersionsCount)
{
	const ConfigText keys = { { "Doom.Bindings", { { "e", "kick" } } } };
	EXPECT_EQ(ComputeImportSource(keys, "", "").kind, SourceKind::Unknown);
	EXPECT_EQ(ComputeImportSource({ { "LastRun", { { "Version", "219" } } } }, "", "").kind, SourceKind::GZDoom);
	EXPECT_EQ(ComputeImportSource({ { "LastRun", { { "Version", "211" }, { "Version-FORKUNDERA", "180" } } } }, "", "").kind, SourceKind::Own);
}

TEST(ConfigImportMouse, OneAxisAloneTakesTheOldDefaultForTheOther)
{
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_x", "4" } }), "GlobalSettings"), "mouse_sensitivity=2;");
	EXPECT_EQ(Section(Global(kUZDoom, { { "m_sensitivity_y", "3" } }), "GlobalSettings"), "m_pitch=3;");
	EXPECT_TRUE(Global(kUZDoom, { { "m_sensitivity_y", "2" } }).sections.empty());
	EXPECT_TRUE(Global(kUZDoom, { { "m_sensitivity_x", "2" } }).sections.empty());
}

TEST(ConfigImportMouse, AWindowsIniTurnsAsFarElsewhere)
{
	ImportOptions options = Options();
	options.windows = false;
	const std::vector<ConfigEntryText> entries = { { "in_mouse", "1" }, { "mouse_sensitivity", "1.5" } };
	EXPECT_EQ(Section(Global(kZandronum, entries, options), "GlobalSettings"), "mouse_sensitivity=2;m_pitch=0.375;");
	EXPECT_EQ(Section(Global({ SourceKind::GZDoom, 219 }, entries, options), "GlobalSettings"), "mouse_sensitivity=2;m_pitch=0.375;");
	EXPECT_EQ(Section(Global(kZandronum, entries), "GlobalSettings"), "in_mouse=1;mouse_sensitivity=1.5;");
	EXPECT_EQ(Section(Global(kZandronum, { { "in_mouse", "1" }, { "mouse_sensitivity", "1.5" }, { "m_noprescale", "1" } }, options), "GlobalSettings"), "mouse_sensitivity=1.5;m_noprescale=1;");
}

TEST(ConfigImportMouse, OurOwnWindowsIniIsMovedOnce)
{
	ConfigSectionText global = { "GlobalSettings", { { "in_mouse", "0" }, { "vid_renderer", "3" }, { "mouse_sensitivity", "1.5" } } };
	EXPECT_TRUE(ComputeMovedMouse(global));
	const ImportPlan moved = { { global }, {}, {}, {}, {} };
	EXPECT_EQ(Section(moved, "GlobalSettings"), "vid_renderer=3;mouse_sensitivity=2;m_pitch=0.375;m_noprescale=0;");
	EXPECT_FALSE(ComputeMovedMouse(global));
}

TEST(ConfigImportCarried, LeavesWhatBelongsToTheOtherComputer)
{
	ImportOptions options = Options();
	options.carried = true;
	const ConfigText source = {
		{ "GlobalSettings", { { "vid_defwidth", "1920" }, { "fullscreen", "false" }, { "gl_texture_filter", "4" }, { "snd_channels", "64" }, { "snd_musicvolume", "0.2" }, { "snd_sfxvolume", "0.3" } } },
		{ "Doom.Player", { { "name", "Ann" }, { "cl_clientflags", "3" } } },
		{ "Doom.Bindings", { { "e", "+use" } } },
	};
	const ImportPlan plan = ComputeImportPlan(source, kZandronum, {}, options);
	EXPECT_EQ(Section(plan, "GlobalSettings"), "snd_musicvolume=0.2;snd_sfxvolume=0.3;");
	EXPECT_EQ(Section(plan, "Doom.Player"), "name=Ann;");
	EXPECT_EQ(Section(plan, "Doom.Bindings"), "e=+use;");
	EXPECT_EQ(plan.unavailable, 5u);
}

TEST(ConfigImportKeys, AKeyTheOldPortLeftFreeKeepsOnlyOurOwnCommand)
{
	const std::vector<ConfigEntryText> merged = ComputeMergedKeys({ { "w", "+forward" } }, { { "w", "+speed" }, { "t", "messagemode" }, { ",", "fua_clip" } });
	ASSERT_EQ(merged.size(), 2u);
	EXPECT_EQ(merged[0].value, "+forward");
	EXPECT_EQ(merged[1].key, ",");
}

TEST(ConfigImportMods, WeaponSlotsComeFromZandronumOnly)
{
	const ConfigText source = { { "Doom.WeaponSlots", { { "Slot[1]", "Fist" } } } };
	EXPECT_EQ(Section(ComputeImportPlan(source, kZandronum, {}, Options()), "Doom.WeaponSlots"), "Slot[1]=Fist;");
	EXPECT_TRUE(ComputeImportPlan(source, kUZDoom, {}, Options()).sections.empty());
}
