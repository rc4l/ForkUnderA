// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Settings, keys and folders taken from another port's ini, from the startup dialog, the Options menu or the console.

#ifndef ZX_CONFIGIMPORT_H
#define ZX_CONFIGIMPORT_H

#include "features/config-import/computation/configlocate_compute.h"

#include <string>
#include <vector>

class FKeyBindings;

namespace zx { namespace configimport {

// [Doruk-Aksoy] The inis the IWAD dialog offers to import: none once one is imported, when we have an ini already, or on a server.
const std::vector<FoundIni> &StartupInis();

// [Doruk-Aksoy] Whether the IWAD dialog must show whatever else decides it: it has an ini to offer, or has just imported one.
bool StartupAsks();

// [Doruk-Aksoy] Whether this launch found no ini of ours, so the IWAD dialog has an import section.
bool StartupHasSection();

// [Doruk-Aksoy] Imports before the game's own setup, so nothing needs a restart; `carried` is ImportOptions' and `note` says what came over or what went wrong.
bool ImportAtStartup(const std::string &path, bool carried, std::string &note);

// [Doruk-Aksoy] Asks for an old port's folder over `owner` and puts the ini it holds in `path`, with `note` set when it holds none.
bool PickIni(void *owner, std::string &path, std::string &note);

// [Doruk-Aksoy] Gives keys a startup import brought our own new commands on the keys it left free, as a running game's import does; `defaults` holds our default keys.
void MergeStartupKeys(const char *section, FKeyBindings &defaults);

// [Doruk-Aksoy] Whether the config at `path` is another port's that -fua_importconfig asks to import, so it is not loaded as ours.
bool IsCarriedConfig(const char *path);

// [Doruk-Aksoy] With -fua_importconfig, which the browser page starts the engine with: imports such a config into the new one, or turns our own from Windows to this system's mouse.
void ImportCarriedConfig();

// [Doruk-Aksoy] What the last startup import said, for the dialog that opens again after it.
const std::string &StartupNote();

}} // namespace zx::configimport

#endif // ZX_CONFIGIMPORT_H
