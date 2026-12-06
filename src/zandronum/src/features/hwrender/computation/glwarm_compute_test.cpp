// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "features/hwrender/computation/glwarm_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] Every program's stage, text, record path and key, newlines and digits included, come back from the batch as they went in.
TEST(GLWarm, ABatchReadsBackWhole)
{
	const std::vector<GLWarmProgram> in = { { true, "#version 430\nvoid main() {}\n", "C:/cache dir/a.bin", "0123abcd" }, { false, "12\nf 3 1 1\n", "", "" }, { false, "", "p", "k" } };
	std::vector<GLWarmProgram> out;
	ASSERT_TRUE(ComputeReadGLWarmBatch(ComputeGLWarmBatch(in), out));
	ASSERT_EQ(in.size(), out.size());
	for (size_t i = 0; i < in.size(); i++)
	{
		EXPECT_EQ(in[i].vertex, out[i].vertex);
		EXPECT_EQ(in[i].text, out[i].text);
		EXPECT_EQ(in[i].path, out[i].path);
		EXPECT_EQ(in[i].key, out[i].key);
	}
	ASSERT_TRUE(ComputeReadGLWarmBatch(ComputeGLWarmBatch({}), out));
	EXPECT_TRUE(out.empty());
}

// [Doruk-Aksoy] A file that is not a whole batch reads as nothing, so a helper handed one links nothing.
TEST(GLWarm, ABrokenBatchReadsAsNothing)
{
	std::vector<GLWarmProgram> out;
	const std::string whole = ComputeGLWarmBatch({ { false, "abc", "p", "k" } });
	EXPECT_FALSE(ComputeReadGLWarmBatch("", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch("not a batch\nf 3 1 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(whole.substr(0, whole.size() - 1), out));
	const std::string head = whole.substr(0, whole.find("f 3"));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f 3 1 1", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "x 3 1 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f-3 1 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f \nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f 3a 1 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f 3 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f 3  1 1\nabcpk", out));
	EXPECT_FALSE(ComputeReadGLWarmBatch(head + "f 3 1 1234567890\nabcpk", out));
	EXPECT_TRUE(out.empty());
}

// [Doruk-Aksoy] Chunks cover every program once, in order, the last one short.
TEST(GLWarm, ChunksCoverEveryProgramInOrder)
{
	EXPECT_EQ((std::vector<std::pair<int, int>>{ { 0, 4 }, { 4, 8 }, { 8, 10 } }), ComputeGLWarmChunks(10, 4));
	EXPECT_EQ((std::vector<std::pair<int, int>>{ { 0, 1 }, { 1, 2 } }), ComputeGLWarmChunks(2, 0));
	EXPECT_TRUE(ComputeGLWarmChunks(0, 4).empty());
}

// [Doruk-Aksoy] A quarter of the threads run helpers, at least one and at most the cap, and never more than there are chunks.
TEST(GLWarm, LanesFollowTheThreadsWithinBounds)
{
	EXPECT_EQ(1, ComputeGLWarmLanes(2, 10));
	EXPECT_EQ(4, ComputeGLWarmLanes(16, 10));
	EXPECT_EQ(kGLWarmMaxLanes, ComputeGLWarmLanes(64, 100));
	EXPECT_EQ(3, ComputeGLWarmLanes(64, 3));
	EXPECT_EQ(0, ComputeGLWarmLanes(16, 0));
}

// [Doruk-Aksoy] A free helper takes a wanted queued chunk before an earlier unwanted one, and none once all are taken.
TEST(GLWarm, AWantedChunkGoesFirst)
{
	EXPECT_EQ(1, ComputeNextGLWarmChunk({ kGLWarmEnded, kGLWarmQueued, kGLWarmQueued }, {}));
	EXPECT_EQ(2, ComputeNextGLWarmChunk({ kGLWarmEnded, kGLWarmQueued, kGLWarmQueued }, { false, false, true }));
	EXPECT_EQ(1, ComputeNextGLWarmChunk({ kGLWarmQueued, kGLWarmQueued }, { false, true }));
	EXPECT_EQ(0, ComputeNextGLWarmChunk({ kGLWarmQueued, kGLWarmRunning }, { false, true }));
	EXPECT_EQ(-1, ComputeNextGLWarmChunk({ kGLWarmRunning, kGLWarmEnded }, { true, true }));
}

// [Doruk-Aksoy] A chunk is wanted for a wanted shader's program or a shared vertex stage, and not for others' alone.
TEST(GLWarm, AChunkIsWantedForItsShadersPrograms)
{
	const std::vector<std::pair<int, int>> chunks = { { 0, 2 }, { 2, 4 }, { 4, 6 }, { 6, 8 } };
	const std::vector<int> owner = { -1, 0, 0, 1, 1, 2, 2 };
	EXPECT_EQ((std::vector<bool>{ true, false, true, true }), ComputeGLWarmChunksWanted(chunks, owner, { false, false, true }));
	EXPECT_EQ((std::vector<bool>{ true, true, false, false }), ComputeGLWarmChunksWanted(chunks, owner, { true, false, false }));
	EXPECT_EQ((std::vector<bool>{ true, false, false, false }), ComputeGLWarmChunksWanted(chunks, owner, {}));
}

// [Doruk-Aksoy] The shared vertex stages go first, then each shader's programs together, each group in its first order.
TEST(GLWarm, ProgramsOrderByShader)
{
	EXPECT_EQ((std::vector<int>{ 0, 1, 2, 5, 3, 6, 4 }), ComputeGLWarmOrder({ -1, -1, 0, 1, 2, 0, 1 }));
	EXPECT_TRUE(ComputeGLWarmOrder({}).empty());
}

// [Doruk-Aksoy] The wait is over once no wanted chunk is still queued or running.
TEST(GLWarm, WantedChunksEndTheWait)
{
	EXPECT_TRUE(ComputeGLWarmWantedEnded({ kGLWarmQueued, kGLWarmEnded }, { false, true }));
	EXPECT_FALSE(ComputeGLWarmWantedEnded({ kGLWarmRunning, kGLWarmEnded }, { true, true }));
	EXPECT_FALSE(ComputeGLWarmWantedEnded({ kGLWarmEnded, kGLWarmQueued }, { true, true }));
	EXPECT_TRUE(ComputeGLWarmWantedEnded({ kGLWarmQueued }, {}));
}

// [Doruk-Aksoy] Only programs in a chunk that ended count as ended.
TEST(GLWarm, ProgramsEndWithTheirChunk)
{
	const std::vector<std::pair<int, int>> chunks = { { 0, 2 }, { 2, 4 }, { 4, 5 } };
	EXPECT_EQ((std::vector<bool>{ false, false, true, true, false }), ComputeGLWarmProgramsEnded(5, chunks, { kGLWarmRunning, kGLWarmEnded, kGLWarmQueued }));
	EXPECT_EQ((std::vector<bool>{ true, true, true }), ComputeGLWarmProgramsEnded(3, chunks, { kGLWarmEnded, kGLWarmEnded }));
	EXPECT_TRUE(ComputeGLWarmProgramsEnded(0, chunks, { kGLWarmEnded }).empty());
}

// [Doruk-Aksoy] An ask outside the batch is ready at once, a batch one once its chunk ends.
TEST(GLWarm, AsksAreReadyOutsideTheBatchOrOnceTheirChunkEnds)
{
	const std::vector<std::pair<int, int>> chunks = { { 0, 2 }, { 2, 3 } };
	const std::vector<int> askOf = { 3, 1, 4, 9, -1 };
	EXPECT_EQ((std::vector<bool>{ true, false, true, false, false }), ComputeGLWarmAsksReady(5, askOf, chunks, { kGLWarmRunning, kGLWarmQueued }));
	EXPECT_EQ((std::vector<bool>{ true, true, true, true, false }), ComputeGLWarmAsksReady(5, askOf, chunks, { kGLWarmEnded, kGLWarmQueued }));
	EXPECT_EQ((std::vector<bool>{ true, true, true, true, true }), ComputeGLWarmAsksReady(5, askOf, chunks, { kGLWarmEnded, kGLWarmEnded }));
	EXPECT_TRUE(ComputeGLWarmAsksReady(0, askOf, chunks, { kGLWarmEnded, kGLWarmEnded }).empty());
}

// [Doruk-Aksoy] A helper's arguments read back as its batch and range; anything else is an ordinary launch.
TEST(GLWarm, HelperArgumentsReadBack)
{
	std::vector<std::string> args = { "forkundera.exe" };
	const std::vector<std::string> helper = ComputeGLWarmHelperArgs("C:/cache dir/batch.bin", 8, 16);
	args.insert(args.end(), helper.begin(), helper.end());
	std::string batch;
	int begin = -1, end = -1;
	ASSERT_TRUE(ComputeGLWarmArgs(args, batch, begin, end));
	EXPECT_EQ("C:/cache dir/batch.bin", batch);
	EXPECT_EQ(8, begin);
	EXPECT_EQ(16, end);
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-iwad", "a", "1", "2" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-fua_glwarm", "", "1", "2" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-fua_glwarm", "b", "x", "2" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-fua_glwarm", "b", "1", "" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-fua_glwarm", "b", "1", "1234567890" }, batch, begin, end));
	EXPECT_FALSE(ComputeGLWarmArgs({ "forkundera.exe", "-fua_glwarm", "b", "3", "2" }, batch, begin, end));
}

// [Doruk-Aksoy] Helpers link only where all four hold.
TEST(GLWarm, HelpersOnlyWhereTheDriverLinksWhenAsked)
{
	EXPECT_TRUE(ComputeGLWarmInHelpers(true, true, true, true));
	EXPECT_FALSE(ComputeGLWarmInHelpers(false, true, true, true));
	EXPECT_FALSE(ComputeGLWarmInHelpers(true, false, true, true));
	EXPECT_FALSE(ComputeGLWarmInHelpers(true, true, false, true));
	EXPECT_FALSE(ComputeGLWarmInHelpers(true, true, true, false));
}
