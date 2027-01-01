// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/config-import: where other ports keep their inis, and which files of a folder are one.

#ifndef ZX_CONFIGLOCATE_COMPUTE_H
#define ZX_CONFIGLOCATE_COMPUTE_H

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace zx
{
namespace configimport
{

// [Doruk-Aksoy] An ini found, and the name of the port it belongs to.
struct FoundIni
{
	std::string path;
	std::string port;
};

// [Doruk-Aksoy] Lists the names in a folder, leaving them empty when it cannot be read.
typedef std::function<void(const std::string &folder, std::vector<std::string> &names)> FolderNames;

// [Doruk-Aksoy] The port a file name belongs to ("uzdoom_portable.ini" is UZDoom's), or "" when it is no port's ini.
std::string ComputeIniPort(const std::string &fileName);

// [Doruk-Aksoy] Every folder a port may keep its ini in: `roots`' own subfolder per port, then `folders` as they are.
std::vector<std::string> ComputeIniFolders(const std::vector<std::string> &roots, const std::vector<std::string> &folders);

// [Doruk-Aksoy] The inis those folders hold, one per port and folder, this user's own before a shared one.
std::vector<FoundIni> ComputeFindInis(const std::vector<std::string> &folders, const std::string &user, const FolderNames &list);

// [Doruk-Aksoy] What a list shows for a found ini within maxChars: the port, then the tail of its folder.
std::string ComputeIniLabel(const FoundIni &ini, size_t maxChars);

// [Doruk-Aksoy] The folder and the file name of a path, split at its last separator of either kind.
std::string ComputePathFolder(const std::string &path);
std::string ComputePathFile(const std::string &path);

// [Doruk-Aksoy] The first "<config>-before-import.ini", "-2", "-3" ... beside `config` that `exists` says is free.
std::string ComputeBackupPath(const std::string &config, const std::function<bool(const std::string &path)> &exists);

} // namespace configimport
} // namespace zx

#endif // ZX_CONFIGLOCATE_COMPUTE_H
