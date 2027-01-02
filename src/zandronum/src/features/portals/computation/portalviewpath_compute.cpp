// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalviewpath_compute.h"

#include <cmath>

namespace zx { namespace portaltable {

namespace {

constexpr std::size_t kMostCrossings = 16;

struct Leg
{
	double x1, y1, x2, y2;
	double Length() const { return std::sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)); }
};

}

PortalViewSpan ComputePortalViewSpan(double oldX, double oldY, double newX, double newY, const std::vector<PortalViewCrossing> &crossings, double frac)
{
	const std::size_t n = crossings.size();
	auto leg = [&](std::size_t i) {
		const Leg l = { i == 0 ? oldX : crossings[i - 1].outX, i == 0 ? oldY : crossings[i - 1].outY,
			i == n ? newX : crossings[i].inX, i == n ? newY : crossings[i].inY };
		return l;
	};
	double left = 0;
	for (std::size_t i = 0; i <= n; i++) left += leg(i).Length();
	left *= frac;
	std::size_t at = 0;
	for (; at < n && left >= leg(at).Length(); at++) left -= leg(at).Length();

	const Leg on = leg(at);
	const double length = on.Length(), along = length > 0 ? left / length : 0;
	PortalViewSpan s = { on.x1 + along * (on.x2 - on.x1), on.y1 + along * (on.y2 - on.y1), 0, 0, 0, 0 };
	for (std::size_t i = 0; i < n; i++)
	{
		if (i < at) { s.oldDz += crossings[i].dz; s.oldTurn += crossings[i].turn; }
		else { s.newDz -= crossings[i].dz; s.newTurn -= crossings[i].turn; }
	}
	return s;
}

void PortalViewPath::Add(const PortalViewCrossing &crossing)
{
	if (m_crossings.size() == kMostCrossings)
	{
		m_crossings.erase(m_crossings.begin());
		if (m_shown > 0) m_shown--;
	}
	m_crossings.push_back(crossing);
}

void PortalViewPath::Advance()
{
	m_crossings.erase(m_crossings.begin(), m_crossings.begin() + std::ptrdiff_t(m_shown));
	m_shown = 0;
}

const std::vector<PortalViewCrossing> &PortalViewPath::Show()
{
	m_shown = m_crossings.size();
	return m_crossings;
}

void PortalViewPath::Clear()
{
	m_crossings.clear();
	m_shown = 0;
}

} }
