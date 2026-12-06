// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Helper processes on the platforms that start none (Linux, macOS, the browser), where a launch's GLDEFS programs are made in the engine itself.

#ifdef FUA_DILIGENT

#include "features/hwrender/diligent/dgplatform.h"
#include "features/hwrender/backendonly.h"

namespace zx { namespace hwrender {

std::string Fua_WriteHelperFile(const std::string &) { return ""; }
void Fua_RemoveHelperFile(const std::string &) {}
void *Fua_StartHelper(const std::vector<std::string> &) { return nullptr; }
bool Fua_HelperEnded(void *, int &) { return false; }
void Fua_LetGoOfHelper(void *) {}
bool RunAsGLHelper(int &) { return false; }

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
