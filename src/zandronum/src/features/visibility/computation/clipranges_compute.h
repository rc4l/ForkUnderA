// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] GL's Clipper as a value: the angle ranges the view is blocked in, the silhouette a removal keeps, and the box test that prunes the BSP.

#ifndef ZX_CLIPRANGES_COMPUTE_H
#define ZX_CLIPRANGES_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace visibility {

// [rc4l] Pseudo-angles throughout: they order points about the eye as true angles do, and wrap at 2^32 as BAM does.
class ClipRanges
{
public:
	void Clear();
	// [rc4l] Keep what is blocked now through every later removal, as a portal's outline is kept.
	void SetSilhouette();
	// [Doruk-Aksoy] Block a range for good, through every later removal, as a slice of a walk keeps to its share.
	void KeepOut(unsigned start, unsigned end);
	// [Doruk-Aksoy] Whether a whole range is kept out, so no removal can open any of it.
	bool KeptOut(unsigned start, unsigned end) const;
	// [Doruk-Aksoy] No longer Blocked though nothing opened here, since what opened the walk lies in a range kept out.
	void Opened() { m_blocked = false; }
	bool SafeCheckRange(unsigned start, unsigned end) const;
	void SafeAddClipRange(unsigned start, unsigned end);
	void SafeRemoveClipRange(unsigned start, unsigned end);
	// [Doruk-Aksoy] uzdoom@9f9c1eb18a Clipper::SetBlocked: the whole view closed, and Blocked until a removal opens some of it.
	void Block();
	bool Blocked() const { return m_blocked; }

	int Count() const { return (int)m_ranges.size(); }
	unsigned Start(int i) const { return m_ranges[i].start; }
	unsigned End(int i) const { return m_ranges[i].end; }

private:
	struct Range { unsigned start, end; };
	std::vector<Range> m_ranges, m_silhouette;
	bool m_blocked = false;

	// [Doruk-Aksoy] The first range that ends at or past an angle, found by halving, since they are kept sorted and apart.
	size_t From(unsigned angle) const;
	// [Doruk-Aksoy] Drop the ranges from `first` on that end by `end`, all at once.
	void EraseHeld(size_t first, unsigned end);
	bool IsRangeVisible(unsigned start, unsigned end) const;
	void AddClipRange(unsigned start, unsigned end);
	void RemoveClipRange(unsigned start, unsigned end);
	void DoRemoveClipRange(unsigned start, unsigned end);
};

// [rc4l] R_PointToPseudoAngle for the offset (dx, dy) from the eye; 0 at the eye itself.
unsigned ComputePseudoAngle(double dx, double dy);

// [rc4l] Clipper::AngleToPseudo: a true angle (BAM) as the pseudo-angle the ranges are kept in.
unsigned ComputeAngleToPseudo(unsigned angle);

// [rc4l] Block everything outside the view's frustum, as GL seeds its clipper before a walk: a half-angle of 2^32-1 or more blocks nothing.
void ComputeSeedFrustum(ClipRanges &clip, unsigned viewAngle, unsigned halfAngle);

// [rc4l] R_PointToAnglePrecise for the offset (dx, dy) from the eye: the true angle in BAM, rounded as xs_RoundToUInt rounds.
unsigned ComputePointToAnglePrecise(double dx, double dy);

// [rc4l] GLPortal::ClearClipper: everything blocked but what the portal's lines (x1, y1, x2, y2 each, raw 16.16 like the eye) span from the eye that saw them, turned by angleOffset, then the frustum when narrower than half a turn, kept as the silhouette.
void ComputeSeedPortal(ClipRanges &clip, long long eyeX, long long eyeY, const long long *lines, int count,
	unsigned angleOffset, unsigned viewAngle, unsigned halfAngle);

// [Doruk-Aksoy] The pseudo-angles a BSP node's box spans from the eye; false when the eye is in it.
bool ComputeBoxAngles(long long viewx, long long viewy, const long long box[4], unsigned &start, unsigned &end);

// [Doruk-Aksoy] Whether slice `slice` of `slices` enters a covered range the clipper shuts: not one its share keeps out, which another slice enters, and of those the whole view (`seed`) keeps out only its share by `id`.
bool ComputeCoveredEntered(const ClipRanges &clip, const ClipRanges &seed, unsigned start, unsigned end, int id, int slice, int slices);

// [rc4l] Clipper::CheckBox: whether any of a BSP node's box (top, bottom, left, right, raw 16.16) may be visible from the eye.
bool ComputeBoxVisible(const ClipRanges &clip, long long viewx, long long viewy, const long long box[4]);

}} // namespace zx::visibility

#endif // ZX_CLIPRANGES_COMPUTE_H
