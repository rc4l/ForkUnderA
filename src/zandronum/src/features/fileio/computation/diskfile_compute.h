// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A file's size and modified time, and a small file written whole, for the features that each kept their own copy.

#ifndef ZX_DISKFILE_COMPUTE_H
#define ZX_DISKFILE_COMPUTE_H

#include <string>

namespace zx {

// [Doruk-Aksoy] The size and modified time (seconds) of the file at path, past 2 GB too; false when there is none.
bool ComputeFileStamp(const std::string &path, long long &size, long long &mtime);

// [Doruk-Aksoy] Writes text as the whole of the file at path, false when it cannot be opened or written.
bool ComputeWriteWholeFile(const std::string &path, const std::string &text);

} // namespace zx

#endif // ZX_DISKFILE_COMPUTE_H
