// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/walkslices_compute.h"

#include <cstddef>
#include <algorithm>

namespace zx { namespace visibility {

int ComputeSliceCount(int asked, int lanes, int most, long long tried, int least)
{
	if (lanes <= 1 || tried < least) return 1;
	return std::max(1, std::min(asked < 0 ? lanes : asked, most));
}

unsigned long long ComputeViewKey(ViewKind kind, int id, int depth)
{
	return ((unsigned long long)kind << 48) | ((unsigned long long)(depth & 0xffff) << 32) | (unsigned)id;
}

void ComputeWalkSlices(unsigned viewAngle, unsigned halfAngle, int count, const double *edges, unsigned *bounds)
{
	unsigned from = 0;
	unsigned long long span = 1ull << 32;
	if (halfAngle < 0x80000000u)
	{
		from = ComputeAngleToPseudo(viewAngle - halfAngle);
		span = (unsigned)(ComputeAngleToPseudo(viewAngle + halfAngle) - from);
	}
	for (int k = 0; k <= count; k++) bounds[k] = from + (unsigned)(unsigned long long)(double(span) * edges[k]);
}

void ComputeBalancedSlices(const double *edges, const long long *work, int count, double minGap, double *out)
{
	double total = 0;
	for (int k = 0; k < count; k++) total += double(work[k]);
	out[0] = 0;
	out[count] = 1;
	double cum = 0;
	int k = 0;
	for (int i = 1; i < count; i++)
	{
		double target = edges[i];
		if (total > 0)
		{
			const double share = total * i / count;
			while (k < count - 1 && cum + double(work[k]) < share) cum += double(work[k++]);
			const double within = work[k] > 0 ? (share - cum) / double(work[k]) : 0;
			target = edges[k] + (edges[k + 1] - edges[k]) * (within < 1 ? within : 1);
		}
		out[i] = 0.5 * (edges[i] + target);
	}
	// [rc4l] Every slice keeps some width, pushed up from the start and then down from the end.
	for (int i = 1; i < count; i++) if (out[i] < out[i - 1] + minGap) out[i] = out[i - 1] + minGap;
	for (int i = count - 1; i > 0; i--) if (out[i] > out[i + 1] - minGap) out[i] = out[i + 1] - minGap;
}

void ComputeSliceSeed(ClipRanges &clip, unsigned from, unsigned to)
{
	// [rc4l] A slice with no width blocks the whole view.
	if (from == to) clip.KeepOut(0, 0xffffffffu);
	else clip.KeepOut(to, from);
}

void ComputeLeafCounts(const CoverageNode *nodes, int count, std::vector<int> &leaves)
{
	leaves.assign(count, 0);
	if (count == 0) return;
	// [rc4l] Post-order from the root without recursion: a node is summed once both its children are.
	std::vector<int> stack(1, count - 1);
	while (!stack.empty())
	{
		const int n = stack.back();
		bool ready = true;
		for (int c = 0; c < 2; c++)
		{
			const int child = nodes[n].child[c];
			if (child >= 0 && leaves[child] == 0) { stack.push_back(child); ready = false; }
		}
		if (!ready) continue;
		stack.pop_back();
		for (int c = 0; c < 2; c++) leaves[n] += nodes[n].child[c] >= 0 ? leaves[nodes[n].child[c]] : 1;
	}
}

void ComputeWalkBoxes(const int *nodeUp, const int *subUp, int subs, const int *subFirst, const int *subCount, const long long *points,
	const long long *given, int children, std::vector<int> &boxes)
{
	const auto down = [](long long raw) { return (int)(raw >> 16); };
	const auto up = [](long long raw) { return (int)-((-raw) >> 16); };
	boxes.resize((size_t)children * 4);
	for (int b = 0; b < children; b++)
	{
		const long long *g = given + (size_t)b * 4;
		int *box = &boxes[(size_t)b * 4];
		box[kBoxTop] = up(g[kBoxTop]); box[kBoxBottom] = down(g[kBoxBottom]); box[kBoxLeft] = down(g[kBoxLeft]); box[kBoxRight] = up(g[kBoxRight]);
	}
	for (int i = 0; i < subs; i++)
	{
		if (subCount[i] <= 0) continue;
		const long long *p = points + (size_t)subFirst[i] * 4;
		long long left = p[0], right = p[0], bottom = p[1], top = p[1];
		for (int e = 0; e < subCount[i] * 2; e++)
		{
			left = std::min(left, p[e * 2]); right = std::max(right, p[e * 2]);
			bottom = std::min(bottom, p[e * 2 + 1]); top = std::max(top, p[e * 2 + 1]);
		}
		for (int b = subUp[i]; b >= 0; b = nodeUp[b / 2])
		{
			int *box = &boxes[(size_t)b * 4];
			box[kBoxTop] = std::max(box[kBoxTop], up(top)); box[kBoxBottom] = std::min(box[kBoxBottom], down(bottom));
			box[kBoxLeft] = std::min(box[kBoxLeft], down(left)); box[kBoxRight] = std::max(box[kBoxRight], up(right));
		}
	}
}

}} // namespace zx::visibility
