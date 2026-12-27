// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/areas_compute.h"
#include "features/smart-chase/computation/stories_compute.h"
#include "features/smart-chase/computation/flood_compute.h"
#include "features/smart-chase/computation/follow_compute.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::smartchase;

namespace {

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

typedef std::vector<std::vector<uint8_t> > Layers;

// [Doruk-Aksoy] Whether some layer shows both ends of a step.
bool Shows(const Layers &layers, const StoryStep &step)
{
	for (const std::vector<uint8_t> &layer : layers)
		if (layer[(size_t)step.sectorA] == step.storyA && layer[(size_t)step.sectorB] == step.storyB)
			return true;
	return false;
}

// [Doruk-Aksoy] A bridge from a west bank to an east one over a trench running north, the banks 128 above the trench.
struct Bridge
{
	enum { kWest, kEast, kSouth, kNorth, kMiddle };
	Grid grid;
	Links links;
	Pockets pockets;
	Areas areas;

	Bridge()
	{
		const int w = 1280, h = 1024, radius = 31 * kUnit;
		grid = ComputeGrid(0, 0, w * kUnit, h * kUnit, 1 << 20);
		std::vector<int> sectorOf((size_t)grid.PerLayer(), kWest);
		Layers layers(2, std::vector<uint8_t>(5, 0)), differs(1, std::vector<uint8_t>((size_t)grid.PerLayer(), 0));
		layers[1][kMiddle] = 1;
		for (int c = 0; c < grid.PerLayer(); c++)
		{
			const int x = (c % grid.w - 1) * 32 + 16, y = (c / grid.w - 1) * 32 + 16;
			if (x > 768) sectorOf[(size_t)c] = kEast;
			else if (x > 512) sectorOf[(size_t)c] = y < 448 ? kSouth : y < 576 ? kMiddle : kNorth;
			differs[0][(size_t)c] = sectorOf[(size_t)c] == kMiddle;
		}
		ComputeLayeredGrid(sectorOf, layers, differs, grid);
		const std::vector<Wall> always = { Units(0, 0, w, 0), Units(w, 0, w, h), Units(w, h, 0, h), Units(0, h, 0, 0),
			Units(512, 0, 512, 448), Units(512, 576, 512, h), Units(768, 0, 768, 448), Units(768, 576, 768, h) };
		std::vector<Wall> under = always, over = always;
		under.push_back(Units(512, 448, 512, 576));
		under.push_back(Units(768, 448, 768, 576));
		over.push_back(Units(512, 448, 768, 448));
		over.push_back(Units(512, 576, 768, 576));
		const Rect whole = { 0, 0, grid.w - 1, grid.h - 1 };
		ComputeLinks(grid, under, {}, radius, whole, links);
		ComputeLinks(grid, over, {}, radius, whole, links, 1);
		ComputePockets(grid, links, whole, pockets);
		ComputePockets(grid, links, whole, pockets, 1);
		areas.Build(PocketGraph(grid, pockets));
	}
	int Cell(int x, int y, int layer = 0) const { return ComputeCellAt(grid, x * kUnit, y * kUnit) + layer * grid.PerLayer(); }
	int Node(int cell) const { return ComputePocketNode(grid, pockets, cell); }
	int Area(int cell) const { return areas.Of(Node(cell)); }
	// [Doruk-Aksoy] The ways out of a place by a map, on every layer that shows it.
	template <class D> unsigned Dirs(int cell, D dirs) const
	{
		unsigned all = dirs(cell);
		for (int twin = grid.twins[(size_t)cell]; twin != cell; twin = grid.twins[(size_t)twin])
			all |= dirs(twin);
		return all;
	}
};

template <class G> void RunAll(Flood &flood, const G &graph)
{
	int budget = 1 << 30;
	flood.Run(graph, budget);
	ASSERT_TRUE(flood.Done());
}

} // namespace

TEST(SmartChaseStories, WhereAWalkerStands)
{
	const std::vector<Slab> slabs = { { 64, 80, true }, { 160, 176, true }, { 90, 300, false } };
	const Story ground = ComputeStory(0, 256, slabs, 0), first = ComputeStory(0, 256, slabs, 1), second = ComputeStory(0, 256, slabs, 2);
	EXPECT_EQ(0, ground.floor);
	EXPECT_EQ(64, ground.ceiling);
	EXPECT_EQ(80, first.floor);
	EXPECT_EQ(160, first.ceiling);
	EXPECT_EQ(176, second.floor);
	EXPECT_EQ(256, second.ceiling);
	// [Doruk-Aksoy] A slab that is gone, one under the floor and one that reaches down through it leave no room.
	EXPECT_EQ(300, ComputeStory(0, 256, slabs, 3).ceiling);
	EXPECT_EQ(80, ComputeStory(100, 256, slabs, 1).ceiling);
	EXPECT_EQ(0, ComputeStory(0, 256, { { -8, 40, true } }, 0).ceiling);
}

