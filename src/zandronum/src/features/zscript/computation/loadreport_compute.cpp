// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/loadreport_compute.h"

namespace zs {

namespace {

// [rc4l] Each kind's name, and its count's words in a summary, singular then plural.
struct KindWords
{
	const char *name;
	const char *one;
	const char *many;
};

const KindWords Words[int(WarnKind::Count)] = {
	{ "refused", "refused call", "refused calls" },
	{ "stub-gameplay", "gameplay stub", "gameplay stubs" },
	{ "stub-cosmetic", "cosmetic stub", "cosmetic stubs" },
	{ "shadow", "field the engine ignores", "fields the engine ignores" },
	{ "standin", "class FUA never runs", "classes FUA never runs" },
	{ "body", "function that failed to compile", "functions that failed to compile" },
	{ "skipped", "skipped lump", "skipped lumps" },
	{ "never-runs", "override that never runs", "overrides that never run" },
	{ "consoleplayer", "function reading consoleplayer in play", "functions reading consoleplayer in play" },
	{ "netfield", "replicated field FUA cannot send", "replicated fields FUA cannot send" },
};

} // namespace

const char *ComputeWarnKindName(WarnKind kind)
{
	return Words[int(kind)].name;
}

std::string ComputeWarningText(WarnKind kind, const std::string &subject, const std::string &where)
{
	std::string text = std::string(ComputeWarnKindName(kind)) + " " + subject;
	if (!where.empty()) text += " (" + where + ")";
	return text;
}

std::string ComputeWarningLine(const std::string &mod, WarnKind kind, const std::string &subject, const std::string &where)
{
	return "zscript warning: " + mod + ": " + ComputeWarningText(kind, subject, where);
}

std::string ComputeLoadCounts(const int (&counts)[int(WarnKind::Count)])
{
	std::string parts;
	for (int i = 0; i < int(WarnKind::Count); i++)
	{
		if (counts[i] == 0) continue;
		if (!parts.empty()) parts += ", ";
		parts += std::to_string(counts[i]) + " " + (counts[i] == 1 ? Words[i].one : Words[i].many);
	}
	return parts;
}

std::string ComputeLoadSummary(const std::string &mod, const int (&counts)[int(WarnKind::Count)])
{
	const std::string parts = ComputeLoadCounts(counts);
	if (parts.empty()) return parts;
	return "zscript: " + mod + ": " + parts + "; fua_zs_warnings lists them";
}

std::string ComputeStubMessage(WarnKind kind, const std::string &function)
{
	switch (kind)
	{
	case WarnKind::Refused: return "zscript: " + function + " is refused by NetsafeZScript, so it does nothing";
	case WarnKind::Body: return "zscript: " + function + " failed to compile, so it does nothing";
	default: return "zscript: " + function + " is not in FUA yet, so it does nothing";
	}
}

std::string ComputeWarningPlace(const std::string &file, int line)
{
	const size_t colon = file.rfind(':');
	return (colon == std::string::npos ? file : file.substr(colon + 1)) + ":" + std::to_string(line);
}

} // namespace zs
