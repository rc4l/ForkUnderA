// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The view between two tics when its camera went through line portals, after UZDoom's R_InterpolateView: it follows each side of every crossing instead of the straight line between the ends.

#ifndef ZX_PORTALVIEWPATH_COMPUTE_H
#define ZX_PORTALVIEWPATH_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace portaltable {

// [Doruk-Aksoy] One crossing: where the camera left, where it came out, and the rise and turn it took.
struct PortalViewCrossing
{
	double inX, inY, outX, outY;
	double dz;
	uint32_t turn;
};

// [Doruk-Aksoy] The view at a fraction of the way: its place, and what carries the tic's start and end over to that side of the crossings.
struct PortalViewSpan
{
	double x, y;
	double oldDz, newDz;
	uint32_t oldTurn, newTurn;
};
PortalViewSpan ComputePortalViewSpan(double oldX, double oldY, double newX, double newY, const std::vector<PortalViewCrossing> &crossings, double frac);

// [Doruk-Aksoy] The crossings between the two positions a view is drawn between.
class PortalViewPath
{
public:
	// [Doruk-Aksoy] A crossing the camera made, the oldest dropped past the most a drawn view can need.
	void Add(const PortalViewCrossing &crossing);
	// [Doruk-Aksoy] The view's end becomes its start, so the crossings it has shown are behind it.
	void Advance();
	// [Doruk-Aksoy] The crossings to draw now, shown from here on.
	const std::vector<PortalViewCrossing> &Show();
	void Clear();

private:
	std::vector<PortalViewCrossing> m_crossings;
	std::size_t m_shown = 0;
};

} }

#endif
