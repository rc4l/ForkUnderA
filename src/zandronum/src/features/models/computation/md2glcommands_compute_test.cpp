// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/models/computation/md2glcommands_compute.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <gtest/gtest.h>

using namespace zx::models;

namespace {

// [MGOOOOOO] A GL command list as a file holds it, little-endian words, written a command at a time.
struct CommandList
{
	std::vector<unsigned char> bytes;

	void Word(uint32_t w)
	{
		for (int i = 0; i < 4; i++) bytes.push_back((unsigned char)(w >> (8 * i)));
	}

	// [MGOOOOOO] A command of `count` (positive a strip, negative a fan), each vertex given its index as s and ten times it as t.
	CommandList &Command(int32_t count, std::initializer_list<int> vertices)
	{
		Word((uint32_t)count);
		for (int v : vertices)
		{
			const float s = (float)v, t = v * 10.f;
			uint32_t w;
			memcpy(&w, &s, sizeof w);
			Word(w);
			memcpy(&w, &t, sizeof w);
			Word(w);
			Word((uint32_t)v);
		}
		return *this;
	}

	std::vector<GlCommandCorner> Triangles(int numVertices = 16) const
	{
		return ComputeGlCommandTriangles(bytes.data(), bytes.size(), numVertices);
	}
};

// [MGOOOOOO] The vertex each corner stands on, in order.
std::vector<int> Vertices(const std::vector<GlCommandCorner> &corners)
{
	std::vector<int> out;
	for (const GlCommandCorner &c : corners) out.push_back(c.vertex);
	return out;
}

} // namespace

// [MGOOOOOO] A strip's every second triangle has its first two corners swapped, so all four face the way its first does.
TEST(Md2GlCommands, AStripAlternatesItsFirstTwoCorners)
{
	const std::vector<GlCommandCorner> tris = CommandList().Command(6, { 0, 1, 2, 3, 4, 5 }).Command(0, {}).Triangles();
	EXPECT_EQ(Vertices(tris), (std::vector<int>{ 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5 }));
}

// [MGOOOOOO] A fan turns about its first corner.
TEST(Md2GlCommands, AFanTurnsAboutItsFirstCorner)
{
	const std::vector<GlCommandCorner> tris = CommandList().Command(-5, { 7, 1, 2, 3, 4 }).Command(0, {}).Triangles();
	EXPECT_EQ(Vertices(tris), (std::vector<int>{ 7, 1, 2, 7, 2, 3, 7, 3, 4 }));
}

// [MGOOOOOO] Each corner keeps the texture coordinates its command gives it, a negative one as it is, since the skin wraps.
TEST(Md2GlCommands, CornersKeepTheirOwnTextureCoordinates)
{
	CommandList list;
	list.Command(3, { 2, 3, 4 }).Command(0, {});
	const float negative = -40.f / 60;
	memcpy(&list.bytes[4 + 4], &negative, sizeof negative);
	const std::vector<GlCommandCorner> tris = list.Triangles();
	ASSERT_EQ(tris.size(), 3u);
	EXPECT_FLOAT_EQ(tris[0].s, 2.f);
	EXPECT_FLOAT_EQ(tris[0].t, negative);
	EXPECT_FLOAT_EQ(tris[2].s, 4.f);
	EXPECT_FLOAT_EQ(tris[2].t, 40.f);
}

// [MGOOOOOO] Commands follow one another until a zero count, and nothing after it is read.
TEST(Md2GlCommands, TheListEndsAtAZeroCount)
{
	CommandList list;
	list.Command(3, { 0, 1, 2 }).Command(-3, { 3, 4, 5 }).Command(0, {});
	list.Word(0xFFFFFFFFu);
	EXPECT_EQ(Vertices(list.Triangles()), (std::vector<int>{ 0, 1, 2, 3, 4, 5 }));
}

// [MGOOOOOO] A list that runs out without its zero count keeps every whole command, and one that is only its zero count draws nothing.
TEST(Md2GlCommands, AListWithoutItsZeroCountKeepsItsCommands)
{
	EXPECT_EQ(Vertices(CommandList().Command(3, { 0, 1, 2 }).Triangles()), (std::vector<int>{ 0, 1, 2 }));
	EXPECT_TRUE(CommandList().Command(0, {}).Triangles().empty());
	EXPECT_TRUE(ComputeGlCommandTriangles(nullptr, 0, 16).empty());
}

// [MGOOOOOO] A command of fewer than three corners draws nothing, and the next one is still read.
TEST(Md2GlCommands, ACommandOfTwoCornersDrawsNothing)
{
	EXPECT_EQ(Vertices(CommandList().Command(2, { 0, 1 }).Command(-3, { 1, 2, 3 }).Command(0, {}).Triangles()), (std::vector<int>{ 1, 2, 3 }));
}

// [MGOOOOOO] A command whose corners run past the list, a negative count included, leaves the whole list unread.
TEST(Md2GlCommands, ACommandPastTheListLeavesNothing)
{
	CommandList list;
	list.Command(3, { 0, 1, 2 }).Command(4, { 0, 1, 2 });
	EXPECT_TRUE(list.Triangles().empty());
	EXPECT_TRUE(CommandList().Command(INT32_MIN, {}).Triangles().empty());
}

// [MGOOOOOO] A corner on a vertex the frames do not have, past the last or below the first, leaves the whole list unread.
TEST(Md2GlCommands, ACornerOffTheFramesVerticesLeavesNothing)
{
	EXPECT_TRUE(CommandList().Command(3, { 0, 1, 2 }).Command(3, { 0, 1, 8 }).Command(0, {}).Triangles(8).empty());
	EXPECT_TRUE(CommandList().Command(3, { 0, -1, 2 }).Command(0, {}).Triangles(8).empty());
	EXPECT_EQ(CommandList().Command(3, { 0, 1, 7 }).Command(0, {}).Triangles(8).size(), 3u);
}