TEST(SmartChaseStories, WhichStoryFeetAreOn)
{
	const std::vector<Slab> slabs = { { 160, 176, true }, { 64, 80, true }, { 90, 100, false } };
	EXPECT_EQ(0, ComputeStoryAt(79, slabs));
	EXPECT_EQ(2, ComputeStoryAt(80, slabs));
	EXPECT_EQ(2, ComputeStoryAt(120, slabs));
	EXPECT_EQ(1, ComputeStoryAt(176, slabs));
	EXPECT_EQ(1, ComputeStoryAt(500, slabs));
	EXPECT_EQ(0, ComputeStoryAt(500, {}));
}

TEST(SmartChaseStories, LayersHoldABridgeOfManySectors)
{
	// [Doruk-Aksoy] Sectors 1 to 3 carry the bridge, the middle one under a second slab that leads nowhere.
	const std::vector<StoryStep> steps = { { 0, 0, 1, 0 }, { 0, 0, 1, 1 }, { 1, 1, 2, 1 }, { 2, 1, 3, 1 }, { 3, 1, 4, 0 }, { 1, 0, 2, 0 } };
	Layers layers;
	ComputeLayers({ 0, 1, 2, 1, 0 }, steps, kMaxLayers, layers);
	ASSERT_EQ(3u, layers.size());
	EXPECT_EQ((std::vector<uint8_t>{ 0, 0, 0, 0, 0 }), layers[0]);
	EXPECT_EQ((std::vector<uint8_t>{ 0, 1, 1, 1, 0 }), layers[1]);
	EXPECT_EQ((std::vector<uint8_t>{ 0, 0, 2, 0, 0 }), layers[2]);
}

TEST(SmartChaseStories, LayersFollowARampThatClimbsOverItself)
{
	// [Doruk-Aksoy] The ground leads to 1's first slab, that to 2's first, that back over 1 to its second, and that to 3 where a slab of its own stands under it.
	const std::vector<StoryStep> steps = { { 0, 0, 1, 1 }, { 1, 1, 2, 1 }, { 2, 1, 1, 2 }, { 1, 2, 3, 0 }, { 0, 0, 3, 1 } };
	Layers layers;
	ComputeLayers({ 0, 2, 1, 1 }, steps, kMaxLayers, layers);
	EXPECT_LE(layers.size(), 4u);
	for (const StoryStep &step : steps)
		EXPECT_TRUE(Shows(layers, step)) << step.sectorA << " " << step.storyA << " to " << step.sectorB << " " << step.storyB;
}

TEST(SmartChaseStories, NoMoreLayersThanAllowed)
{
	const std::vector<StoryStep> steps = { { 0, 1, 1, 1 }, { 0, 1, 1, 2 }, { 0, 2, 1, 1 }, { 0, 0, 1, 2 }, { 0, 2, 1, 0 } };
	Layers layers;
	ComputeLayers({ 5, 2 }, steps, 2, layers);
	EXPECT_EQ(2u, layers.size());
	ComputeLayers({ 5, 2 }, {}, 1, layers);
	EXPECT_EQ(1u, layers.size());
	ComputeLayers({ 5, 2 }, steps, 12, layers);
	for (const StoryStep &step : steps)
		EXPECT_TRUE(Shows(layers, step));
}

TEST(SmartChaseStories, OverAndUnderABridgeAreApart)
{
	const Bridge level;
	EXPECT_EQ(level.Area(level.Cell(200, 512)), level.Area(level.Cell(1000, 512)));
	EXPECT_EQ(level.Area(level.Cell(200, 512)), level.Area(level.Cell(640, 512, 1)));
	EXPECT_EQ(level.Area(level.Cell(640, 100)), level.Area(level.Cell(640, 900)));
	EXPECT_EQ(level.Area(level.Cell(640, 100)), level.Area(level.Cell(640, 512)));
	EXPECT_NE(level.Area(level.Cell(200, 512)), level.Area(level.Cell(640, 100)));
	// [Doruk-Aksoy] Far from the bridge the second layer is empty, and beside it both show the bank.
	EXPECT_EQ(0u, level.links.dirs[(size_t)level.Cell(100, 100, 1)]);
	EXPECT_EQ(level.Cell(100, 100), level.grid.twins[(size_t)level.Cell(100, 100)]);
	EXPECT_EQ(level.Cell(470, 512, 1), level.grid.twins[(size_t)level.Cell(470, 512)]);
	EXPECT_EQ(level.Cell(470, 512), level.grid.twins[(size_t)level.Cell(470, 512, 1)]);
	EXPECT_EQ(level.Cell(640, 512), level.grid.twins[(size_t)level.Cell(640, 512)]);
}

