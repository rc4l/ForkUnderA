// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/loadreport.h"
#include "features/zscript/zscript.h"
#include "features/zscript/compat/filesystem.h"
#include <algorithm>
#include "features/zscript/compat/printf.h"

namespace zs {

namespace {

TArray<LoadWarning> Warnings;

FString LineOf(const LoadWarning &w)
{
	return ComputeWarningLine(ModName(w.Container).GetChars(), w.Kind, w.Subject.GetChars(), w.Where.GetChars()).c_str();
}

} // namespace

void AddLoadWarning(int container, WarnKind kind, const FString &subject, const FString &where)
{
	if (container <= 0) return;
	for (const auto &w : Warnings)
	{
		if (w.Container == container && w.Kind == kind && w.Subject.CompareNoCase(subject) == 0) return;
	}
	Warnings.Push({ container, kind, subject, where });
}

const TArray<LoadWarning> &LoadWarnings()
{
	return Warnings;
}

void ClearLoadWarnings()
{
	Warnings.Clear();
}

FString ModName(int container)
{
	FString name = fileSystem.GetResourceFileFullName(container);
	const long slash = std::max(name.LastIndexOf('/'), name.LastIndexOf('\\'));
	return slash < 0 ? name : name.Mid(slash + 1);
}

void PrintLoadSummaries()
{
	TArray<int> containers;
	for (const auto &w : Warnings)
	{
		if (containers.Find(w.Container) == containers.Size()) containers.Push(w.Container);
	}
	for (int container : containers)
	{
		int counts[int(WarnKind::Count)] = {};
		for (const auto &w : Warnings)
		{
			if (w.Container != container) continue;
			counts[int(w.Kind)]++;
			Printf(PRINT_LOG, "%s\n", LineOf(w).GetChars());
		}
		Printf(TEXTCOLOR_ORANGE "%s\n", ComputeLoadSummary(ModName(container).GetChars(), counts).c_str());
	}
}

std::vector<std::string> ModWarningLines()
{
	std::vector<int> containers;
	for (const auto &w : Warnings)
	{
		if (std::find(containers.begin(), containers.end(), w.Container) == containers.end()) containers.push_back(w.Container);
	}
	std::vector<std::string> lines;
	for (int container : containers)
	{
		int counts[int(WarnKind::Count)] = {};
		for (const auto &w : Warnings) if (w.Container == container) counts[int(w.Kind)]++;
		lines.push_back(std::string(ModName(container).GetChars()) + ": " + ComputeLoadCounts(counts));
	}
	return lines;
}

void PrintLoadWarnings()
{
	if (Warnings.Size() == 0) Printf("zscript: no mod's script met anything FUA stubs, refuses or left out\n");
	for (const auto &w : Warnings) Printf("%s\n", LineOf(w).GetChars());
}

} // namespace zs
