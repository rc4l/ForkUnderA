// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/texflags_compute.h"

namespace zx { namespace hwrender {

unsigned ComputePieceTexFlags(const PieceTexInputs &in)
{
	unsigned f = 0;
	if (in.stencil) f |= kTexFlagStencil;
	if (in.alphaTest) f |= kTexFlagAlphaTest;
	if (in.hud) f |= kTexFlagHud;
	if (in.level) f |= kTexFlagLevel;
	if (in.inverse) f |= kTexFlagInverse;
	if (in.colorBlend) f |= kTexFlagColorBlend;
	if (in.fogLayer) f |= kTexFlagFogLayer;
	if (in.fogBoundary) f |= kTexFlagFogBoundary;
	if (in.fogPass) f |= kTexFlagFogPass;
	if (in.noMarks) f |= kTexFlagNoMarks;
	if (in.additive && !in.level) f |= kTexFlagAdditive;
	f |= ((unsigned)in.fuzz & kTexFlagFuzzMask) << kTexFlagFuzzShift;
	f |= ((unsigned)in.cullFace & kTexFlagCullMask) << kTexFlagCullShift;
	// [Doruk-Aksoy] 1 fades, 2 turns white, 3 fades a fuzz (zx::viewfog::BlendStyle), each in the bits its kind of piece has free; a level surface is only ever 0 or 1.
	if (in.fogStyle == 1) f |= in.level ? kTexFlagFogHigh : kTexFlagFogFade;
	else if (!in.level && in.fogStyle == 2) f |= kTexFlagFogHigh;
	else if (!in.level && in.fogStyle == 3) f |= kTexFlagFogFade | kTexFlagFogHigh;
	return f;
}

int ComputeTexFlagsFogStyle(unsigned flags)
{
	const bool high = (flags & kTexFlagFogHigh) != 0;
	if ((flags & kTexFlagLevel) != 0) return high ? 1 : 0;
	const bool fade = (flags & kTexFlagFogFade) != 0;
	return high ? (fade ? 3 : 2) : (fade ? 1 : 0);
}

}} // namespace zx::hwrender
