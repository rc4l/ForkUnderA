// [Doruk-Aksoy] CVARINFO's attribute words and the kinds they make.
#include "cvarinfo_compute.h"

#include <gtest/gtest.h>

using namespace zx;

TEST(CVarInfoAttribute, NamesEachWordWhateverTheCase)
{
	EXPECT_EQ(ComputeCVarInfoAttribute("server"), kCVarInfoServer);
	EXPECT_EQ(ComputeCVarInfoAttribute("USER"), kCVarInfoUser);
	EXPECT_EQ(ComputeCVarInfoAttribute("NoArchive"), kCVarInfoNoArchive);
	EXPECT_EQ(ComputeCVarInfoAttribute("local"), kCVarInfoLocal);
	EXPECT_EQ(ComputeCVarInfoAttribute("nosave"), kCVarInfoNoSave);
	EXPECT_EQ(ComputeCVarInfoAttribute("Cheat"), kCVarInfoCheat);
	EXPECT_EQ(ComputeCVarInfoAttribute("latch"), kCVarInfoLatch);
	EXPECT_EQ(ComputeCVarInfoAttribute("servers"), 0);
	EXPECT_EQ(ComputeCVarInfoAttribute("serve"), 0);
	EXPECT_EQ(ComputeCVarInfoAttribute("int"), 0);
	EXPECT_EQ(ComputeCVarInfoAttribute(nullptr), 0);
}

TEST(CVarInfoKind, NeedsOneOfServerAndUserUnlessLocalOrNoSave)
{
	EXPECT_TRUE(ComputeCVarInfoKind(kCVarInfoServer).valid);
	EXPECT_TRUE(ComputeCVarInfoKind(kCVarInfoUser).valid);
	EXPECT_FALSE(ComputeCVarInfoKind(0).valid);
	EXPECT_FALSE(ComputeCVarInfoKind(kCVarInfoServer | kCVarInfoUser).valid);
	EXPECT_TRUE(ComputeCVarInfoKind(kCVarInfoLocal).valid);
	EXPECT_TRUE(ComputeCVarInfoKind(kCVarInfoNoSave).valid);
	EXPECT_FALSE(ComputeCVarInfoKind(kCVarInfoCheat | kCVarInfoLatch).valid);
}

TEST(CVarInfoKind, NoSaveDropsServerAndUser)
{
	const CVarInfoKind server = ComputeCVarInfoKind(kCVarInfoServer | kCVarInfoNoSave);
	EXPECT_TRUE(server.valid);
	EXPECT_FALSE(server.server);
	EXPECT_FALSE(server.user);
	const CVarInfoKind user = ComputeCVarInfoKind(kCVarInfoUser | kCVarInfoNoSave);
	EXPECT_FALSE(user.user);
	EXPECT_TRUE(user.archive);
	const CVarInfoKind kept = ComputeCVarInfoKind(kCVarInfoServer);
	EXPECT_TRUE(kept.server);
	EXPECT_FALSE(kept.user);
}

TEST(CVarInfoKind, CarriesArchiveCheatAndLatch)
{
	const CVarInfoKind plain = ComputeCVarInfoKind(kCVarInfoServer);
	EXPECT_TRUE(plain.archive);
	EXPECT_FALSE(plain.cheat);
	EXPECT_FALSE(plain.latch);
	const CVarInfoKind all = ComputeCVarInfoKind(kCVarInfoServer | kCVarInfoNoArchive | kCVarInfoCheat | kCVarInfoLatch);
	EXPECT_FALSE(all.archive);
	EXPECT_TRUE(all.cheat);
	EXPECT_TRUE(all.latch);
}
