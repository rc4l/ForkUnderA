// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/stories_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <utility>

namespace zx { namespace smartchase {

Story ComputeStory(int64_t floor, int64_t ceiling, const std::vector<Slab> &slabs, int story)
{
	Story out = { floor, ceiling };
	if (story > 0)
	{
		const Slab &own = slabs[(size_t)(story - 1)];
		out.floor = own.top;
		if (!own.there || own.top < floor)
			out.ceiling = out.floor;
	}
	for (size_t k = 0; k < slabs.size(); k++)
		if ((int)k != story - 1 && slabs[k].there && slabs[k].top > out.floor)
			out.ceiling = std::min(out.ceiling, std::max(slabs[k].bottom, out.floor));
	return out;
}

int ComputeStoryAt(int64_t z, const std::vector<Slab> &slabs)
{
	int story = 0;
	for (size_t k = 0; k < slabs.size(); k++)
		if (slabs[k].there && slabs[k].top <= z && (story == 0 || slabs[k].top > slabs[(size_t)(story - 1)].top))
			story = (int)k + 1;
	return story;
}

namespace {

// [Doruk-Aksoy] Layers past the first while they are filled, by sector, kUnset where nothing has claimed the sector yet.
const uint8_t kUnset = 255;

struct Filling
{
	std::vector<std::vector<uint8_t> > &layers;
	int most;
	size_t sectors;

