// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The adapters behind features/zscript/compat: UZDoom's DPrintf levels and fileSystem object on FUA.

#include <cstdarg>
#include "features/zscript/compat/printf.h"
#include "features/zscript/compat/filesystem.h"

namespace zs {

void DPrintf(int level, const char *format, ...)
{
	if (level > DMSG_WARNING) return;
	va_list args;
	va_start(args, format);
	FString text;
	text.VFormat(format, args);
	va_end(args);
	::DPrintf("%s", text.GetChars());
}

static const LumpSource *Source;

void SetLumpSource(const LumpSource *source)
{
	Source = source;
}

const LumpSource *GetLumpSource()
{
	return Source;
}

FileSystem fileSystem;

int FileSystem::CheckNumForFullName(const char *name, bool, int, bool) const
{
	return Source != nullptr ? Source->FindFullName(name) : -1;
}

int FileSystem::GetFileContainer(int lump) const
{
	return Source != nullptr && lump >= 0 ? Source->Container(lump) : -1;
}

int FileSystem::FileLength(int lump) const
{
	return Source != nullptr && lump >= 0 ? Source->Length(lump) : 0;
}

void FileSystem::ReadFile(int lump, void *dest) const
{
	if (Source != nullptr && lump >= 0) Source->Read(lump, dest);
}

std::string FileSystem::GetFileFullPath(int lump) const
{
	if (Source == nullptr || lump < 0) return std::string();
	const int container = Source->Container(lump);
	return std::string(Source->ContainerName(container).GetChars()) + ":" + Source->FullName(lump).GetChars();
}

FString FileSystem::GetFileFullName(int lump, bool) const
{
	return Source != nullptr && lump >= 0 ? Source->FullName(lump) : FString();
}

const char *FileSystem::GetResourceFileFullName(int container) const
{
	static FString name;
	name = Source != nullptr ? Source->ContainerName(container) : FString();
	return name.GetChars();
}

void FileSystem::NoteInclude(int lump) const
{
	if (Source != nullptr) Source->Included(lump);
}

} // namespace zs
