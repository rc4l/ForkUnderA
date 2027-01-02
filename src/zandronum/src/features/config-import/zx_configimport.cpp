// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] See zx_configimport.h; main thread only, the decisions are in computation/.

#include "features/config-import/zx_configimport.h"
#include "features/config-import/computation/configimport_compute.h"
#include "features/handoff/effects.h"
#include "features/wad-folders/zx_folderpicker.h"
#include "features/wad-folders/zx_wadfolders.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define USE_WINDOWS_DWORD
#include <windows.h>
#include <shlobj.h>
#endif

#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "cmdlib.h"
#include "doomstat.h"
#include "gameconfigfile.h"
#include "gi.h"
#include "m_argv.h"
#include "m_misc.h"
#include "menu/menu.h"
#include "v_font.h"
#include "v_video.h"
#include "v_palette.h"
#include "c_bind.h"
#include "d_event.h"
#include "d_gui.h"
#include "menu/optionmenuitems.h"
#include "r_utility.h"
#include "v_text.h"
#include "version.h"
#include "features/net-session/netrole.h"
#include "zstring.h"

EXTERN_CVAR(Int, screenblocks)
EXTERN_CVAR(Int, vid_backend)
EXTERN_CVAR(Int, vid_backend_launched)

namespace zx { namespace configimport {

namespace
{

const char *const kListMenu = "FUAImportSettings";
const char *const kReviewMenu = "FUAImportReview";
// [Doruk-Aksoy] What a menu row holds before the option menu's right-aligned label runs off the left edge.
const size_t kMenuLabelChars = 40;

std::vector<FoundIni> g_startupInis;
bool g_startupLooked = false, g_startupImported = false;
std::vector<std::string> g_startupKeys;
std::string g_carriedPath;
std::string g_startupNote;

std::vector<FoundIni> g_listed;
std::string g_reviewPath;
bool g_reviewUntouched = false;

std::string Env(const char *name)
{
	const char *value = getenv(name);
	return value != NULL ? value : "";
}

// [Doruk-Aksoy] The folders whose subfolders are each port's own on this system.
std::vector<std::string> UserRoots()
{
	std::vector<std::string> roots;
#ifdef _WIN32
	char path[MAX_PATH];
	if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, path)))
		roots.push_back(std::string(path) + "/My Games");
	if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, path)))
		roots.push_back(path);
	// [Doruk-Aksoy] One kind of slash, since these paths are shown.
	for (std::string &root : roots) std::replace(root.begin(), root.end(), '\\', '/');
#elif !defined(__APPLE__)
	const std::string config = Env("XDG_CONFIG_HOME"), home = Env("HOME");
	if (!config.empty()) roots.push_back(config);
	if (!home.empty()) roots.push_back(home + "/.config");
#endif
	return roots;
}

// [Doruk-Aksoy] The folders where a port keeps its ini as the system asks, away from its program.
std::vector<std::string> UserFolders()
{
	std::vector<std::string> plain;
#ifdef __APPLE__
	plain.push_back(Env("HOME") + "/Library/Preferences");
#endif
	return ComputeIniFolders(UserRoots(), plain);
}

void ListNames(const std::string &folder, std::vector<std::string> &names)
{
	std::vector<WadFolderEntry> entries;
	wadfolders::ListFolder(folder, entries);
	for (const WadFolderEntry &entry : entries)
		if (!entry.directory) names.push_back(entry.name);
}

std::vector<FoundIni> FindIn(const std::vector<std::string> &folders)
{
#ifdef _WIN32
	return ComputeFindInis(folders, Env("USERNAME"), ListNames);
#else
	return ComputeFindInis(folders, Env("USER"), ListNames);
#endif
}

std::vector<FoundIni> FindInis()
{
	std::vector<std::string> folders = UserFolders();
	// [Doruk-Aksoy] Ports also keep an ini beside their program, which may be where we were unpacked or where the player's WADs are.
	folders.push_back(progdir.GetChars());
	folders.push_back(Env("DOOMWADDIR"));
	const std::vector<std::string> wads = wadfolders::SearchRoots();
	folders.insert(folders.end(), wads.begin(), wads.end());
	return FindIn(ComputeIniFolders(std::vector<std::string>(), folders));
}

