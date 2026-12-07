// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/morphflags_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeMorphRefusedByInvuln(bool invulnerable, bool selfActivated, int style)
{
	if (!invulnerable || (style & kMorphIgnoreInvuln))
		return false;
	return !selfActivated || !(style & kMorphWhenInvulnerable);
}

bool ComputeUnmorphRefusedByInvuln(bool invulnerable, bool selfActivated, int morphStyle, int unmorphFlags)
{
	if (!invulnerable || (unmorphFlags & kMorphIgnoreInvuln))
		return false;
	return !selfActivated || !((morphStyle & kMorphWhenInvulnerable) || (unmorphFlags & kMorphStandardUndoing));
}

bool ComputeMorphRemovesArmor(int style)
{
	return !(style & kMorphKeepArmor);
}

bool ComputeMorphTransfersTranslation(int style, bool morphedDontTranslate)
{
	return (style & kMorphTransferTranslation) && !morphedDontTranslate;
}

}} // namespace zx::decorateuzdoom
