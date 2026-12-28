// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Filename: filename_compute.h
//
// Description: Which names the module's files may take, apart from the folder they land in.
//

#ifndef ZX_FILENAME_COMPUTE_H
#define ZX_FILENAME_COMPUTE_H

#include <string>

namespace zx { namespace netsnapshot {

// [Kaori-Chani] True for a name that is empty, a path, or a device Windows opens instead.
bool ComputeSnapFileNameBad(const std::string &name);

}} // namespace zx::netsnapshot

#endif
