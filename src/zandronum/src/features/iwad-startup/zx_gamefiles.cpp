// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 rc4l

#include "features/iwad-startup/zx_gamefiles.h"

#include "d_main.h"
#include "features/fileio/computation/diskfile_compute.h"
#include "features/iwad-startup/computation/gamefile_compute.h"
#include "features/wad-folders/zx_wadfolders.h"
#include "features/wad-library/computation/wadlibrary_compute.h"
#include "cmdlib.h"
#include "resourcefiles/resourcefile.h"
#include "w_wad.h"

#include <chrono>
#include <future>
#include <memory>
#include <stdio.h>

namespace
{

// [rc4l] A file that may be a game, looked into once and not again until it changes.
struct GameFile
{
	std::string path, iwadinfo;
	long long size, mtime;
	bool archive, judged, game;
};

std::future<std::vector<GameFile> > g_listing;
bool g_again;
std::vector<GameFile> g_files;
std::vector<std::string> g_names;

bool IsGameWad(const std::string &path)
{
	FILE *file = fopen(path.c_str(), "rb");
	if (file == NULL)
		return false;
	std::string head(zx::kWadHeadBytes, '\0'), directory;
	head.resize(fread(&head[0], 1, head.size(), file));
	long long offset = 0;
	size_t bytes = 0;
	if (zx::ComputeIwadDirectory(head, offset, bytes) && bytes > 0 && fseek(file, static_cast<long>(offset), SEEK_SET) == 0)
	{
		directory.resize(bytes);
		directory.resize(fread(&directory[0], 1, bytes, file));
	}
	fclose(file);
	return zx::ComputeHasPalette(directory);
}

// [rc4l] On the worker: every file listed, with what was known of the unchanged ones, and the IWADINFO of a new .ipk7, which may take unpacking much of it.
std::vector<GameFile> Look(const std::vector<std::string> &folders, const std::vector<GameFile> &before)
{
	const std::vector<std::string> paths = zx::gamefiles::List(folders);
	std::vector<GameFile> out;
	for (size_t i = 0; i < paths.size(); ++i)
	{
		GameFile file = { paths[i], "", 0, 0, false, false, false };
		zx::ComputeFileStamp(file.path, file.size, file.mtime);
		for (size_t j = 0; j < before.size() && !file.judged; ++j)
		{
			if (before[j].path == file.path && before[j].size == file.size && before[j].mtime == file.mtime)
				file = before[j];
		}
		if (!file.judged && zx::IsGameName(file.path))
			file.archive = Read7ZLump(file.path.c_str(), "IWADINFO", file.iwadinfo);
		out.push_back(file);
	}
	return out;
}

} // namespace

namespace zx { namespace gamefiles {

std::vector<std::string> List(const std::vector<std::string> &folders)
{
	std::vector<std::string> out;
	for (size_t i = 0; i < folders.size(); ++i)
	{
		std::vector<WadFolderEntry> entries;
		if (folders[i].empty() || !wadfolders::ListFolder(folders[i], entries))
			continue;
		const std::string prefix = (folders[i][folders[i].size() - 1] == '/') ? folders[i] : folders[i] + "/";
		for (size_t j = 0; j < entries.size(); ++j)
		{
			const std::string &name = entries[j].name;
			if (entries[j].directory || IsKnownIwadName(name))
				continue;
			if (IsGameName(name) || (IsWadName(name) && IsGameWad(prefix + name)))
				out.push_back(prefix + name);
		}
	}
	return out;
}

void Refresh()
{
	// [rc4l] One asked for during a listing follows it, since that one may have passed the file already.
	g_again = g_listing.valid();
	if (!g_again)
		g_listing = std::async(std::launch::async, Look, FIWadManager::SearchFolders(), g_files);
}

bool Tick()
{
	if (!g_listing.valid() || g_listing.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return false;
	g_files = g_listing.get();
	std::unique_ptr<FIWadManager> games;
	g_names.clear();
	for (size_t i = 0; i < g_files.size(); ++i)
	{
		GameFile &file = g_files[i];
		if (!file.judged)
		{
			if (!games)
			{
				games.reset(new FIWadManager);
				games->ParseIWadInfos(Wads.GetWadFullName(0));
			}
			file.game = file.archive ? games->IsGame(file.path.c_str(), file.iwadinfo) : games->IsGame(file.path.c_str());
			file.judged = true;
		}
		const std::string name = ExtractFileBase(file.path.c_str(), true).GetChars();
		if (file.game && ComputeNameIndex(g_names, name) < 0)
			g_names.push_back(name);
	}
	if (g_again)
		Refresh();
	return true;
}

const std::vector<std::string> &Names()
{
	return g_names;
}

}} // namespace zx::gamefiles
