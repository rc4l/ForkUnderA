// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/compositetwin_compute.h"

#include <gtest/gtest.h>

#include <utility>

using namespace zx::materials;

namespace {

const int kPatchA = 1, kPatchB = 2, kRemap = 3;

CompositePart Part(const void *texture, int x, int y)
{
	return CompositePart{ texture, nullptr, x, y, 0, 0, 0, 0x10000 };
}

CompositeShape Shape(std::vector<CompositePart> parts, int w = 256, int h = 256, int use = 4)
{
	return CompositeShape{ w, h, use, true, parts };
}

} // namespace

TEST(CompositeTwin, AnIdenticalCompositeTakesTheFirstOnesPicture)
{
	const std::vector<CompositeShape> shapes = { Shape({ Part(&kPatchA, 10, 20) }), Shape({ Part(&kPatchB, 0, 0) }),
		Shape({ Part(&kPatchA, 10, 20) }), Shape({ Part(&kPatchA, 10, 20) }) };
	EXPECT_EQ((std::vector<int>{ -1, -1, 0, 0 }), ComputeCompositeTwins(shapes));
}

TEST(CompositeTwin, AnyDifferenceInSizeUseOrAPartKeepsItsOwnPicture)
{
	const CompositeShape base = Shape({ Part(&kPatchA, 10, 20), Part(&kPatchB, 4, 4) });
	std::vector<CompositeShape> shapes = { base };
	auto with = [&](void (*change)(CompositeShape &)) { CompositeShape s = base; change(s); shapes.push_back(s); };
	with([](CompositeShape &s) { s.width = 128; });
	with([](CompositeShape &s) { s.height = 128; });
	with([](CompositeShape &s) { s.use = 1; });
	with([](CompositeShape &s) { s.parts[1].texture = &kPatchA; });
	with([](CompositeShape &s) { s.parts[1].translation = &kRemap; });
	with([](CompositeShape &s) { s.parts[1].originX = 5; });
	with([](CompositeShape &s) { s.parts[1].originY = 5; });
	with([](CompositeShape &s) { s.parts[1].rotate = 90; });
	with([](CompositeShape &s) { s.parts[1].op = 2; });
	with([](CompositeShape &s) { s.parts[1].blend = 0xFF00FF00u; });
	with([](CompositeShape &s) { s.parts[1].alpha = 0x8000; });
	with([](CompositeShape &s) { s.parts.pop_back(); });
	// [Doruk-Aksoy] The same parts drawn in another order lay them over each other differently.
	with([](CompositeShape &s) { std::swap(s.parts[0], s.parts[1]); });
	for (const int twin : ComputeCompositeTwins(shapes)) EXPECT_EQ(-1, twin);
}

TEST(CompositeTwin, AnUnshareableOrEmptyCompositeNeitherSharesNorIsShared)
{
	CompositeShape held = Shape({ Part(&kPatchA, 0, 0) });
	held.shareable = false;
	const std::vector<CompositeShape> shapes = { held, Shape({ Part(&kPatchA, 0, 0) }), held, Shape({}), Shape({}) };
	EXPECT_EQ((std::vector<int>{ -1, -1, -1, -1, -1 }), ComputeCompositeTwins(shapes));
	EXPECT_TRUE(ComputeCompositeTwins({}).empty());
}