TEST(SmartChaseStories, MapsLeadOverABridge)
{
	const Bridge level;
	const int target = level.Cell(1000, 512), walker = level.Cell(200, 512);
	const CellWindow window(level.grid, level.links, target, 60);
	EXPECT_EQ(window.NodeOf(walker) + (window.h << window.shift), window.NodeOf(walker + level.grid.PerLayer()));
	Flood near;
	near.Start(window.Size(), { window.NodeOf(target) }, {});
	RunAll(near, window);
	EXPECT_EQ(ComputeStraightCost(level.grid, walker, target), near.dist[(size_t)window.NodeOf(walker)]);
	const PocketGraph graph(level.grid, level.pockets);
	Flood far;
	far.Start(graph.Size(), { level.Node(target) }, {});
	RunAll(far, graph);
	for (const bool isFar : { false, true })
	{
		int cell = walker, steps = 0;
		for (; steps < 200 && cell % level.grid.PerLayer() != target; steps++)
		{
			auto dirs = [&](int at) { return isFar ? ComputeFarDirs(level.grid, level.links, level.pockets, far.dist, at, 0) : ComputeNearDirs(window, near.dist, at, 0); };
			if (isFar && level.Node(cell % level.grid.PerLayer()) == level.Node(target))
				break;
			ASSERT_NE(0u, level.Dirs(cell, dirs)) << cell;
			// [Doruk-Aksoy] On along whichever layer shows the way.
			while (dirs(cell) == 0)
				cell = level.grid.twins[(size_t)cell];
			int d = 0;
			while (!(dirs(cell) >> d & 1))
				d++;
			cell += kDirY[d] * level.grid.w + kDirX[d];
		}
		EXPECT_LT(steps, 60) << isFar;
	}
	// [Doruk-Aksoy] Nobody in the trench has a way up.
	EXPECT_EQ(kUnreached, near.dist[(size_t)window.NodeOf(level.Cell(640, 512))]);
	EXPECT_EQ(kUnreached, far.dist[(size_t)level.Node(level.Cell(640, 100))]);
}

TEST(SmartChaseStories, PlacesOnALayerKeepTheirPosition)
{
	const Bridge level;
	const int over = level.Cell(640, 512, 1);
	EXPECT_EQ(1, level.grid.LayerOf(over));
	EXPECT_EQ(level.grid.RowOf(level.Cell(640, 512)), level.grid.RowOf(over));
	EXPECT_EQ(over, ComputeStandingCell(level.grid, level.links, 640 * kUnit, 512 * kUnit, 62 * kUnit, 1));
	// [Doruk-Aksoy] Beside the bridge's rail the walker stands for the nearest cell on the bridge.
	EXPECT_EQ(1, level.grid.LayerOf(ComputeStandingCell(level.grid, level.links, 640 * kUnit, 460 * kUnit, 62 * kUnit, 1)));
	EXPECT_EQ(-1, ComputeStandingCell(level.grid, level.links, 9000 * kUnit, 0, 62 * kUnit, 1));
	int64_t x, y, x0, y0;
	ComputeExitPoint(level.grid, level.links, over, 0, 640 * kUnit, 512 * kUnit, x, y);
	ComputeExitPoint(level.grid, level.links, level.Cell(640, 512), 2, 640 * kUnit, 512 * kUnit, x0, y0);
	EXPECT_LT(y, 576 * kUnit);
	EXPECT_LT(y0, 576 * kUnit);
	EXPECT_GT(x, 640 * kUnit - 1);
	EXPECT_EQ(ComputeLegCalls(level.grid, level.Cell(640, 512), 2, 3, 640 * kUnit, 512 * kUnit, 8 * kUnit), ComputeLegCalls(level.grid, over, 2, 3, 640 * kUnit, 512 * kUnit, 8 * kUnit));
}

// [Doruk-Aksoy] A lift car drawn in a room of its own floor stops a walker where that is higher or far lower than the floor it came to.
TEST(SmartChaseStories, APolyobjectBringsItsRoomAlong)
{
	auto over = [](Story here, Story front, Story back) {
		ComputeOver(here, front, back);
		return std::vector<int64_t>{ front.floor, back.floor, front.ceiling, back.ceiling };
	};
	EXPECT_EQ((std::vector<int64_t>{ 88, 712, 864, 864 }), over({ 88, 872 }, { 712, 864 }, { 712, 864 }));
	EXPECT_EQ((std::vector<int64_t>{ 0, 128, 256, 256 }), over({ 128, 256 }, { 0, 512 }, { 16, 512 }));
	EXPECT_EQ((std::vector<int64_t>{ 0, 24, 100, 100 }), over({ 0, 256 }, { 24, 256 }, { 0, 100 }));
}

TEST(SmartChaseStories, ALiftStopsWhereAFloorIsNearest)
{
	EXPECT_EQ(0, ComputeStop(0, 128, 10));
	EXPECT_EQ(128, ComputeStop(0, 128, 120));
	EXPECT_EQ(0, ComputeStop(0, 128, 64));
}