// [Doruk-Aksoy] A setting of ours an import may set: one saved for the player, not a mod's, a server's or a password.
bool LookUpSetting(const std::string &name, SettingInfo &info)
{
	FBaseCVar *var = FindCVar(name.c_str(), NULL);
	if (var == NULL) return false;
	const uint32 flags = var->GetFlags();
	const uint32 barred = CVAR_MOD | CVAR_AUTO | CVAR_SERVERINFO | CVAR_PASSWORD | CVAR_NOSET | CVAR_FUA_DEV_MODE;
	info.name = var->GetName();
	info.defaultValue = var->GetGenericRepDefault(CVAR_String).String;
	if (!(flags & CVAR_ARCHIVE) || (flags & barred) || var->IsServerCVar()) info.home = SettingHome::None;
	else if (flags & CVAR_USERINFO) info.home = SettingHome::Player;
	else info.home = (flags & CVAR_GLOBALCONFIG) ? SettingHome::Global : SettingHome::Console;
	return true;
}

std::string FirstLine(const std::string &path)
{
	char line[256] = "";
	if (FILE *file = fopen(path.c_str(), "r"))
	{
		if (fgets(line, sizeof(line), file) == NULL) line[0] = 0;
		fclose(file);
	}
	return line;
}

// [Doruk-Aksoy] What importing the ini at `path` would do to the config as it stands, false with the reason in `problem`.
bool MakePlan(const std::string &path, const char *game, bool untouched, bool carried, ImportPlan &plan, std::string &problem)
{
	FConfigFile old(path.c_str());
	const ConfigText text = old.ToConfigText();
	const ImportSource source = ComputeImportSource(text, FirstLine(path), carried ? "" : ComputePathFile(path));
	if (source.kind == SourceKind::Own) problem = "That is a " GAMENAME " ini already.";
	else if (source.kind == SourceKind::Unknown) problem = "No other port's settings in that file.";
	if (!problem.empty()) return false;

	ImportOptions options;
	options.includeUntouched = untouched;
	options.carried = carried;
#ifdef _WIN32
	options.windows = true;
#else
	options.windows = false;
#endif
	options.game = game;
	options.sourceFolder = ComputePathFolder(path);
	for (const std::string &folder : UserFolders())
		if (folder == options.sourceFolder) options.sourceFolder = "";
	options.lookup = LookUpSetting;
	options.folderExists = [](const std::string &folder) { return DirEntryExists(folder.c_str()); };
	plan = ComputeImportPlan(text, source, GameConfig->ToConfigText(), options);
	return true;
}

void WritePlan(const ImportPlan &plan)
{
	for (const ConfigSectionText &section : plan.sections) GameConfig->SetSectionText(section);
}

// [Doruk-Aksoy] Imports into the running game: our ini is saved and copied first, then the merged sections are read back as "Reset to last saved" reads them.
bool ImportNow(const std::string &path, bool untouched, std::string &note)
{
	if (zx::net::InClientMode() || demoplayback)
	{
		note = "Settings cannot be imported while connected to a server or playing a demo.";
		return false;
	}
	if (!M_SaveDefaults(NULL))
	{
		note = "Nothing imported: the current settings could not be saved first.";
		return false;
	}
	ImportPlan plan;
	if (!MakePlan(path, gameinfo.ConfigName, untouched, false, plan, note)) return false;

	const std::string backup = ComputeBackupPath(GameConfig->GetPathName(), [](const std::string &file) { return FileExists(file.c_str()); });
	if (!M_SaveDefaults(backup.c_str()))
	{
		note = "Nothing imported: no backup could be written to " + backup;
		return false;
	}

	WritePlan(plan);
	GameConfig->ResetToSaved(gameinfo.ConfigName);
	GameConfig->ReadPWO(gameinfo.ConfigName);
	R_SetViewSize(screenblocks);
	M_SaveDefaults(NULL);

	for (const ImportedSetting &setting : plan.settings)
		Printf("  %s = %s%s%s\n", setting.name.c_str(), setting.value.c_str(), setting.from == setting.name ? "" : "  from ", setting.from == setting.name ? "" : setting.from.c_str());
	for (const std::string &name : plan.untouched) Printf("  left out, never changed there: %s\n", name.c_str());
	note = "Imported " + ComputeImportSummary(plan) + ".\n\nYour old settings are in " + ComputePathFile(backup) + ".";
	if (vid_backend != vid_backend_launched) note += "\n\nRestart to use the imported renderer.";
	return true;
}

