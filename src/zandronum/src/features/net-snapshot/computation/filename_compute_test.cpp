// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/net-snapshot/computation/filename_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

TEST(NetSnapshotFileName, TakesAPlainName)
{
	EXPECT_FALSE(ComputeSnapFileNameBad("run1"));
	EXPECT_FALSE(ComputeSnapFileNameBad("run 1.zsnap"));
	EXPECT_FALSE(ComputeSnapFileNameBad("console"));
	EXPECT_FALSE(ComputeSnapFileNameBad("com10"));
}

TEST(NetSnapshotFileName, RefusesNothingAndAPath)
{
	EXPECT_TRUE(ComputeSnapFileNameBad(""));
	EXPECT_TRUE(ComputeSnapFileNameBad("a/b"));
	EXPECT_TRUE(ComputeSnapFileNameBad("..\\b"));
	EXPECT_TRUE(ComputeSnapFileNameBad("c:b"));
}

TEST(NetSnapshotFileName, RefusesADeviceInAnyCaseAndWithAnyExtension)
{
	for (const char *pszName : { "con", "PRN", "Nul", "com1", "LPT9", "con.zsnap", "nul.a.b" })
		EXPECT_TRUE(ComputeSnapFileNameBad(pszName)) << pszName;
}
