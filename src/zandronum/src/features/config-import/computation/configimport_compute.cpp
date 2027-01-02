// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-import/computation/configimport_compute.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace zx
{
namespace configimport
{

namespace
{

typedef configmerge::ConfigEntryText Entry;

std::string Lower(const std::string &text)
{
	std::string out = text;
	for (char &c : out) c = (char)std::tolower((unsigned char)c);
	return out;
}

bool SameName(const std::string &a, const std::string &b) { return Lower(a) == Lower(b); }

bool EndsWith(const std::string &text, const char *tail)
{
	const size_t len = std::strlen(tail);
	return text.size() >= len && SameName(text.substr(text.size() - len), tail);
}

bool StartsWith(const std::string &text, const char *head) { return SameName(text.substr(0, std::strlen(head)), head); }

const ConfigSectionText *FindSection(const ConfigText &text, const std::string &name)
{
	for (const ConfigSectionText &section : text)
		if (SameName(section.name, name)) return &section;
	return nullptr;
}

Entry *FindEntry(std::vector<Entry> &entries, const std::string &key)
{
	for (Entry &entry : entries)
		if (SameName(entry.key, key)) return &entry;
	return nullptr;
}

const std::string *FindValue(const ConfigText &text, const char *section, const char *key)
{
	const ConfigSectionText *found = FindSection(text, section);
	if (found == nullptr) return nullptr;
	for (const Entry &entry : found->entries)
		if (SameName(entry.key, key)) return &entry.value;
	return nullptr;
}

// [Doruk-Aksoy] A whole number or fraction, or a boolean word as 1 or 0; false for any other text.
bool ReadNumber(const std::string &text, double &out)
{
	if (SameName(text, "true") || SameName(text, "false"))
	{
		out = SameName(text, "true") ? 1 : 0;
		return true;
	}
	char *end = nullptr;
	out = std::strtod(text.c_str(), &end);
	return end != text.c_str() && *end == '\0';
}

double NumberOr(const std::string &text, double fallback)
{
	double value = 0;
	return ReadNumber(text, value) ? value : fallback;
}

std::string NumberText(double value)
{
	char text[32];
	std::snprintf(text, sizeof(text), "%.6g", value);
	return text;
}

// [Doruk-Aksoy] Settings we still name that do nothing here, point at the old port's own files, or count differently there.
struct Dropped { SourceKind kind; const char *name; };
const SourceKind kAny = SourceKind::Unknown;
const Dropped kDropped[] = {
	// [Doruk-Aksoy] Retired renderers and their hardware workarounds.
	{ kAny, "vid_renderer" }, { kAny, "vid_forceddraw" }, { kAny, "vid_palettehack" }, { kAny, "vid_attachedsurfaces" },
	{ kAny, "vid_noblitter" }, { kAny, "vid_displaybits" }, { kAny, "vid_hwaalines" }, { kAny, "vid_defbits" },
	{ kAny, "vid_adapter" }, { kAny, "vid_tft" }, { kAny, "vid_refreshrate" }, { kAny, "d3d_antilag" },
	{ kAny, "r_columnmethod" }, { kAny, "r_drawtrans" }, { kAny, "r_shadercolormaps" },
	// [Doruk-Aksoy] Hardware and libraries no longer supported.
	{ kAny, "eaxedit_test" }, { kAny, "g15_enable" }, { kAny, "g15_showlargefragmessages" }, { kAny, "snd_output" }, { kAny, "fluid_lib" },
	// [Doruk-Aksoy] Where the window sat, which another port's borders and monitors decided.
	{ kAny, "win_x" }, { kAny, "win_y" },
	// [Doruk-Aksoy] The old port's own files and records.
	{ kAny, "databasefile" }, { kAny, "database_maxpagecount" }, { kAny, "statfile" }, { kAny, "savestatistics" }, { kAny, "save_dir" },
	// [Doruk-Aksoy] Files loaded without being named, which this engine never does.
	{ kAny, "autoloadbrightmaps" }, { kAny, "autoloadlights" }, { kAny, "preferoptionalwads" },
	// [Doruk-Aksoy] Server tuning, not a player's setting.
	{ kAny, "net_zstd_level" }, { kAny, "net_zstd_smart" }, { kAny, "net_zstd_threshold" }, { kAny, "allcheats" }, { kAny, "compatmode" },
	// [Doruk-Aksoy] The same name holding another kind of value.
	{ SourceKind::Zandronum, "snd_hrtf" }, { SourceKind::Zandronum, "timidity_chorus" }, { SourceKind::Zandronum, "timidity_reverb" },
	{ SourceKind::GZDoom, "am_showtriggerlines" }, { SourceKind::GZDoom, "con_scaletext" }, { SourceKind::GZDoom, "crosshairscale" },
	{ SourceKind::GZDoom, "hud_scale" }, { SourceKind::GZDoom, "m_showinputgrid" }, { SourceKind::GZDoom, "st_scale" },
	{ SourceKind::GZDoom, "language" },
};
const char *const kDroppedPrefixes[] = { "sv_", "botdebug_" };

// [Doruk-Aksoy] Files these name are shipped under each port's own name, so only a full path means the same here.
const char *const kFileSettings[] = { "fluid_patchset", "gus_patchdir", "midi_config", "timidity_config", "wildmidi_config", "screenshot_dir" };

bool IsAbsolutePath(const std::string &path)
{
	if (path.empty()) return false;
	return path[0] == '/' || path[0] == '\\' || (path.size() > 2 && path[1] == ':' && (path[2] == '/' || path[2] == '\\'));
}

bool IsDropped(SourceKind kind, const Entry &entry)
{
	for (const Dropped &drop : kDropped)
		if ((drop.kind == kAny || drop.kind == kind) && SameName(drop.name, entry.key)) return true;
	for (const char *prefix : kDroppedPrefixes)
		if (StartsWith(entry.key, prefix)) return true;
	for (const char *file : kFileSettings)
		if (SameName(file, entry.key)) return !IsAbsolutePath(entry.value);
	return false;
}

// [Doruk-Aksoy] The old ports' defaults that differ from ours (Zandronum 3.3, UZDoom at a8e7a7c9c9), so an untouched one is known.
struct OldDefault { SourceKind kind; const char *name, *value; };
const OldDefault kOldDefaults[] = {
	{ SourceKind::Zandronum, "con_scaletext", "0" },
	{ SourceKind::Zandronum, "con_virtualheight", "480" },
	{ SourceKind::Zandronum, "con_virtualwidth", "640" },
	{ SourceKind::Zandronum, "fluid_chorus", "1" },
	{ SourceKind::Zandronum, "fluid_reverb", "1" },
	{ SourceKind::Zandronum, "gl_fogmode", "1" },
	{ SourceKind::Zandronum, "gl_lightmode", "3" },
	{ SourceKind::Zandronum, "gl_seamless", "0" },
	{ SourceKind::Zandronum, "midi_dmxgus", "1" },
	{ SourceKind::Zandronum, "mod_interp", "1" },
	{ SourceKind::Zandronum, "mod_volramp", "0" },
	{ SourceKind::Zandronum, "opl_core", "0" },
	{ SourceKind::Zandronum, "snd_channels", "32" },
	{ SourceKind::Zandronum, "snd_mididevice", "-1" },
	{ SourceKind::Zandronum, "vid_maxfps", "200" },
	{ SourceKind::GZDoom, "addrocketexplosion", "1" },
	{ SourceKind::GZDoom, "am_colorset", "-1" },
	{ SourceKind::GZDoom, "autoaim", "35" },
	{ SourceKind::GZDoom, "blood_fade_scalar", "1" },
	{ SourceKind::GZDoom, "cl_rockettrails", "0" },
	{ SourceKind::GZDoom, "cl_run", "0" },
	{ SourceKind::GZDoom, "colorset", "0" },
	{ SourceKind::GZDoom, "crosshair", "1" },
	{ SourceKind::GZDoom, "dimamount", "0.8" },
	{ SourceKind::GZDoom, "dimcolor", "00 00 00" },
	{ SourceKind::GZDoom, "displaynametags", "0" },
	{ SourceKind::GZDoom, "gender", "neutral" },
	{ SourceKind::GZDoom, "gl_enhanced_nightvision", "0" },
	{ SourceKind::GZDoom, "gl_fuzztype", "8" },
	{ SourceKind::GZDoom, "gl_particles_style", "0" },
	{ SourceKind::GZDoom, "gl_spriteclip", "-1" },
	{ SourceKind::GZDoom, "gl_texture_filter", "6" },
	{ SourceKind::GZDoom, "gl_texture_filter_anisotropic", "16" },
	{ SourceKind::GZDoom, "gl_texture_hqresize_targets", "15" },
	{ SourceKind::GZDoom, "hud_althudscale", "0" },
	{ SourceKind::GZDoom, "longsavemessages", "0" },
	{ SourceKind::GZDoom, "m_sensitivity_x", "2" },
	{ SourceKind::GZDoom, "m_sensitivity_y", "2" },
	{ SourceKind::GZDoom, "msg0color", "11" },
	{ SourceKind::GZDoom, "msg4color", "3" },
	{ SourceKind::GZDoom, "msgmidcolor", "11" },
	{ SourceKind::GZDoom, "opl_core", "0" },
	{ SourceKind::GZDoom, "queryiwad_key", "" },
	{ SourceKind::GZDoom, "screenblocks", "10" },
	{ SourceKind::GZDoom, "snd_hrtf", "-1" },
	{ SourceKind::GZDoom, "snd_mastervolume", "0.5" },
	{ SourceKind::GZDoom, "snd_mididevice", "-5" },
	{ SourceKind::GZDoom, "snd_musicvolume", "1" },
	{ SourceKind::GZDoom, "snd_sfxvolume", "1" },
	{ SourceKind::GZDoom, "use_joystick", "1" },
};

bool IsOldDefault(SourceKind kind, const std::string &name, const std::string &value)
{
	for (const OldDefault &old : kOldDefaults)
		if (old.kind == kind && SameName(old.name, name)) return ComputeSameSettingValue(old.value, value);
	return false;
}

// [Doruk-Aksoy] One value on its way in, still under the old port's name until a translation renames it.
struct Incoming
{
	std::string game;	// [Doruk-Aksoy] empty for a setting the old port kept once for every game
	std::string name, value, from;
	bool untouched;
};

// [Doruk-Aksoy] What belongs to the computer an ini was written on, which an ini carried to another leaves behind.
const char *const kComputersPrefixes[] = {
	"gl_", "r_", "vid_", "win_", "snd_", "midi_", "timidity_", "fluid_", "opl_", "spc_", "mod_", "wildmidi_", "gus_", "screenshot",
};
const char *const kComputersNames[] = { "defwidth", "defheight", "fullscreen", "cl_connectiontype", "cl_ticsperupdate", "cl_clientflags" };

bool IsComputers(const std::string &name)
{
	if (SameName(name, "snd_sfxvolume") || SameName(name, "snd_musicvolume")) return false;
	for (const char *prefix : kComputersPrefixes)
		if (StartsWith(name, prefix)) return true;
	for (const char *known : kComputersNames)
		if (SameName(name, known)) return true;
	return false;
}

// [Doruk-Aksoy] The values one old section scope holds, which the translations look up, rename and remove.
class Scope
{
public:
	Scope(std::vector<Incoming> &all, const std::string &game) : m_all(all), m_game(game) {}

	Incoming *Find(const char *name)
	{
		for (Incoming &in : m_all)
			if (in.game == m_game && SameName(in.name, name)) return &in;
		return nullptr;
	}

	double Number(const char *name, double fallback)
	{
		const Incoming *in = Find(name);
		return in != nullptr ? NumberOr(in->value, fallback) : fallback;
	}

	void Remove(const char *name)
	{
		for (size_t i = m_all.size(); i-- > 0;)
			if (m_all[i].game == m_game && SameName(m_all[i].name, name)) m_all.erase(m_all.begin() + i);
	}

	// [Doruk-Aksoy] Sets a value of ours worked out from `from`, over any the old ini held under our name.
	void Set(const char *name, double value, const char *from)
	{
		Remove(name);
		m_all.push_back(Incoming{ m_game, name, NumberText(value), from, false });
	}

private:
	std::vector<Incoming> &m_all;
	std::string m_game;
};

// [Doruk-Aksoy] Sets our sensitivity and pitch so a mouse count turns as far as `across` and `up` did, which we reach by scaling it by 4 and 1 on Windows and by 3 and 2 elsewhere.
void SetMouse(Scope &scope, double across, double up, bool windows, const char *from)
{
	const double sensitivity = across / (windows ? 4.0 : 3.0), pitch = scope.Number("m_pitch", 1);
	if (sensitivity <= 0) return;
	scope.Set("mouse_sensitivity", sensitivity, from);
	scope.Set("m_pitch", pitch * up / (sensitivity * (windows ? 1.0 : 2.0)), from);
	scope.Set("m_noprescale", 0, from);
}

// [Doruk-Aksoy] GZDoom since 2017 has a sensitivity per axis and scales no motion, where a turn across counts half of one up.
void TranslateAxes(Scope &scope, double version, bool windows)
{
	const Incoming *x = scope.Find("m_sensitivity_x"), *y = scope.Find("m_sensitivity_y");
	if (x == nullptr && y == nullptr) return;
	const double turn = scope.Number("m_sensitivity_x", 2) * (version > 0 && version < 224 ? 1.0 : 2.0), look = scope.Number("m_sensitivity_y", 2);
	const bool untouched = (x == nullptr || x->untouched) && (y == nullptr || y->untouched);
	for (const char *name : { "m_sensitivity_x", "m_sensitivity_y", "mouse_sensitivity", "m_noprescale", "in_mouse" }) scope.Remove(name);
	if (!untouched) SetMouse(scope, turn, look, windows, "m_sensitivity_x");
}

// [Doruk-Aksoy] Only Windows saves in_mouse, so an ini with one turned by Windows' scale.
bool TranslateWindowsMouse(Scope &scope, bool windows)
{
	if (windows || scope.Find("in_mouse") == nullptr) return false;
	scope.Remove("in_mouse");
	const double sensitivity = scope.Number("mouse_sensitivity", 1);
	if (scope.Number("m_noprescale", 0) == 0) SetMouse(scope, sensitivity * 4, sensitivity, windows, "mouse_sensitivity");
	return true;
}

// [Doruk-Aksoy] We have no master volume, so the other two carry it.
void TranslateVolume(Scope &scope)
{
	const Incoming *master = scope.Find("snd_mastervolume");
	if (master == nullptr) return;
	const double scale = NumberOr(master->value, 0.5);
	bool untouched = master->untouched;
	const char *const names[] = { "snd_sfxvolume", "snd_musicvolume" };
	for (const char *name : names)
	{
		const Incoming *in = scope.Find(name);
		untouched = untouched && (in == nullptr || in->untouched);
	}
	scope.Remove("snd_mastervolume");
	for (const char *name : names)
	{
		const double volume = scope.Number(name, 1);
		scope.Remove(name);
		if (!untouched) scope.Set(name, volume * scale, "snd_mastervolume");
	}
}

// [Doruk-Aksoy] GZDoom sizes its window by win_w and win_h and fills the screen otherwise, where vid_defwidth is a leftover there.
void TranslateWindow(Scope &scope)
{
	const Incoming *full = scope.Find("vid_fullscreen");
	if (full == nullptr) return;
	const bool fullscreen = NumberOr(full->value, 1) != 0;
	const double width = scope.Number("win_w", -1), height = scope.Number("win_h", -1);
	scope.Remove("vid_fullscreen");
	scope.Remove("vid_defwidth");
	scope.Remove("vid_defheight");
	scope.Set("fullscreen", fullscreen ? 1 : 0, "vid_fullscreen");
	if (fullscreen || width <= 0 || height <= 0) return;
	scope.Set("vid_defwidth", width, "win_w");
	scope.Set("vid_defheight", height, "win_h");
}

// [Doruk-Aksoy] vid_preferbackend's OpenGL, Vulkan and OpenGL ES as vid_backend's 3, 1 and 3.
void TranslateBackend(Scope &scope)
{
	const Incoming *backend = scope.Find("vid_preferbackend");
	if (backend == nullptr) return;
	const bool vulkan = NumberOr(backend->value, 1) == 1;
	scope.Remove("vid_preferbackend");
	scope.Set("vid_backend", vulkan ? 1 : 3, "vid_preferbackend");
}

// [Doruk-Aksoy] GZDoom splits the upscaler into a filter and a factor, and has filters we lack, which bring nothing.
void TranslateUpscaler(Scope &scope)
{
	if (scope.Find("gl_texture_hqresizemode") == nullptr) return;
	const int mode = (int)scope.Number("gl_texture_hqresizemode", 0), factor = (int)scope.Number("gl_texture_hqresizemult", 1);
	scope.Remove("gl_texture_hqresizemode");
	scope.Remove("gl_texture_hqresizemult");
	if (mode < 0 || mode > 3) return;
	const bool on = mode > 0 && factor >= 2 && factor <= 4;
	scope.Set("gl_texture_hqresize", on ? (mode == 1 ? 0 : 3) + factor - 1 : 0, "gl_texture_hqresizemode");
}

// [Doruk-Aksoy] Numberings GZDoom changed or extended past ours.
void TranslateNumbers(Scope &scope, double version)
{
	if (Incoming *light = scope.Find("gl_lightmode"))
	{
		const int mode = (int)NumberOr(light->value, 1);
		if (version == 0 || version >= 225) light->value = mode == 2 ? "16" : mode == 1 ? "8" : "2";
	}
	if (Incoming *filter = scope.Find("gl_texture_filter"))
	{
		// [Doruk-Aksoy] 6 is trilinear mipmaps without smoothing, whose nearest here is 5.
		if (NumberOr(filter->value, 0) == 6 && !filter->untouched) filter->value = "5";
	}
	if (Incoming *fuzz = scope.Find("gl_fuzztype"))
	{
		if (NumberOr(fuzz->value, 0) > 7) scope.Remove("gl_fuzztype");
	}
}

void TranslateScope(Scope scope, const ImportSource &from, bool windows)
{
	if (from.kind == SourceKind::GZDoom) TranslateAxes(scope, from.version, windows);
	TranslateWindowsMouse(scope, windows);
	if (from.kind != SourceKind::GZDoom) return;
	TranslateVolume(scope);
	TranslateWindow(scope);
	TranslateBackend(scope);
	TranslateUpscaler(scope);
	TranslateNumbers(scope, from.version);
}

// [Doruk-Aksoy] An old section's game and what follows it: "Doom.Player.Mod" is Doom and "Player.Mod".
bool SplitSection(const std::string &name, std::string &game, std::string &rest)
{
	const size_t dot = name.find('.');
	if (dot == std::string::npos || dot == 0) return false;
	game = name.substr(0, dot);
	rest = name.substr(dot + 1);
	return true;
}

// [Doruk-Aksoy] How strongly a section's value counts when an ini holds one name twice, 0 for a section without settings.
int SettingRank(const std::string &section, std::string &game)
{
	game.clear();
	if (SameName(section, "GlobalSettings.Unknown")) return 1;
	if (SameName(section, "GlobalSettings")) return 2;
	std::string rest;
	if (!SplitSection(section, game, rest)) return 0;
	if (SameName(rest, "UnknownConsoleVariables")) return 1;
	if (SameName(rest, "ConsoleVariables")) return 2;
	return SameName(rest, "Player") ? 3 : 0;
}

// [Doruk-Aksoy] The plan's copy of one of our sections, begun from what it holds now.
ConfigSectionText &PlanSection(ImportPlan &plan, const ConfigText &current, const std::string &name)
{
	for (ConfigSectionText &section : plan.sections)
		if (SameName(section.name, name)) return section;
	const ConfigSectionText *ours = FindSection(current, name);
	plan.sections.push_back(ours != nullptr ? *ours : ConfigSectionText{ name, {} });
	return plan.sections.back();
}

void SetValue(ConfigSectionText &section, const std::string &key, const std::string &value)
{
	if (Entry *entry = FindEntry(section.entries, key)) entry->value = value;
	else section.entries.push_back(Entry{ key, value });
}

std::vector<std::string> SourceGames(const ConfigText &source)
{
	std::vector<std::string> games;
	std::string game;
	for (const ConfigSectionText &section : source)
	{
		if (SettingRank(section.name, game) == 0 || game.empty()) continue;
		bool listed = false;
		for (const std::string &known : games) listed = listed || SameName(known, game);
		if (!listed) games.push_back(game);
	}
	return games;
}

std::vector<Incoming> CollectSettings(const ConfigText &source, SourceKind kind)
{
	std::vector<Incoming> all;
	std::string game;
	for (int rank = 3; rank > 0; --rank)
	{
		for (const ConfigSectionText &section : source)
		{
			if (SettingRank(section.name, game) != rank) continue;
			for (const Entry &entry : section.entries)
				if (Scope(all, game).Find(entry.key.c_str()) == nullptr)
					all.push_back(Incoming{ game, entry.key, entry.value, entry.key, IsOldDefault(kind, entry.key, entry.value) });
		}
	}
	return all;
}

void NoteSetting(ImportPlan &plan, const ImportedSetting &setting)
{
	for (const ImportedSetting &known : plan.settings)
		if (SameName(known.name, setting.name)) return;
	plan.settings.push_back(setting);
}

void NoteName(std::vector<std::string> &names, const std::string &name)
{
	for (const std::string &known : names)
		if (SameName(known, name)) return;
	names.push_back(name);
}

// [Doruk-Aksoy] Puts a value in one of our sections, false when ours already means the same.
bool PlaceIn(ImportPlan &plan, const ConfigText &current, const std::string &section, const Incoming &in, const SettingInfo &info)
{
	const std::string *ours = FindValue(current, section.c_str(), info.name.c_str());
	if (ComputeSameSettingValue(ours != nullptr ? *ours : info.defaultValue, in.value)) return false;
	SetValue(PlanSection(plan, current, section), info.name, in.value);
	return true;
}

void PlaceSetting(ImportPlan &plan, const ConfigText &current, const Incoming &in, const SettingInfo &info,
	const std::vector<std::string> &games, const std::string &mainGame)
{
	bool placed = false;
	if (info.home == SettingHome::Global)
	{
		// [Doruk-Aksoy] One value for every game here, so only the main game's is taken from an ini that kept several.
		if (in.game.empty() || SameName(in.game, mainGame)) placed = PlaceIn(plan, current, "GlobalSettings", in, info);
	}
	else
	{
		const char *const section = info.home == SettingHome::Player ? ".Player" : ".ConsoleVariables";
		for (const std::string &game : games)
			if ((in.game.empty() || SameName(in.game, game)) && PlaceIn(plan, current, game + section, in, info)) placed = true;
	}
	if (placed) NoteSetting(plan, ImportedSetting{ info.name, in.value, in.from });
}

void PlanSettings(ImportPlan &plan, const ConfigText &source, const ImportSource &from, const ConfigText &current, const ImportOptions &options)
{
	std::vector<std::string> games = SourceGames(source);
	std::string mainGame = games.empty() ? options.game : games[0];
	for (const std::string &game : games)
		if (SameName(game, options.game)) mainGame = game;
	if (games.empty()) games.push_back(options.game);

	std::vector<Incoming> all = CollectSettings(source, from.kind);
	if (options.includeUntouched)
		for (Incoming &in : all) in.untouched = false;
	TranslateScope(Scope(all, ""), from, options.windows);
	for (const std::string &game : games) TranslateScope(Scope(all, game), from, options.windows);

	for (const Incoming &in : all)
	{
		SettingInfo info;
		if (IsDropped(from.kind, Entry{ in.name, in.value }) || (options.carried && IsComputers(in.name))
			|| !options.lookup(in.name, info) || info.home == SettingHome::None)
		{
			++plan.unavailable;
			continue;
		}
		if (in.untouched && !ComputeSameSettingValue(info.defaultValue, in.value))
		{
			NoteName(plan.untouched, info.name);
			continue;
		}
		PlaceSetting(plan, current, in, info, games, mainGame);
	}
}

// [Doruk-Aksoy] GZDoom names a key without a name Key_123, which we write #123.
std::string KeyName(const std::string &key)
{
	return StartsWith(key, "Key_") ? "#" + key.substr(4) : key;
}

void PlanKeys(ImportPlan &plan, const ConfigSectionText &keys, const ConfigText &current)
{
	ConfigSectionText &ours = PlanSection(plan, current, keys.name);
	std::vector<Entry> imported;
	for (const Entry &entry : keys.entries) imported.push_back(Entry{ KeyName(entry.key), entry.value });
	plan.keys += imported.size();
	ours.entries = ComputeMergedKeys(imported, ours.entries);
}

// [Doruk-Aksoy] Aliases are saved as Name and Command pairs, where an old one replaces ours of its name.
void PlanAliases(ImportPlan &plan, const ConfigSectionText &aliases, const ConfigText &current)
{
	std::vector<Entry> pairs;
	const auto read = [&pairs](const std::vector<Entry> &entries)
	{
		std::string name;
		for (const Entry &entry : entries)
		{
			if (SameName(entry.key, "Name")) name = entry.value;
			else if (SameName(entry.key, "Command") && !name.empty())
			{
				if (Entry *known = FindEntry(pairs, name)) known->value = entry.value;
				else pairs.push_back(Entry{ name, entry.value });
				name.clear();
			}
		}
	};
	read(aliases.entries);
	plan.aliases += pairs.size();
	if (pairs.empty()) return;
	pairs.clear();
	ConfigSectionText &ours = PlanSection(plan, current, aliases.name);
	read(ours.entries);
	read(aliases.entries);
	ours.entries.clear();
	for (const Entry &pair : pairs)
	{
		ours.entries.push_back(Entry{ "Name", pair.key });
		ours.entries.push_back(Entry{ "Command", pair.value });
	}
}

void PlanGameSection(ImportPlan &plan, const ConfigSectionText &section, const std::string &rest, SourceKind kind, const ConfigText &current)
{
	if (EndsWith(rest, "Bindings"))
	{
		const size_t dot = rest.find('.');
		if (dot != std::string::npos && !section.entries.empty()) NoteName(plan.modKeySections, rest.substr(0, dot));
		if (!section.entries.empty()) PlanKeys(plan, section, current);
	}
	else if (SameName(rest, "ConsoleAliases")) PlanAliases(plan, section, current);
	else if (SameName(rest, "Player.Mod") || SameName(rest, "LocalServerInfo.Mod"))
	{
		for (const Entry &entry : section.entries) SetValue(PlanSection(plan, current, section.name), entry.key, entry.value);
		plan.modSettings += section.entries.size();
	}
	else if (SameName(rest, "PreferredWeaponOrder") || (kind == SourceKind::Zandronum && EndsWith(rest, "WeaponSlots")))
	{
		for (const Entry &entry : section.entries) SetValue(PlanSection(plan, current, section.name), entry.key, entry.value);
	}
}

// [Doruk-Aksoy] The folders an old search list names outright, $PROGDIR standing for the old port's own folder where that is known.
void PlanFolders(ImportPlan &plan, const ConfigSectionText &section, const ConfigText &current, const ImportOptions &options)
{
	for (const Entry &entry : section.entries)
	{
		std::string folder = entry.value;
		if (StartsWith(folder, "$PROGDIR")) folder = options.sourceFolder.empty() ? "" : options.sourceFolder + folder.substr(8);
		for (char &c : folder) c = (options.windows && c == '\\') ? '/' : c;
		while (folder.size() > 3 && folder[folder.size() - 1] == '/') folder.erase(folder.size() - 1);
		if (!SameName(entry.key, "Path") || !IsAbsolutePath(folder) || !options.folderExists(folder)) continue;
		ConfigSectionText &ours = PlanSection(plan, current, section.name);
		bool listed = false;
		for (const Entry &known : ours.entries) listed = listed || (options.windows ? SameName(known.value, folder) : known.value == folder);
		if (listed) continue;
		ours.entries.push_back(Entry{ "Path", folder });
		NoteName(plan.folders, folder);
	}
}

void AddCount(std::vector<std::string> &parts, size_t count, const char *one, const char *many)
{
	if (count > 0) parts.push_back(std::to_string(count) + " " + (count == 1 ? one : many));
}

// [Doruk-Aksoy] The first few names and how many more there are.
std::string NameList(const std::vector<std::string> &names, size_t shown)
{
	std::string out;
	for (size_t i = 0; i < names.size() && i < shown; ++i) out += (i > 0 ? ", " : "") + names[i];
	if (names.size() > shown) out += " and " + std::to_string(names.size() - shown) + " more";
	return out;
}

} // namespace

ImportSource ComputeImportSource(const ConfigText &text, const std::string &firstLine, const std::string &fileName)
{
	ImportSource source = { SourceKind::Unknown, 0 };
	if (const std::string *version = FindValue(text, "LastRun", "Version")) source.version = std::atof(version->c_str());

	const char *const line = "# This file was generated by ";
	const std::string writer = StartsWith(firstLine, line) ? firstLine.substr(std::strlen(line)) : "";
	const std::string name = Lower(fileName);
	bool hasGame = false;
	for (const ConfigSectionText &section : text) hasGame = hasGame || EndsWith(section.name, ".ConsoleVariables") || EndsWith(section.name, ".Bindings");

	if (StartsWith(writer, "ForkUnderA")) source.kind = SourceKind::Own;
	else if (StartsWith(writer, "Zandronum")) source.kind = SourceKind::Zandronum;
	else if (StartsWith(writer, "UZDoom") || StartsWith(writer, "GZDoom")) source.kind = SourceKind::GZDoom;
	else if (FindValue(text, "LastRun", "Version-fua") != nullptr || FindValue(text, "LastRun", "Version-FORKUNDERA") != nullptr) source.kind = SourceKind::Own;
	else if (FindValue(text, "LastRun", "Version-ZANDRONUM") != nullptr) source.kind = SourceKind::Zandronum;
	else if (name.empty()) source.kind = source.version >= 200 ? SourceKind::GZDoom : SourceKind::Unknown;
	else if (hasGame) source.kind = name.find("zandronum") != std::string::npos ? SourceKind::Zandronum : SourceKind::GZDoom;
	return source;
}

std::vector<configmerge::ConfigEntryText> ComputeMergedKeys(const std::vector<configmerge::ConfigEntryText> &imported, const std::vector<configmerge::ConfigEntryText> &ours)
{
	std::vector<Entry> merged = imported;
	for (const Entry &entry : ours)
		if (Lower(entry.value).find("fua_") != std::string::npos && FindEntry(merged, entry.key) == nullptr) merged.push_back(entry);
	return merged;
}

bool ComputeMovedMouse(ConfigSectionText &global)
{
	std::vector<Incoming> all;
	for (const Entry &entry : global.entries) all.push_back(Incoming{ "", entry.key, entry.value, entry.key, false });
	Scope scope(all, "");
	if (!TranslateWindowsMouse(scope, false)) return false;
	global.entries.clear();
	for (const Incoming &in : all) global.entries.push_back(Entry{ in.name, in.value });
	return true;
}

bool ComputeSameSettingValue(const std::string &a, const std::string &b)
{
	double x = 0, y = 0;
	if (ReadNumber(a, x) && ReadNumber(b, y)) return x - y < 0.0001 && y - x < 0.0001;
	return SameName(a, b);
}

ImportPlan ComputeImportPlan(const ConfigText &source, const ImportSource &from, const ConfigText &current, const ImportOptions &options)
{
	ImportPlan plan;
	PlanSettings(plan, source, from, current, options);
	std::string game, rest;
	for (const ConfigSectionText &section : source)
	{
		if (SameName(section.name, "IWADSearch.Directories") || SameName(section.name, "FileSearch.Directories"))
			PlanFolders(plan, section, current, options);
		else if (SplitSection(section.name, game, rest))
			PlanGameSection(plan, section, rest, from.kind, current);
	}
	return plan;
}

std::string ComputeImportSummary(const ImportPlan &plan)
{
	std::vector<std::string> parts;
	AddCount(parts, plan.settings.size(), "setting", "settings");
	AddCount(parts, plan.keys, "key", "keys");
	AddCount(parts, plan.modSettings, "mod setting", "mod settings");
	AddCount(parts, plan.aliases, "alias", "aliases");
	AddCount(parts, plan.folders.size(), "folder", "folders");
	return parts.empty() ? "nothing" : NameList(parts, parts.size());
}

std::vector<std::string> ComputeImportReview(const ImportPlan &plan)
{
	std::vector<std::string> lines;
	lines.push_back("Brings " + ComputeImportSummary(plan));
	if (!plan.modKeySections.empty()) lines.push_back("Mod keys: " + NameList(plan.modKeySections, 3));
	if (plan.unavailable > 0) lines.push_back("Left out, no use here: " + std::to_string(plan.unavailable));
	if (!plan.untouched.empty()) lines.push_back("Left out, never changed there: " + std::to_string(plan.untouched.size()));
	return lines;
}

} // namespace configimport
} // namespace zx