void Say(const std::string &note)
{
	Printf("%s\n", note.c_str());
	if (menuactive != MENU_Off) M_StartMessage(note.c_str(), 1);
}

void RefreshList()
{
	g_listed = FindInis();
	std::vector<FOptionMenuItem *> items;
	items.push_back(new FOptionMenuItemStaticText("Take settings and keys from another port", false));
	items.push_back(new FOptionMenuItemStaticText(" ", false));
	for (size_t i = 0; i < g_listed.size(); ++i)
	{
		FString command;
		command.Format("fua_import_settings_review %u", static_cast<unsigned>(i));
		items.push_back(new FOptionMenuItemCommand(ComputeIniLabel(g_listed[i], kMenuLabelChars).c_str(), command, false));
	}
	if (g_listed.empty()) items.push_back(new FOptionMenuItemStaticText("None found in the usual places", false));
	items.push_back(new FOptionMenuItemStaticText(" ", false));
	items.push_back(new FOptionMenuItemCommand("Choose the port's folder...", "fua_import_settings_review folder", false));
	M_ReplaceOptionMenuItems(kListMenu, items);
}

// [Doruk-Aksoy] Shows what the chosen ini would bring, with nothing changed yet.
void ShowReview()
{
	ImportPlan plan;
	std::string problem;
	if (!MakePlan(g_reviewPath, gameinfo.ConfigName, g_reviewUntouched, false, plan, problem))
	{
		Say(problem);
		return;
	}
	std::vector<FOptionMenuItem *> items;
	for (const std::string &line : ComputeImportReview(plan)) items.push_back(new FOptionMenuItemStaticText(line.c_str(), false));
	items.push_back(new FOptionMenuItemStaticText(" ", false));
	items.push_back(new FOptionMenuItemCommand(g_reviewUntouched ? "Leave out what was never changed" : "Also take what was never changed", "fua_import_settings_review untouched", false));
	items.push_back(new FOptionMenuItemCommand("Import now", "fua_import_settings_apply", false));
	M_ReplaceOptionMenuItems(kReviewMenu, items);
}

void OpenReview(const std::string &path)
{
	g_reviewPath = path;
	g_reviewUntouched = false;
	ShowReview();
	M_SetMenu(FName(kReviewMenu));
}

void Review(const std::string &what)
{
	std::string path, note;
	if (what == "untouched")
	{
		g_reviewUntouched = !g_reviewUntouched;
		ShowReview();
	}
	else if (what == "folder")
	{
		if (PickIni(wadfolders::MainWindowHandle(), path, note)) OpenReview(path);
		else if (!note.empty()) Say(note);
	}
	else
	{
		const size_t index = strtoul(what.c_str(), NULL, 10);
		if (index < g_listed.size()) OpenReview(g_listed[index].path);
	}
}

// [Doruk-Aksoy] An ini named outright, or the one a named folder holds.
std::string ResolveIni(const char *given)
{
	FString path = NicePath(given);
	FixPathSeperator(path);
	if (!DirEntryExists(path) || FileExists(path)) return path.GetChars();
	const std::vector<FoundIni> found = FindIn(std::vector<std::string>(1, path.GetChars()));
	return found.empty() ? "" : found[0].path;
}

} // namespace

const std::vector<FoundIni> &StartupInis()
{
	if (!g_startupLooked)
	{
		g_startupLooked = true;
		if (StartupHasSection()) g_startupInis = FindInis();
	}
	return g_startupInis;
}

bool StartupHasSection()
{
	return !g_startupImported && GameConfig != NULL && !GameConfig->ExistedOnDisk() && !Args->CheckParm("-host");
}

bool StartupAsks()
{
	return g_startupImported || !StartupInis().empty();
}

void MergeStartupKeys(const char *section, FKeyBindings &defaults)
{
	const std::vector<std::string>::iterator brought = std::find(g_startupKeys.begin(), g_startupKeys.end(), section);
	if (brought == g_startupKeys.end()) return;
	g_startupKeys.erase(brought);

	FConfigFile ours;
	ours.SetSection("Keys", true);
	defaults.ArchiveBindings(&ours);
	const ConfigText config = GameConfig->ToConfigText();
	for (const ConfigSectionText &keys : config)
		if (keys.name == section)
			GameConfig->SetSectionText(ConfigSectionText{ keys.name, ComputeMergedKeys(keys.entries, ours.ToConfigText()[0].entries) });
}

