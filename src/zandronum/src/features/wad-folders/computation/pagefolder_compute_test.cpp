// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/wad-folders/computation/pagefolder_compute.h"
#include "features/wad-download/computation/downloadplan_compute.h"

#include <gtest/gtest.h>

using namespace zx;

TEST(PageFolder, SourceNamesTheFileAsItIsSpelled)
{
	EXPECT_EQ("My Map (v2).wad", ComputePageFolderName(ComputePageFolderSource("My Map (v2).wad")));
	EXPECT_EQ("100%.pk3", ComputePageFolderName(ComputePageFolderSource("100%.pk3")));
}

TEST(PageFolder, SiteIsNotTheFolder)
{
	EXPECT_EQ("", ComputePageFolderName("https://example.org/wads/brutal.wad"));
	EXPECT_EQ("", ComputePageFolderName("folder://"));
	EXPECT_EQ("", ComputePageFolderName(""));
}

TEST(PageFolder, ConsoleNamesThePlayersFolder)
{
	EXPECT_EQ("your folder", DownloadSourceName(ComputePageFolderSource("brutal.wad")));
}
