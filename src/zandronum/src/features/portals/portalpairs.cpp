// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/portals/portalpairs.h"

#include "features/portals/computation/portals_compute.h"
#include "features/portals/portals.h"

#include "p_local.h"
#include "r_state.h"
#include "templates.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace zx::portaltable;

static std::vector<unsigned> g_pairs;		// the slots in linePortals
static std::vector<uint8_t> g_nearPair;		// by blockmap cell
static bool g_pairMoves;					// a polyobject carries one, so no cell says it is far

void P_ListPairedPortals()
{
	g_pairs.clear();
	g_nearPair.clear();
	g_pairMoves = false;
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		const FLinePortal &p = linePortals[i];
		const FLinePortal *const back = P_GetLinePortal(p.mDestination);
		if (p.mType == kPorttVisual || back == NULL || back->mDestination != p.mOrigin) continue;
		g_pairs.push_back(i);
		g_pairMoves |= (p.mFlags & kPortfPolyobj) != 0 || (p.mOrigin->sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
	}
	if (g_pairs.empty() || g_pairMoves) return;
	g_nearPair.assign(size_t(bmapwidth) * size_t(bmapheight), 0);
	for (const unsigned slot : g_pairs)
	{
		const fixed_t *const box = linePortals[slot].mOrigin->bbox;
		const int x1 = MAX(0, GetSafeBlockX(box[BOXLEFT] - kPairedReach - bmaporgx)), x2 = MIN(bmapwidth - 1, GetSafeBlockX(box[BOXRIGHT] + kPairedReach - bmaporgx));
		const int y1 = MAX(0, GetSafeBlockY(box[BOXBOTTOM] - kPairedReach - bmaporgy)), y2 = MIN(bmapheight - 1, GetSafeBlockY(box[BOXTOP] + kPairedReach - bmaporgy));
		for (int y = y1; y <= y2; y++)
			for (int x = x1; x <= x2; x++) g_nearPair[size_t(y) * size_t(bmapwidth) + size_t(x)] = 1;
	}
}

const std::vector<unsigned> &P_PairedPortals()
{
	return g_pairs;
}

bool P_NearPairedPortal(fixed_t x, fixed_t y)
{
	if (g_pairMoves) return true;
	const int bx = GetSafeBlockX(x - bmaporgx), by = GetSafeBlockY(y - bmaporgy);
	return unsigned(bx) < unsigned(bmapwidth) && unsigned(by) < unsigned(bmapheight) && g_nearPair[size_t(by) * size_t(bmapwidth) + size_t(bx)] != 0;
}
