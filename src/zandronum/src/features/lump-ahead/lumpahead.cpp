// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/lump-ahead/lumpahead.h"

#include <utility>

#include "files.h"
#include "w_wad.h"
#include "resourcefiles/resourcefile.h"
#include "features/jobs/jobs.h"

namespace zx { namespace lumpahead {

// [Doruk-Aksoy] One pool lane's handles, each archive's opened the first time the lane reads from it, NULL where it cannot be.
typedef std::vector<std::pair<FResourceFile *, FileReader *>> LaneReaders;

static FileReader *LaneReader(LaneReaders &lane, FResourceFile *archive)
{
	for (const auto &r : lane)
		if (r.first == archive) return r.second;
	FileReader *reader = archive->OpenSeparateReader();
	lane.emplace_back(archive, reader);
	return reader;
}

void ReadLumpsAhead(const int *lumps, size_t count, long len, std::vector<LumpBytes> &out)
{
	out.clear();
	out.resize(count);
	zx::jobs::JobPool *pool = zx::jobs::PoolHere();
	std::vector<LaneReaders> lanes(pool != NULL ? pool->Lanes() : 1);
	auto read = [&](int i, int lane) {
		FResourceLump *lump = lumps[i] >= 0 ? Wads.GetResourceLump(lumps[i]) : NULL;
		FileReader *reader = lump != NULL && lump->Owner != NULL ? LaneReader(lanes[lane], lump->Owner) : NULL;
		if (reader == NULL) return;
		// [Doruk-Aksoy] A corrupt lump's error thrown here is left for the archive's own read to report, as before.
		try { out[i].read = lump->ReadThrough(*reader, out[i].bytes, len); }
		catch (...) { out[i].read = false; }
		if (!out[i].read) std::vector<unsigned char>().swap(out[i].bytes);
	};
	zx::jobs::ParallelForHere((int)count, read);
	for (LaneReaders &lane : lanes)
		for (auto &r : lane) delete r.second;
}

}} // namespace zx::lumpahead
