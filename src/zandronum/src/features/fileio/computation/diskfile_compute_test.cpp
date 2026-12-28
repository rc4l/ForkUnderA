// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fileio/computation/diskfile_compute.h"
#include "features/fileio/computation/readfile_compute.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <ctime>
#include <string>

namespace {

TEST(DiskFile, AWrittenFileReadsBackWholeWithItsStamp)
{
	const std::string path = "diskfile_compute_written.tmp";
	const std::string text = std::string("a\r\nb") + '\0' + "c";
	const long long before = static_cast<long long>(time(nullptr));
	ASSERT_TRUE(zx::ComputeWriteWholeFile(path, text));
	EXPECT_EQ(zx::ComputeFileText(path.c_str()), text);

	long long size = 0, mtime = 0;
	EXPECT_TRUE(zx::ComputeFileStamp(path, size, mtime));
	EXPECT_EQ(size, static_cast<long long>(text.size()));
	EXPECT_NEAR(static_cast<double>(mtime), static_cast<double>(before), 60.0);

	ASSERT_TRUE(zx::ComputeWriteWholeFile(path, ""));
	EXPECT_TRUE(zx::ComputeFileStamp(path, size, mtime));
	EXPECT_EQ(size, 0);
	remove(path.c_str());
}

TEST(DiskFile, NoFolderIsNoFile)
{
	long long size = 5, mtime = 6;
	EXPECT_FALSE(zx::ComputeWriteWholeFile("no/such/diskfile_compute.tmp", "x"));
	EXPECT_FALSE(zx::ComputeFileStamp("no/such/diskfile_compute.tmp", size, mtime));
	EXPECT_EQ(size, 5);
	EXPECT_EQ(mtime, 6);
}

#ifdef __linux__
TEST(DiskFile, AFullDiskIsAFailedWrite)
{
	// [Doruk-Aksoy] A short text fails at the close and one past the stream's buffer at the write.
	EXPECT_FALSE(zx::ComputeWriteWholeFile("/dev/full", "x"));
	EXPECT_FALSE(zx::ComputeWriteWholeFile("/dev/full", std::string(1 << 20, 'x')));
}
#endif

} // namespace