bool IsCarriedConfig(const char *path)
{
	if (!Args->CheckParm("-fua_importconfig")) return false;
	const SourceKind kind = ComputeImportSource(FConfigFile(path).ToConfigText(), FirstLine(path), "").kind;
	if (kind != SourceKind::Zandronum && kind != SourceKind::GZDoom) return false;
	g_carriedPath = path;
	return true;
}

void ImportCarriedConfig()
{
	if (!Args->CheckParm("-fua_importconfig")) return;
	std::string note;
	if (!g_carriedPath.empty())
	{
		if (!ImportAtStartup(g_carriedPath, true, note)) Printf("%s\n", note.c_str());
		return;
	}
#ifndef _WIN32
	for (ConfigSectionText &global : GameConfig->ToConfigText())
	{
		if (global.name != "GlobalSettings" || !ComputeMovedMouse(global)) continue;
		GameConfig->SetSectionText(global);
		GameConfig->DoGlobalSetup();
	}
#endif
}

const std::string &StartupNote() { return g_startupNote; }

bool ImportAtStartup(const std::string &path, bool carried, std::string &note)
{
	ImportPlan plan;
	// [Doruk-Aksoy] An ini carried here stands for the player's whole setup, defaults too.
	if (!MakePlan(path, "Doom", carried, carried, plan, note)) return false;
	// [Doruk-Aksoy] Key sections new to our config, which the key setup would take for all a player wants.
	const ConfigText before = GameConfig->ToConfigText();
	for (const ConfigSectionText &section : plan.sections)
		if (std::none_of(before.begin(), before.end(), [&section](const ConfigSectionText &ours) { return ours.name == section.name; })) g_startupKeys.push_back(section.name);
	WritePlan(plan);
	GameConfig->DoGlobalSetup();
	note = "Imported " + ComputeImportSummary(plan) + ".";
	Printf("%s (%s)\n", note.c_str(), path.c_str());
	g_startupImported = true;
	g_startupInis.clear();
	g_startupNote = note;
	return true;
}

bool PickIni(void *owner, std::string &path, std::string &note)
{
	std::string folder;
	const wadfolders::PickResult picked = wadfolders::PickFolderNative(owner, "Choose the other port's folder", folder);
	if (picked == wadfolders::PickResult::Unavailable) note = "No folder picker here; type fua_import_settings <file> in the console.";
	if (picked != wadfolders::PickResult::Picked) return false;
	path = ResolveIni(folder.c_str());
	if (path.empty()) note = "No port's ini in that folder.";
	return !path.empty();
}

}} // namespace zx::configimport

// [Doruk-Aksoy] Unsafe, as the whole family is, so a mod can neither read a file nor replace the player's settings; the menu's own items run it trusted.
UNSAFE_CCMD(fua_import_settings)
{
	if (argv.argc() < 2)
	{
		Printf("Usage: fua_import_settings <another port's ini or folder> [untouched]\n");
		for (const zx::configimport::FoundIni &ini : zx::configimport::FindInis()) Printf("  %s: %s\n", ini.port.c_str(), ini.path.c_str());
		return;
	}
	const std::string given = argv[1];
	const bool untouched = argv.argc() > 2 && stricmp(argv[2], "untouched") == 0;
	zx::handoff::RunOrQueueFor([given, untouched]() {
		std::string note;
		const std::string path = zx::configimport::ResolveIni(given.c_str());
		if (path.empty()) note = "No port's ini in that folder.";
		else zx::configimport::ImportNow(path, untouched, note);
		zx::configimport::Say(note);
	});
}

UNSAFE_CCMD(fua_import_settings_review)
{
	if (argv.argc() < 2) return;
	const std::string what = argv[1];
	zx::handoff::RunOrQueueFor([what]() { zx::configimport::Review(what); });
}

UNSAFE_CCMD(fua_import_settings_apply)
{
	zx::handoff::RunOrQueueFor([]() {
		std::string note;
		if (zx::configimport::g_reviewPath.empty()) return;
		zx::configimport::ImportNow(zx::configimport::g_reviewPath, zx::configimport::g_reviewUntouched, note);
		zx::configimport::Say(note);
	});
}

// [Doruk-Aksoy] Opens the Import Settings menu with its list current.
CCMD(fua_import_settings_menu)
{
	zx::handoff::RunOrQueueFor([]() {
		zx::configimport::RefreshList();
		M_SetMenu(FName("FUAImportSettings"));
	});
}