	bool Fits(size_t layer, int sector, int story) const
	{
		const uint8_t has = layers[layer][(size_t)sector];
		return has == kUnset || has == story;
	}
	// [Doruk-Aksoy] A new layer's number, or 0 when there are enough.
	size_t Add()
	{
		if ((int)layers.size() >= most)
			return 0;
		layers.push_back(std::vector<uint8_t>(sectors, kUnset));
		return layers.size() - 1;
	}
};

} // namespace

void ComputeLayers(const std::vector<int> &slabs, const std::vector<StoryStep> &steps, int most, std::vector<std::vector<uint8_t> > &layers)
{
	layers.assign(1, std::vector<uint8_t>(slabs.size(), 0));
	Filling fill = { layers, most, slabs.size() };
	typedef std::pair<int, int> Place;	// sector and story
	std::map<Place, std::vector<Place> > beside;
	for (const StoryStep &step : steps)
	{
		if (step.storyA == 0 || step.storyB == 0)
			continue;
		beside[Place(step.sectorA, step.storyA)].push_back(Place(step.sectorB, step.storyB));
		beside[Place(step.sectorB, step.storyB)].push_back(Place(step.sectorA, step.storyA));
	}
	// [Doruk-Aksoy] Slabs that lead to one another go on one layer as far as each sector has room there.
	std::map<Place, bool> placed;
	for (size_t s = 0; s < slabs.size(); s++)
	{
		for (int k = 1; k <= slabs[s]; k++)
		{
			if (placed[Place((int)s, k)])
				continue;
			std::vector<std::pair<Place, size_t> > queue(1, std::make_pair(Place((int)s, k), (size_t)1));
			placed[Place((int)s, k)] = true;
			for (size_t q = 0; q < queue.size(); q++)
			{
				const Place at = queue[q].first;
				size_t layer = queue[q].second;
				if (layer >= layers.size() || !fill.Fits(layer, at.first, at.second))
				{
					layer = 1;
					while (layer < layers.size() && !fill.Fits(layer, at.first, at.second))
						layer++;
					if (layer == layers.size())
						layer = fill.Add();
				}
				if (layer == 0)
					continue;
				layers[layer][(size_t)at.first] = (uint8_t)at.second;
				for (const Place &next : beside[at])
				{
					if (placed[next])
						continue;
					placed[next] = true;
					queue.push_back(std::make_pair(next, layer));
				}
			}
		}
	}
	// [Doruk-Aksoy] Then every step gets a layer with both its ends, first one that has the most of it already.
	for (const StoryStep &step : steps)
	{
		if (step.storyA == 0 && step.storyB == 0)
			continue;
		size_t best = 0;
		int fullest = -1;
		for (size_t l = 1; l < layers.size(); l++)
		{
			if (!fill.Fits(l, step.sectorA, step.storyA) || !fill.Fits(l, step.sectorB, step.storyB))
				continue;
			const int has = (layers[l][(size_t)step.sectorA] == step.storyA) + (layers[l][(size_t)step.sectorB] == step.storyB);
			if (has > fullest)
			{
				fullest = has;
				best = l;
			}
		}
		if (best == 0)
			best = fill.Add();
		if (best == 0)
			continue;
		layers[best][(size_t)step.sectorA] = (uint8_t)step.storyA;
		layers[best][(size_t)step.sectorB] = (uint8_t)step.storyB;
	}
	for (std::vector<uint8_t> &layer : layers)
		for (uint8_t &story : layer)
			if (story == kUnset)
				story = 0;
}

void ComputeLayeredGrid(const std::vector<int> &sectorOf, const std::vector<std::vector<uint8_t> > &layers, const std::vector<std::vector<uint8_t> > &differs, Grid &grid)
{
	// [Doruk-Aksoy] Cells round a differing one that are read too, so a walker beside a bridge finds its way onto it.
	const int around = 3;
	const int per = grid.PerLayer();
	grid.layers = (int)layers.size();
	grid.active.assign((size_t)grid.Cells(), 0);
	grid.twins.resize((size_t)grid.Cells());
	std::fill(grid.active.begin(), grid.active.begin() + per, (uint8_t)1);
	for (int l = 1; l < grid.layers; l++)
	{
		const std::vector<uint8_t> &differing = differs[(size_t)(l - 1)];
		for (int c = 0; c < per; c++)
		{
			if (!differing[(size_t)c])
				continue;
			const int i = c % grid.w, j = c / grid.w;
			for (int y = std::max(0, j - around); y <= std::min(grid.h - 1, j + around); y++)
				for (int x = std::max(0, i - around); x <= std::min(grid.w - 1, i + around); x++)
					grid.active[(size_t)(l * per + y * grid.w + x)] = 1;
		}
	}
	const int blocks = (grid.w + 1) / 2;
	auto block = [&grid, blocks](int cell) { return (cell / grid.w >> 1) * blocks + (cell % grid.w >> 1); };
	grid.joined.assign((size_t)blocks * (grid.Rows() / 2), 0);
	// [Doruk-Aksoy] Each cell names the next layer's cell showing the same place, the last one the first again.
	for (int c = 0; c < per; c++)
	{
		const size_t sector = (size_t)sectorOf[(size_t)c];
		for (int l = 0; l < grid.layers; l++)
		{
			const int cell = l * per + c;
			grid.twins[(size_t)cell] = cell;
			for (int back = l - 1; back >= 0; back--)
			{
				const int other = back * per + c;
				if (!grid.active[(size_t)cell] || !grid.active[(size_t)other] || layers[(size_t)l][sector] != layers[(size_t)back][sector])
					continue;
				grid.twins[(size_t)cell] = grid.twins[(size_t)other];
				grid.twins[(size_t)other] = cell;
				grid.joined[(size_t)block(cell)] = grid.joined[(size_t)block(other)] = 1;
				break;
			}
		}
	}
}

void ComputeOver(const Story &here, Story &front, Story &back)
{
	const Story drawn = { std::max(front.floor, back.floor), std::min(front.ceiling, back.ceiling) };
	// [Doruk-Aksoy] A lower side counts too, as the drop Doom finds beside the walker.
	front = Story{ std::min(here.floor, std::min(front.floor, back.floor)), std::min(here.ceiling, drawn.ceiling) };
	back = Story{ std::max(here.floor, drawn.floor), front.ceiling };
}

int64_t ComputeStop(int64_t low, int64_t high, int64_t beside)
{
	return std::abs(beside - low) <= std::abs(beside - high) ? low : high;
}

}} // namespace zx::smartchase
