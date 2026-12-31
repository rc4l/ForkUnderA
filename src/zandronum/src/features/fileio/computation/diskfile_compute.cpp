// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fileio/computation/diskfile_compute.h"

#include <cstdio>
#include <sys/types.h>
#include <sys/stat.h>

namespace zx {

bool ComputeFileStamp(const std::string &path, long long &size, long long &mtime)
{
#ifdef _WIN32
	struct _stat64 info;
	const bool found = _stat64(path.c_str(), &info) == 0;
#else
	struct stat info;
	const bool found = stat(path.c_str(), &info) == 0;
#endif
	if (!found) return false;
	size = static_cast<long long>(info.st_size);
	mtime = static_cast<long long>(info.st_mtime);
	return true;
}

bool ComputeWriteWholeFile(const std::string &path, const std::string &text)
{
	FILE *const file = fopen(path.c_str(), "wb");
	if (file == nullptr) return false;
	const bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
	// [Doruk-Aksoy] A full disk may show only at the close, which flushes.
	return (fclose(file) == 0) && written;
}

} // namespace zx
