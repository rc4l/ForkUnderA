// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which DECORATE lumps each of LoadActors' passes reads around mods' ZSCRIPT.
#pragma once

namespace zs {

// [rc4l] One pass over every lump without mod scripts; with them, the engine's lumps before the scripts and the rest after.
enum class DecoratePass { All, Engine, Mods };

inline bool ComputeDecoratePassReads(DecoratePass pass, bool engineOwned)
{
	return pass == DecoratePass::All || (pass == DecoratePass::Engine) == engineOwned;
}

} // namespace zs
