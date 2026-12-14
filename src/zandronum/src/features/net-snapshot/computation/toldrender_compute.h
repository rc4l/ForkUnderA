// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute.h
//
// Description: Which of a mirror's render fields (translation, render style,
// alpha) the server's told values moved since the mirror last took them, and
// when an owed alpha is written, so a client script's own write stands until
// the server's next one, as a legacy client's copy did. Pure: ghostactor.cpp
// keeps what each mirror last took.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_TOLDRENDER_COMPUTE_H__
#define __SNAP_TOLDRENDER_COMPUTE_H__

#include "features/net-snapshot/format.h"	// SNAP_RS_*, DWORD, WORD

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The render fields a mirror writes from what the server told.
enum
{
	SNAP_TOLD_TRANSLATION	= 1,
	SNAP_TOLD_STYLE			= 2,
	SNAP_TOLD_ALPHA			= 4,
	SNAP_TOLD_RENDER		= 7,
};

// [Kaori-Chani] The fields a told render word and exact alpha moved from those a mirror last took,
// every one for a mirror that took none yet, as a new or remade one.
unsigned int ComputeToldRender(bool bFresh, DWORD lastWord, DWORD word, WORD lastExact,
	WORD exact);

// [Kaori-Chani] Whether an owed alpha is written this frame: at once, or under +INTERPOLATEALPHA
// once the tic's held alpha is the told one, so the blend starts at a tic.
bool ComputeToldAlphaPaid(bool bOwed, bool bBlend, bool bTicHoldsTold);

}} // namespace zx::netsnapshot

#endif
