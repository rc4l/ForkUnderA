// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "features/hwrender/computation/glbinary_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] A binary and its format come back from a record's bytes as they went in, the format's high bits included.
TEST(GLBinary, ABinaryReadsBackWithItsFormat)
{
	const unsigned char bytes[] = { 1, 2, 3, 0, 255 };
	unsigned format = 0;
	std::vector<unsigned char> binary;
	ASSERT_TRUE(ComputeSplitGLBinaryCode(ComputeGLBinaryCode(0x8E21C0DEu, bytes, sizeof(bytes)), format, binary));
	EXPECT_EQ(0x8E21C0DEu, format);
	EXPECT_EQ(std::vector<unsigned char>(bytes, bytes + sizeof(bytes)), binary);
	EXPECT_EQ(4u, ComputeGLBinaryCode(7, NULL, 0).size());
}

// [Doruk-Aksoy] Bytes without a binary after the format read as none, so a cut-off record is linked from source instead.
TEST(GLBinary, ARecordWithoutABinaryReadsAsNone)
{
	unsigned format = 0;
	std::vector<unsigned char> binary = { 9 };
	EXPECT_FALSE(ComputeSplitGLBinaryCode(ComputeGLBinaryCode(7, NULL, 0), format, binary));
	EXPECT_TRUE(binary.empty());
	EXPECT_FALSE(ComputeSplitGLBinaryCode({}, format, binary));
}

// [Doruk-Aksoy] Another driver, stage or text keys another record, so a binary is only ever loaded by the driver that made it from the same text.
TEST(GLBinary, TheKeyFollowsTheDriverTheStageAndTheText)
{
	const std::string tag = ComputeGLDriverTag("4.6.0 NVIDIA 576.88", "NVIDIA GeForce RTX 4080");
	EXPECT_EQ("gl:4.6.0 NVIDIA 576.88|NVIDIA GeForce RTX 4080", tag);
	const std::string key = ComputeBytecodeCacheKey(ComputeGLBinaryAsk(2, "void main() {}", tag));
	EXPECT_EQ(key, ComputeBytecodeCacheKey(ComputeGLBinaryAsk(2, "void main() {}", tag)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeGLBinaryAsk(1, "void main() {}", tag)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeGLBinaryAsk(2, "void main() { }", tag)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeGLBinaryAsk(2, "void main() {}", ComputeGLDriverTag("4.6.0 NVIDIA 580.10", "NVIDIA GeForce RTX 4080"))));
}
