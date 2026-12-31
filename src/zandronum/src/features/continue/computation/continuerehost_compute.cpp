// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/continue/computation/continuerehost_compute.h"

namespace zx
{

namespace
{

std::string LastPart(const std::string &path)
{
	return path.substr(path.find_last_of("/\\") + 1);
}

bool HasFolder(const std::string &path)
{
	return path.find_first_of("/\\") != std::string::npos;
}

} // namespace

ContinueRecord ComputeRehostFiles(const ContinueRecord &hosted, bool (*exists)(const std::string &path),
	bool (*same)(const std::string &a, const std::string &b))
{
	ContinueRecord files;
	files.iwad = hosted.host.iwad.empty() ? hosted.iwad : LastPart(hosted.host.iwad);
	if (HasFolder(hosted.host.iwad) && exists(hosted.host.iwad))
		files.iwadPath = hosted.host.iwad;
	else if (files.iwad == hosted.iwad)
		files.iwadHash = hosted.iwadHash;

	for (const std::string &path : hosted.host.pwads)
	{
		const bool there = HasFolder(path) && exists(path);
		ContinueRecord::Wad file;
		file.name = LastPart(path);
		file.path = path;
		for (const ContinueRecord::Wad &known : hosted.wads)
		{
			if (there || known.name != LastPart(path))
				continue;
			if (HasFolder(path) && !same(known.path, path))
			{
				file.name = path;
				continue;
			}
			file = known;
			if (HasFolder(known.path) && exists(known.path))
				file.hash.clear();
		}
		files.wads.push_back(file);
	}
	return files;
}

ContinueRehostStep DecideContinueRehost(const ContinueRehostInputs &in)
{
	// Missing beats different: a restart cannot conjure a file, so it would cost the player their
	// map to arrive at the same refusal.
	if (in.filesFound == false)
		return ContinueRehostStep::RefuseMissing;

	if (in.filesMatchOurs)
		return ContinueRehostStep::Host;

	return ContinueRehostStep::ReloadThenHost;
}

} // namespace zx
