// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-import/computation/configlocate_compute.h"

#include <cctype>

namespace zx
{
namespace configimport
{

namespace
{

// [Doruk-Aksoy] The ports read, by the name their files start with and their folder's name.
struct Port { const char *file, *name; };
const Port kPorts[] = {
	{ "zandronum", "Zandronum" }, { "uzdoom", "UZDoom" }, { "gzdoom", "GZDoom" }, { "q-zandronum", "Q-Zandronum" },
	{ "lzdoom", "LZDoom" }, { "vkdoom", "VKDoom" }, { "zdoom", "ZDoom" },
};

std::string Lower(const std::string &text)
{
	std::string out = text;
	for (char &c : out) c = (char)std::tolower((unsigned char)c);
	return out;
}

// [Doruk-Aksoy] What follows the port's name in an ini's, without the extension: "", "_portable" or "-user".
bool IniSuffix(const std::string &fileName, const Port &port, std::string &suffix)
{
	const std::string name = Lower(fileName), head = port.file;
	if (name.size() < head.size() + 4 || name.compare(0, head.size(), head) != 0 || name.compare(name.size() - 4, 4, ".ini") != 0) return false;
	suffix = name.substr(head.size(), name.size() - head.size() - 4);
	return suffix.empty() || suffix == "_portable" || suffix[0] == '-';
}

// [Doruk-Aksoy] Which of a port's inis in one folder is read first there: the portable one, this user's, the shared one, then another user's.
int SuffixRank(const std::string &suffix, const std::string &user)
{
	if (suffix == "_portable") return 0;
	if (suffix == "-" + Lower(user)) return 1;
	return suffix.empty() ? 2 : 3;
}

std::string Join(const std::string &folder, const std::string &name)
{
	const char last = folder.empty() ? '/' : folder[folder.size() - 1];
	return last == '/' || last == '\\' ? folder + name : folder + "/" + name;
}

} // namespace

std::string ComputeIniPort(const std::string &fileName)
{
	std::string suffix;
	for (const Port &port : kPorts)
		if (IniSuffix(fileName, port, suffix)) return port.name;
	return "";
}

std::vector<std::string> ComputeIniFolders(const std::vector<std::string> &roots, const std::vector<std::string> &folders)
{
	std::vector<std::string> all;
	const auto add = [&all](const std::string &folder)
	{
		for (const std::string &known : all)
			if (known == folder) return;
		if (!folder.empty()) all.push_back(folder);
	};
	for (const std::string &root : roots)
	{
		if (root.empty()) continue;
		for (const Port &port : kPorts)
		{
			add(Join(root, port.name));
			add(Join(root, port.file));
		}
	}
	for (const std::string &folder : folders) add(folder);
	return all;
}

std::vector<FoundIni> ComputeFindInis(const std::vector<std::string> &folders, const std::string &user, const FolderNames &list)
{
	std::vector<FoundIni> found;
	for (const std::string &folder : folders)
	{
		std::vector<std::string> names;
		list(folder, names);
		for (const Port &port : kPorts)
		{
			std::string best, suffix;
			int bestRank = 4;
			for (const std::string &name : names)
			{
				if (!IniSuffix(name, port, suffix)) continue;
				const int rank = SuffixRank(suffix, user);
				if (rank >= bestRank) continue;
				bestRank = rank;
				best = name;
			}
			if (best.empty()) continue;
			// [Doruk-Aksoy] A disk that ignores case lists one folder under both spellings of the port's name.
			const std::string path = Join(folder, best);
			bool known = false;
			for (const FoundIni &ini : found) known = known || Lower(ini.path) == Lower(path);
			if (!known) found.push_back(FoundIni{ path, port.name });
		}
	}
	return found;
}

std::string ComputeIniLabel(const FoundIni &ini, size_t maxChars)
{
	const std::string folder = ComputePathFolder(ini.path), head = ini.port + " (";
	const size_t used = head.size() + 1;
	if (used + folder.size() <= maxChars) return head + folder + ")";
	if (used + 4 > maxChars) return ini.port;
	return head + "..." + folder.substr(folder.size() - (maxChars - used - 3)) + ")";
}

std::string ComputePathFolder(const std::string &path)
{
	const size_t cut = path.find_last_of("/\\");
	return cut == std::string::npos ? "" : path.substr(0, cut);
}

std::string ComputePathFile(const std::string &path)
{
	return path.substr(path.find_last_of("/\\") + 1);
}

std::string ComputeBackupPath(const std::string &config, const std::function<bool(const std::string &path)> &exists)
{
	const size_t dot = Lower(config).rfind(".ini");
	const std::string stem = config.substr(0, dot) + "-before-import";
	std::string path = stem + ".ini";
	for (int n = 2; exists(path); ++n) path = stem + "-" + std::to_string(n) + ".ini";
	return path;
}

} // namespace configimport
} // namespace zx
