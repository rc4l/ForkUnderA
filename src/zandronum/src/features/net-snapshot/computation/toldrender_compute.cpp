// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute.cpp
//
// Description: A mirror's told render fields. See toldrender_compute.h.
//
//-----------------------------------------------------------------------------

#include "toldrender_compute.h"

unsigned int zx::netsnapshot::ComputeToldRender(bool bFresh, DWORD lastWord, DWORD word,
	WORD lastExact, WORD exact)
{
	if (bFresh)
		return SNAP_TOLD_RENDER;
	const DWORD moved = lastWord ^ word;
	unsigned int told = 0;
	if ((moved & (SNAP_RS_TRANS_MASK | (SNAP_RS_TRANSTYPE_MASK << SNAP_RS_TRANSTYPE_SHIFT))) != 0)
		told |= SNAP_TOLD_TRANSLATION;
	if ((moved & (SNAP_RS_STYLE_MASK << SNAP_RS_STYLE_SHIFT)) != 0)
		told |= SNAP_TOLD_STYLE;
	if (((moved & (SNAP_RS_ALPHA_MASK << SNAP_RS_ALPHA_SHIFT)) != 0) || (lastExact != exact))
		told |= SNAP_TOLD_ALPHA;
	return told;
}

bool zx::netsnapshot::ComputeToldAlphaPaid(bool bOwed, bool bBlend, bool bTicHoldsTold)
{
	if (bOwed == false)
		return false;
	return (bBlend == false) || bTicHoldsTold;
}
