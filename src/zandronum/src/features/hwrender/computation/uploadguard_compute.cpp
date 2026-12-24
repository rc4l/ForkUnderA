// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "uploadguard_compute.h"

#include <algorithm>
#include <cstring>

namespace zx { namespace hwrender {

bool ComputeUploadChanged(UploadShadow &s, long long object, const void *data, size_t bytes)
{
	if (s.object == object && s.bytes.size() == bytes && (bytes == 0 || std::memcmp(s.bytes.data(), data, bytes) == 0)) return false;
	s.object = object;
	const unsigned char *from = (const unsigned char *)data;
	s.bytes.assign(from, from + bytes);
	return true;
}

bool ComputeUploadDue(UploadShadow &s, long long object, const void *data, size_t bytes, bool changing)
{
	if (!changing) return ComputeUploadChanged(s, object, data, bytes);
	s.object = -1;
	s.bytes.clear();
	return true;
}

bool ComputeKeptDiffers(float *last, const float *now, int count)
{
	const bool differs = std::memcmp(last, now, (size_t)count * sizeof(float)) != 0;
	if (differs) std::memcpy(last, now, (size_t)count * sizeof(float));
	return differs;
}

std::vector<UploadRun> ComputeChangedRuns(const unsigned *was, const unsigned *now, unsigned entries, unsigned stride, unsigned bridge)
{
	std::vector<UploadRun> runs;
	for (unsigned i = 0; i < entries; i++)
	{
		if (std::memcmp(was + (size_t)i * stride, now + (size_t)i * stride, stride * sizeof(unsigned)) == 0) continue;
		if (!runs.empty() && i - (runs.back().first + runs.back().count) < bridge) runs.back().count = i + 1 - runs.back().first;
		else runs.push_back({ i, 1 });
	}
	return runs;
}

std::vector<UploadRun> ComputeSpanRuns(std::vector<UploadRun> spans, unsigned bridge)
{
	std::sort(spans.begin(), spans.end(), [](const UploadRun &a, const UploadRun &b) { return a.first < b.first; });
	std::vector<UploadRun> runs;
	for (const UploadRun &s : spans)
	{
		if (s.count == 0) continue;
		if (!runs.empty())
		{
			UploadRun &r = runs.back();
			const unsigned end = r.first + r.count;
			if (s.first <= end || s.first - end < bridge)
			{
				if (s.first + s.count > end) r.count = s.first + s.count - r.first;
				continue;
			}
		}
		runs.push_back(s);
	}
	return runs;
}

bool ComputeCopyTableWhole(const CopyTableKey &was, const CopyTableKey &now, bool held, bool listed)
{
	return !held || !listed || was.sectors != now.sectors || was.count != now.count;
}

}} // namespace zx::hwrender
