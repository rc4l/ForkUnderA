// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/config-import: what another port's ini brings into ours, decided without the engine.

#ifndef ZX_CONFIGIMPORT_COMPUTE_H
#define ZX_CONFIGIMPORT_COMPUTE_H

#include "features/config-merge/computation/configmerge_compute.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace zx
{
namespace configimport
{

typedef configmerge::ConfigText ConfigText;
typedef configmerge::ConfigSectionText ConfigSectionText;

// [Doruk-Aksoy] Whose numbering and defaults an ini follows; GZDoom, LZDoom and UZDoom are one family told apart by version.
enum class SourceKind
{
	Unknown,	// [Doruk-Aksoy] not a port's ini
	Own,		// [Doruk-Aksoy] ForkUnderA's own
	Zandronum,
	GZDoom,
};

struct ImportSource
{
	SourceKind kind;
	double version;	// [Doruk-Aksoy] [LastRun] Version, 0 when it has none
};

// [Doruk-Aksoy] The port that wrote an ini, by its first line, then its version markers, then, when it has a file name, by that and its sections.
ImportSource ComputeImportSource(const ConfigText &text, const std::string &firstLine, const std::string &fileName);

// [Doruk-Aksoy] The section a setting of ours is saved in, None for one an import leaves alone.
enum class SettingHome
{
	None,
	Global,
	Console,
	Player,
};

struct SettingInfo
{
	std::string name;	// [Doruk-Aksoy] ours, where the looked-up name was an old one for it
	SettingHome home;
	std::string defaultValue;
};

// [Doruk-Aksoy] Fills info for a setting this engine has, false for any other name.
typedef std::function<bool(const std::string &name, SettingInfo &info)> SettingLookup;

struct ImportOptions
{
	bool includeUntouched;		// [Doruk-Aksoy] also take the values the old port's player never changed
	bool windows;				// [Doruk-Aksoy] mouse motion is prescaled differently there
	bool carried;				// [Doruk-Aksoy] the ini comes from another computer, whose screen, renderer, sound device and connection stay behind
	std::string game;			// [Doruk-Aksoy] whose value wins for a setting we keep once and the old port kept per game
	std::string sourceFolder;	// [Doruk-Aksoy] what the old ini's $PROGDIR was, or empty when unknown
	SettingLookup lookup;
	std::function<bool(const std::string &folder)> folderExists;
};

struct ImportedSetting
{
	std::string name;
	std::string value;
	std::string from;	// [Doruk-Aksoy] the old port's name for it
};

struct ImportPlan
{
	ConfigText sections;					// [Doruk-Aksoy] every section of ours the import changes, whole
	std::vector<ImportedSetting> settings;
	std::vector<std::string> untouched;		// [Doruk-Aksoy] left out because the player never changed them and our default differs
	std::vector<std::string> modKeySections;
	std::vector<std::string> folders;
	size_t unavailable = 0;					// [Doruk-Aksoy] settings with no working counterpart here
	size_t keys = 0;
	size_t modSettings = 0;
	size_t aliases = 0;
};

// [Doruk-Aksoy] What importing `source` over `current` changes.
ImportPlan ComputeImportPlan(const ConfigText &source, const ImportSource &from, const ConfigText &current, const ImportOptions &options);

// [Doruk-Aksoy] A section's keys after an import: the old port's, and ours on a key it left free whose command only we have.
std::vector<configmerge::ConfigEntryText> ComputeMergedKeys(const std::vector<configmerge::ConfigEntryText> &imported, const std::vector<configmerge::ConfigEntryText> &ours);

// [Doruk-Aksoy] Turns our own [GlobalSettings] as Windows saved it into one whose mouse turns as far elsewhere, false when Windows did not save it.
bool ComputeMovedMouse(ConfigSectionText &global);

// [Doruk-Aksoy] Whether two saved values mean the same, however each port writes numbers and booleans.
bool ComputeSameSettingValue(const std::string &a, const std::string &b);

// [Doruk-Aksoy] The plan's one-line summary, and the longer lines the review menu shows.
std::string ComputeImportSummary(const ImportPlan &plan);
std::vector<std::string> ComputeImportReview(const ImportPlan &plan);

} // namespace configimport
} // namespace zx

#endif // ZX_CONFIGIMPORT_COMPUTE_H
