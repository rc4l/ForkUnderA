// [Doruk-Aksoy] See lightbin_compute.h.
#include "features/hwrender/computation/lightbin_compute.h"

#include <cstddef>

namespace zx { namespace hwrender {

namespace {

int Max(int a, int b) { return a > b ? a : b; }
int Min(int a, int b) { return a < b ? a : b; }

// [Doruk-Aksoy] How many cells of the grid a range covers.
unsigned long long CellsIn(const ClusterGrid &g, const ClusterRange &r)
{
	if (r.empty) return 0;
	const auto span = [](int from, int to, int most) { return (unsigned long long)Max(Min(to, most - 1) - Max(from, 0) + 1, 0); };
	return span(r.x0, r.x1, g.tilesX) * span(r.y0, r.y1, g.tilesY) * span(r.z0, r.z1, g.slices);
}

// [Doruk-Aksoy] Each cell of r inside band and the grid, a row at a time from the row's first cell, numbered as ComputeClusterIndex numbers them.
template <class F> void ForEachCell(const ClusterGrid &g, const ClusterRange &r, const ClusterBand &band, F f)
{
	if (r.empty) return;
	const int z0 = Max(Max(r.z0, band.zBegin), 0), z1 = Min(Min(r.z1, band.zEnd - 1), g.slices - 1);
	const int y0 = Max(Max(r.y0, band.yBegin), 0), y1 = Min(Min(r.y1, band.yEnd - 1), g.tilesY - 1);
	const int x0 = Max(r.x0, 0), x1 = Min(r.x1, g.tilesX - 1);
	for (int z = z0; z <= z1; z++)
		for (int y = y0; y <= y1; y++)
		{
			const int row = (z * g.tilesY + y) * g.tilesX;
			for (int x = x0; x <= x1; x++) f(row + x);
		}
}

} // namespace

int ComputeClusterBandCount(const ClusterGrid &g, int rowGroups)
{
	if (ComputeClusterCount(g) <= 0) return 0;
	return g.slices * Min(Max(rowGroups, 1), g.tilesY);
}

ClusterBand ComputeClusterBand(const ClusterGrid &g, int index, int rowGroups)
{
	const int groups = Min(Max(rowGroups, 1), Max(g.tilesY, 1));
	const int group = index % groups;
	ClusterBand b;
	b.zBegin = index / groups;
	b.zEnd = b.zBegin + 1;
	b.yBegin = g.tilesY * group / groups;
	b.yEnd = g.tilesY * (group + 1) / groups;
	return b;
}

ClusterBand ComputeWholeGridBand(const ClusterGrid &g)
{
	const ClusterBand b = { 0, g.slices, 0, g.tilesY };
	return b;
}

void ComputeLightBinCounts(const ClusterGrid &g, const ClusterRange *ranges, int lightCount, const ClusterBand &band, unsigned *counts)
{
	for (int l = 0; l < lightCount; l++)
		ForEachCell(g, ranges[l], band, [counts](int cell) { counts[cell]++; });
}

unsigned ComputeLightBinOffsets(unsigned *counts, int cells, unsigned perCell, unsigned capacity, unsigned *offsets, int &truncated)
{
	for (int i = 0; i < cells; i++)
		if (counts[i] > perCell) { counts[i] = perCell; truncated++; }
	unsigned total = 0;
	for (int i = 0; i < cells; i++)
	{
		offsets[i] = total;
		if (total + counts[i] > capacity)
		{
			counts[i] = capacity > total ? capacity - total : 0;
			truncated++;
		}
		total += counts[i];
	}
	return total;
}

void ComputeLightBinFill(const ClusterGrid &g, const ClusterRange *ranges, int lightCount, const ClusterBand &band,
	const unsigned *counts, const unsigned *offsets, unsigned *filled, unsigned *indices)
{
	for (int l = 0; l < lightCount; l++)
		ForEachCell(g, ranges[l], band, [&](int cell)
		{
			if (filled[cell] >= counts[cell]) return;
			indices[offsets[cell] + filled[cell]] = (unsigned)l;
			filled[cell]++;
		});
}

void ComputeClusterBandCells(const ClusterGrid &g, const ClusterBand &band, int &first, int &end)
{
	first = (band.zBegin * g.tilesY + band.yBegin) * g.tilesX;
	end = ((band.zEnd - 1) * g.tilesY + band.yEnd) * g.tilesX;
}

unsigned ComputeLightBinBandCounts(const ClusterGrid &g, const ClusterRange *ranges, int lightCount, const ClusterBand &band,
	unsigned perCell, unsigned *counts, int &truncated)
{
	int first, end;
	ComputeClusterBandCells(g, band, first, end);
	for (int i = first; i < end; i++) counts[i] = 0;
	ComputeLightBinCounts(g, ranges, lightCount, band, counts);
	unsigned total = 0;
	for (int i = first; i < end; i++)
	{
		if (counts[i] > perCell) { counts[i] = perCell; truncated++; }
		total += counts[i];
	}
	return total;
}

bool ComputeLightBinBandStarts(const unsigned *totals, int bands, unsigned capacity, unsigned *starts, unsigned &total)
{
	// [Doruk-Aksoy] Summed wide, since a sum past capacity is only told apart from one that wrapped round in more than 32 bits.
	unsigned long long sum = 0;
	for (int k = 0; k < bands; k++)
	{
		starts[k] = (unsigned)sum;
		sum += totals[k];
	}
	total = (unsigned)sum;
	return sum <= capacity;
}

void ComputeLightBinBandFill(const ClusterGrid &g, const ClusterRange *ranges, int lightCount, const ClusterBand &band,
	bool layOut, unsigned start, const unsigned *counts, unsigned *offsets, unsigned *filled, unsigned *indices, unsigned *table)
{
	int first, end;
	ComputeClusterBandCells(g, band, first, end);
	for (int i = first; i < end; i++)
	{
		if (layOut) { offsets[i] = start; start += counts[i]; }
		filled[i] = 0;
	}
	ComputeLightBinFill(g, ranges, lightCount, band, counts, offsets, filled, indices);
	for (int i = first; i < end; i++) { table[i * 2] = offsets[i]; table[i * 2 + 1] = counts[i]; }
}

bool SparseLightBins::Build(const ClusterGrid &g, const ClusterRange *ranges, int lightCount, unsigned perCell, unsigned most)
{
	unsigned long long refs = 0;
	for (int l = 0; l < lightCount && refs <= most; l++) refs += CellsIn(g, ranges[l]);
	if (refs > most) return false;
	const size_t words = (size_t)Max(ComputeClusterCount(g), 0) * 2;
	if (m_table.size() != words) m_table.assign(words, 0);
	else
		for (int cell : m_reached) m_table[(size_t)cell * 2] = m_table[(size_t)cell * 2 + 1] = 0;
	m_reached.clear();
	const ClusterBand whole = ComputeWholeGridBand(g);
	for (int l = 0; l < lightCount; l++)
		ForEachCell(g, ranges[l], whole, [this](int cell) { if (m_table[(size_t)cell * 2 + 1]++ == 0) m_reached.push_back(cell); });
	m_total = 0;
	m_truncated = 0;
	for (int cell : m_reached)
	{
		unsigned *const pair = &m_table[(size_t)cell * 2];
		if (pair[1] > perCell) { pair[1] = perCell; m_truncated++; }
		pair[0] = m_total;
		m_total += pair[1];
		pair[1] = 0;
	}
	// [Doruk-Aksoy] Each count climbs again as its lights are written, stopping where its run ends.
	if (m_indices.size() < m_total) m_indices.resize(m_total);
	for (int l = 0; l < lightCount; l++)
		ForEachCell(g, ranges[l], whole, [&](int cell)
		{
			unsigned *const pair = &m_table[(size_t)cell * 2];
			if (pair[1] < perCell) m_indices[pair[0] + pair[1]++] = (unsigned)l;
		});
	return true;
}

}} // namespace zx::hwrender
