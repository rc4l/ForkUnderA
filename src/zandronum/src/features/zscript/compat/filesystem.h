// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's fileSystem object as the ported compiler uses it, over a lump source the engine or a headless test installs.
#pragma once

#include <string>
#include <vector>
#include "zstring.h"

namespace zs {

// [rc4l] Where the compiler's lumps come from; container 0 holds the engine's own script library, which may declare natives.
struct LumpSource
{
	virtual ~LumpSource() = default;
	virtual int FindFullName(const char *name) const = 0;
	virtual int Container(int lump) const = 0;
	virtual int Length(int lump) const = 0;
	virtual void Read(int lump, void *dest) const = 0;
	virtual FString FullName(int lump) const = 0;
	virtual FString ContainerName(int container) const = 0;
	// [rc4l] The root ZSCRIPT lumps a load compiles, in load order: the library's in container 0, then each mod's.
	virtual std::vector<int> ScriptRoots() const = 0;
	// [rc4l] Told of each lump a script includes, which the engine authenticates for sv_pure as it does DECORATE's includes.
	virtual void Included(int lump) const {}
	// [rc4l] The lumps a load reads beside its scripts by short name, such as FUANET, in load order.
	virtual std::vector<int> LumpsNamed(const char *name) const { return {}; }
};

// [rc4l] The source the compiler reads from; null reads as an empty file system.
void SetLumpSource(const LumpSource *source);
const LumpSource *GetLumpSource();

class FileSystem
{
public:
	int CheckNumForFullName(const char *name, bool trynormal = false, int namespc = 0, bool ignoreext = false) const;
	int GetFileContainer(int lump) const;
	int FileLength(int lump) const;
	void ReadFile(int lump, void *dest) const;
	std::string GetFileFullPath(int lump) const;
	FString GetFileFullName(int lump, bool returnshort = true) const;
	// [rc4l] The container's name in a buffer that holds until the next call, for a printf argument.
	const char *GetResourceFileFullName(int container) const;
	// [rc4l] Passes an included lump on to the lump source.
	void NoteInclude(int lump) const;
};

extern FileSystem fileSystem;

} // namespace zs
