// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/clipranges_compute.h"
#include "features/fixed64/computation/xsround_compute.h"

#include <algorithm>
#include <math.h>
#include <string.h>

namespace zx { namespace visibility {

static const unsigned kAngleMax = 0xffffffffu;

void ClipRanges::Clear()
{
	m_ranges.clear();
	m_silhouette.clear();
	m_blocked = false;
}

void ClipRanges::Block()
{
	SafeAddClipRange(0, kAngleMax);
	m_blocked = true;
}

void ClipRanges::SetSilhouette()
{
	// [rc4l] GL keeps the first silhouette and drops the nodes a second call makes, so a second call changes nothing.
	if (m_silhouette.empty()) m_silhouette = m_ranges;
}

size_t ClipRanges::From(unsigned angle) const
{
	return std::lower_bound(m_ranges.begin(), m_ranges.end(), angle, [](const Range &r, unsigned a) { return r.end < a; }) - m_ranges.begin();
}

bool ClipRanges::IsRangeVisible(unsigned start, unsigned end) const
{
	if (end == 0 && !m_ranges.empty() && m_ranges[0].start == 0) return false;
	// [Doruk-Aksoy] Sorted and apart, so only the first range ending at or past `start` and the one it meets there can hold it all.
	for (size_t i = From(start); i < m_ranges.size() && m_ranges[i].start <= start && m_ranges[i].start < end; i++)
		if (end <= m_ranges[i].end) return false;
	return true;
}

bool ClipRanges::KeptOut(unsigned start, unsigned end) const
{
	if (start > end) return KeptOut(start, kAngleMax) && KeptOut(0, end);
	for (const Range &r : m_silhouette)
		if (start >= r.start && end <= r.end) return true;
	return false;
}

bool ClipRanges::SafeCheckRange(unsigned start, unsigned end) const
{
	if (start > end) return IsRangeVisible(start, kAngleMax) || IsRangeVisible(0, end);
	return IsRangeVisible(start, end);
}

void ClipRanges::EraseHeld(size_t first, unsigned end)
{
	size_t last = first;
	while (last < m_ranges.size() && m_ranges[last].start < end && m_ranges[last].end <= end) last++;
	m_ranges.erase(m_ranges.begin() + first, m_ranges.begin() + last);
}

void ClipRanges::AddClipRange(unsigned start, unsigned end)
{
	if (m_ranges.empty())
	{
		m_ranges.push_back({ start, end });
		return;
	}
	// [rc4l] Drop the ranges this one covers; stop if one already covers it.
	const size_t from = From(start);
	for (size_t i = from; i < m_ranges.size() && m_ranges[i].start < end; )
	{
		if (m_ranges[i].start >= start && m_ranges[i].end <= end) EraseHeld(i, end);
		else if (m_ranges[i].start <= start && m_ranges[i].end >= end) return;
		else i++;
	}
	// [rc4l] Grow the first range it touches, and swallow the ones that growth reaches.
	size_t i = from;
	if (i < m_ranges.size() && m_ranges[i].start <= end)
	{
		if (m_ranges[i].start > start) m_ranges[i].start = start;
		if (m_ranges[i].end < end) m_ranges[i].end = end;
		while (i + 1 < m_ranges.size() && m_ranges[i + 1].start <= m_ranges[i].end)
		{
			if (m_ranges[i + 1].end > m_ranges[i].end) m_ranges[i].end = m_ranges[i + 1].end;
			m_ranges.erase(m_ranges.begin() + i + 1);
		}
		return;
	}
	size_t pos = from;
	while (pos < m_ranges.size() && m_ranges[pos].start < end) pos++;
	m_ranges.insert(m_ranges.begin() + pos, { start, end });
}

void ClipRanges::SafeAddClipRange(unsigned start, unsigned end)
{
	if (start > end)
	{
		AddClipRange(start, kAngleMax);
		AddClipRange(0, end);
	}
	else AddClipRange(start, end);
}

void ClipRanges::KeepOut(unsigned start, unsigned end)
{
	SafeAddClipRange(start, end);
	m_ranges.swap(m_silhouette);
	SafeAddClipRange(start, end);
	m_ranges.swap(m_silhouette);
}

void ClipRanges::DoRemoveClipRange(unsigned start, unsigned end)
{
	if (m_ranges.empty()) return;
	const size_t from = From(start);
	for (size_t i = from; i < m_ranges.size() && m_ranges[i].start < end; )
	{
		if (m_ranges[i].start >= start && m_ranges[i].end <= end) EraseHeld(i, end);
		else i++;
	}
	// [rc4l] Trim or split the first range the removal cuts into, trimming the ends of those before it on the way.
	bool done = false;
	for (size_t i = from; !done && i < m_ranges.size() && m_ranges[i].start <= end; i++)
	{
		Range &r = m_ranges[i];
		if (r.start >= start && r.start <= end)
		{
			r.start = end;
			done = true;
		}
		else if (r.end >= start && r.end <= end) r.end = start;
		else if (r.start < start && r.end > end)
		{
			const Range tail = { end, r.end };
			r.end = start;
			m_ranges.insert(m_ranges.begin() + i + 1, tail);
			done = true;
		}
	}
}

void ClipRanges::RemoveClipRange(unsigned start, unsigned end)
{
	if (!m_silhouette.empty())
	{
		size_t k = 0;
		while (k < m_silhouette.size() && m_silhouette[k].end <= start) k++;
		if (k < m_silhouette.size() && m_silhouette[k].start <= start)
		{
			if (m_silhouette[k].end >= end) return;
			start = m_silhouette[k].end;
			k++;
		}
		while (k < m_silhouette.size() && m_silhouette[k].start < end)
		{
			DoRemoveClipRange(start, m_silhouette[k].start);
			start = m_silhouette[k].end;
			k++;
		}
		if (start >= end) return;
	}
	DoRemoveClipRange(start, end);
}

void ClipRanges::SafeRemoveClipRange(unsigned start, unsigned end)
{
	m_blocked = false;
	if (start > end)
	{
		RemoveClipRange(start, kAngleMax);
		RemoveClipRange(0, end);
	}
	else RemoveClipRange(start, end);
}

unsigned ComputePseudoAngle(double dx, double dy)
{
	if (dx == 0 && dy == 0) return 0;
	double result = dy / (fabs(dx) + fabs(dy));
	if (dx < 0) result = 2.f - result;
	// [rc4l] xs_Fix<30>::ToFix, as GL does it.
	return (unsigned)ComputeXsFix(result, 30);
}

unsigned ComputeAngleToPseudo(unsigned angle)
{
	const double a = angle * 3.14159265358979323846 / 2147483648.0;
	return ComputePseudoAngle(cos(a), sin(a));
}

void ComputeSeedFrustum(ClipRanges &clip, unsigned viewAngle, unsigned halfAngle)
{
	clip.SafeAddClipRange(ComputeAngleToPseudo(viewAngle + halfAngle), ComputeAngleToPseudo(viewAngle - halfAngle));
}

unsigned ComputePointToAnglePrecise(double dx, double dy)
{
	return ComputeXsRoundToUInt(atan2(dy, dx) * (2147483648.0 / 3.14159265358979323846));
}

void ComputeSeedPortal(ClipRanges &clip, long long eyeX, long long eyeY, const long long *lines, int count,
	unsigned angleOffset, unsigned viewAngle, unsigned halfAngle)
{
	clip.Clear();
	clip.SafeAddClipRange(0, kAngleMax);
	for (int i = 0; i < count; i++)
	{
		const long long *l = lines + 4 * i;
		const unsigned start = ComputePointToAnglePrecise(double(l[2] - eyeX), double(l[3] - eyeY));
		const unsigned end = ComputePointToAnglePrecise(double(l[0] - eyeX), double(l[1] - eyeY));
		if (start != end) clip.SafeRemoveClipRange(ComputeAngleToPseudo(start + angleOffset), ComputeAngleToPseudo(end + angleOffset));
	}
	if (halfAngle < 0x80000000u) ComputeSeedFrustum(clip, viewAngle, halfAngle);
	clip.SetSilhouette();
}

bool ComputeBoxAngles(long long viewx, long long viewy, const long long box[4], unsigned &start, unsigned &end)
{
	enum { kTop = 0, kBottom = 1, kLeft = 2, kRight = 3 };
	static const int checkcoord[12][4] =
	{
		{ 3, 0, 2, 1 }, { 3, 0, 2, 0 }, { 3, 1, 2, 0 }, { 0 },
		{ 2, 0, 2, 1 }, { 0, 0, 0, 0 }, { 3, 1, 3, 0 }, { 0 },
		{ 2, 0, 3, 1 }, { 2, 1, 3, 1 }, { 2, 1, 3, 0 }
	};
	const int boxpos = (viewx <= box[kLeft] ? 0 : viewx < box[kRight] ? 1 : 2) +
		(viewy >= box[kTop] ? 0 : viewy > box[kBottom] ? 4 : 8);
	if (boxpos == 5) return false;
	const int *check = checkcoord[boxpos];
	// [rc4l] The offset taken in 64-bit fixed point first, then as a double, as R_PointToPseudoAngle takes it.
	end = ComputePseudoAngle((double)(box[check[0]] - viewx), (double)(box[check[1]] - viewy));
	start = ComputePseudoAngle((double)(box[check[2]] - viewx), (double)(box[check[3]] - viewy));
	return true;
}

bool ComputeCoveredEntered(const ClipRanges &clip, const ClipRanges &seed, unsigned start, unsigned end, int id, int slice, int slices)
{
	if (!clip.KeptOut(start, end)) return true;
	return seed.KeptOut(start, end) && id % slices == slice;
}

bool ComputeBoxVisible(const ClipRanges &clip, long long viewx, long long viewy, const long long box[4])
{
	unsigned start, end;
	return !ComputeBoxAngles(viewx, viewy, box, start, end) || clip.SafeCheckRange(start, end);
}

}} // namespace zx::visibility
