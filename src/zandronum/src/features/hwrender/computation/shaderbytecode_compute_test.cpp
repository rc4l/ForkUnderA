// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "features/hwrender/computation/shaderbytecode_compute.h"

using namespace zx::hwrender;

static BytecodeAsk Ask()
{
	return BytecodeAsk{ 2, "void main() {}", 50u, 0, 1, "abc123" };
}

// [Doruk-Aksoy] Any input that changes what the compiler makes changes the key, so a stale bytecode is never taken for a new one.
TEST(ShaderBytecode, EveryInputChangesTheKey)
{
	const std::string key = ComputeBytecodeCacheKey(Ask());
	EXPECT_EQ(32u, key.size());
	EXPECT_EQ(key, ComputeBytecodeCacheKey(Ask()));
	BytecodeAsk a = Ask(); a.stage = 1; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
	a = Ask(); a.source += " "; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
	a = Ask(); a.shaderModel = 51u; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
	a = Ask(); a.compiler = 1; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
	a = Ask(); a.optimization = 0; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
	a = Ask(); a.tag = "abc124"; EXPECT_NE(key, ComputeBytecodeCacheKey(a));
}

// [Doruk-Aksoy] Fields are length-prefixed, so moving a character from one field into the next is a different key.
TEST(ShaderBytecode, FieldBoundariesAreKeptApart)
{
	BytecodeAsk a = Ask(), b = Ask();
	a.source = "ab"; a.tag = "c";
	b.source = "a"; b.tag = "bc";
	EXPECT_NE(ComputeBytecodeCacheKey(a), ComputeBytecodeCacheKey(b));
}

// [Doruk-Aksoy] A record read back gives the bytes written, binary ones included.
TEST(ShaderBytecode, ARecordReadsBackItsBytecode)
{
	const std::string key = ComputeBytecodeCacheKey(Ask());
	const std::vector<unsigned char> code = { 'D', 'X', 'B', 'C', 0, 255, '\n', 7 };
	std::vector<unsigned char> back;
	EXPECT_TRUE(ComputeParseBytecodeRecord(ComputeBytecodeRecord(key, code), key, back));
	EXPECT_EQ(code, back);
}

// [Doruk-Aksoy] Another key's record, a cut-off one, an empty one, a foreign file and a size that lies are all refused, leaving the output empty.
TEST(ShaderBytecode, ABrokenOrForeignRecordIsRefused)
{
	const std::string key = ComputeBytecodeCacheKey(Ask());
	const std::vector<unsigned char> code = { 1, 2, 3, 4 };
	const std::string record = ComputeBytecodeRecord(key, code);
	std::vector<unsigned char> back = { 9 };
	BytecodeAsk other = Ask(); other.stage = 3;
	EXPECT_FALSE(ComputeParseBytecodeRecord(record, ComputeBytecodeCacheKey(other), back));
	EXPECT_TRUE(back.empty());
	EXPECT_FALSE(ComputeParseBytecodeRecord(record.substr(0, record.size() - 1), key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord(record + "x", key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord("", key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord("not a record", key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord(std::string("FUABC1\n") + key, key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord(std::string("FUABC1\n") + key + "\nx4\n1234", key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord(std::string("FUABC1\n") + key + "\n4", key, back));
	EXPECT_FALSE(ComputeParseBytecodeRecord(std::string("FUABC1\n") + key + "\n0\n", key, back));
}

// [Doruk-Aksoy] The file a key is kept in, under the folder of its API and that of the build.
TEST(ShaderBytecode, AKeyIsKeptInAFileOfItsOwnUnderItsApiAndBuild)
{
	EXPECT_EQ("/cache/fua-shaders/d3d11", ComputeBytecodeApiFolder("/cache", "d3d11"));
	EXPECT_EQ("/cache/fua-shaders/d3d11/00ff/0123456789abcdef0123456789abcdef.bin", ComputeBytecodeCachePath("/cache", "d3d11", "00ff", "0123456789abcdef0123456789abcdef"));
}

// [Doruk-Aksoy] A build's folder is 16 hex digits of its tag, the same for the same tag and another for another.
TEST(ShaderBytecode, EachBuildHasAFolderOfItsOwn)
{
	const std::string a = ComputeBytecodeBuildFolder("abc:123:4.5");
	EXPECT_EQ(16u, a.size());
	EXPECT_EQ(std::string::npos, a.find_first_not_of("0123456789abcdef"));
	EXPECT_EQ(a, ComputeBytecodeBuildFolder("abc:123:4.5"));
	EXPECT_NE(a, ComputeBytecodeBuildFolder("abc:123:4.6"));
	EXPECT_NE(a, ComputeBytecodeBuildFolder(""));
}

// [Doruk-Aksoy] Another build's folder goes once untouched past the age, never the running build's and never a younger one.
TEST(ShaderBytecode, OnlyOtherBuildsLeftUntouchedLongEnoughAreDropped)
{
	const std::vector<BytecodeFolder> folders = { { "current", 99.0 }, { "old", 15.0 }, { "recent", 3.0 }, { "edge", 14.0 }, { "older", 400.0 } };
	EXPECT_EQ((std::vector<std::string>{ "old", "older" }), ComputeStaleBytecodeFolders(folders, "current", 14.0));
	EXPECT_TRUE(ComputeStaleBytecodeFolders({}, "current", 14.0).empty());
	EXPECT_TRUE(ComputeStaleBytecodeFolders({ { "current", 1000.0 } }, "current", 14.0).empty());
}

// [Doruk-Aksoy] Every input to Vulkan's SPIR-V changes its key, the Diligent version included.
TEST(ShaderBytecode, SpirvKeysFollowEveryInput)
{
	const std::string key = ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 3, true, "abc", 256020u));
	EXPECT_EQ(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 3, true, "abc", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(2, "void main() {}", 1, 3, true, "abc", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() { }", 1, 3, true, "abc", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 2, true, "abc", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 3, false, "abc", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 3, true, "abd", 256020u)));
	EXPECT_NE(key, ComputeBytecodeCacheKey(ComputeSpirvAsk(1, "void main() {}", 1, 3, true, "abc", 256021u)));
}

// [Doruk-Aksoy] Only some bytes in whole words are SPIR-V Diligent takes.
TEST(ShaderBytecode, SpirvIsWholeWords)
{
	EXPECT_FALSE(ComputeSpirvSizeFits(0));
	EXPECT_FALSE(ComputeSpirvSizeFits(6));
	EXPECT_TRUE(ComputeSpirvSizeFits(8));
}
