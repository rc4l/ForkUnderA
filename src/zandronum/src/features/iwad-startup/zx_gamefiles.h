// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 rc4l

// [rc4l] The games in the IWAD folders that go by names of their own.
#ifndef ZX_GAMEFILES_H
#define ZX_GAMEFILES_H

#include <string>
#include <vector>

namespace zx { namespace gamefiles {

// [rc4l] The paths of the files right in these folders that may be such a game, which a worker may ask for: no FString, no engine state.
std::vector<std::string> List(const std::vector<std::string> &folders);

// [rc4l] Lists the IWAD folders again on a worker.
void Refresh();

// [rc4l] True once a listing has come in, its files checked as the startup dialog checks them.
bool Tick();

// [rc4l] The bare names of the games found last.
const std::vector<std::string> &Names();

}} // namespace zx::gamefiles

#endif // ZX_GAMEFILES_H
