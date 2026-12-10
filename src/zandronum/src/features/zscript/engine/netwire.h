// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's side of the script field wire.
#pragma once

namespace zs {

// [rc4l] Gives the wire the engine's net ids and states, and features/net-snapshot the fields, before a load.
void InstallNetWireHooks();

} // namespace zs
