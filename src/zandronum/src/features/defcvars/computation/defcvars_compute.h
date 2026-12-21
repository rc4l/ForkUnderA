// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DEFCVARS's rules, from uzdoom@2b05bfed68 and its later d_defcvars.cpp: which lumps and versions load, how old names map, and which cvars may take a new default.

#ifndef ZX_DEFCVARS_COMPUTE_H
#define ZX_DEFCVARS_COMPUTE_H

#include <string>

namespace zx { namespace defcvars {

// [Doruk-Aksoy] The versions a lump may declare: UZDoom's oldest and its ENGINELASTRUNVERSION at the port.
const int kMinVersion = 219;
const int kMaxVersion = 234;

enum class VersionCheck { Ok, TooOld, TooNew };
VersionCheck ComputeDefcvarsVersion(int version);

// [Doruk-Aksoy] Whether a DEFCVARS lump in file `file` loads: only the engine's files and the IWAD's, up to `lastEngineFile`.
bool ComputeDefcvarsFileAllowed(int file, int lastEngineFile);

// [Doruk-Aksoy] The cvar an entry names in a lump of `version`: lower-cased before 220, UZDoom's vid_gamma and vid_fullscreen as FUA's gamma and fullscreen, empty for a removed cvar (cd_drive before 220, mouse_sensitivity and m_noprescale before 221).
std::string ComputeDefcvarsName(const std::string &name, int version);

// [Doruk-Aksoy] Whether `name` is one of the machine-bound cvars UZDoom never lets DEFCVARS set, case ignored.
bool ComputeDefcvarsBlocklisted(const std::string &name);

// [Doruk-Aksoy] Whether `name` is netcode's, which no DEFCVARS may change: one no script may set, one the netcode sends (userinfo or serverinfo), a snapshot, transport or server setting by its prefix, or one of the client's network settings; case ignored.
bool ComputeDefcvarsNetcode(const std::string &name, bool noSetByAcs, bool userInfo, bool serverInfo);

enum class Verdict { Set, Blocked, Netcode, NotArchived, Unknown };

// [Doruk-Aksoy] What an entry does: a blocklisted or protected (no-set, password, dev or diagnostics) cvar is refused, then a netcode one, and a cvar the config does not keep is skipped.
Verdict ComputeDefcvarsVerdict(bool blocklisted, bool netcode, bool exists, bool isProtected, bool archived);

}} // namespace zx::defcvars

#endif // ZX_DEFCVARS_COMPUTE_H
