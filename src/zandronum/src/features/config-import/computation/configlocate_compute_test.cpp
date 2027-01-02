// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-import/computation/configlocate_compute.h"

#include "gtest/gtest.h"

#include <map>
#include <string>
#include <vector>

using namespace zx::configimport;

namespace
{

typedef std::map<std::string, std::vector<std::string>> Disk;

std::vector<std::string> Find(const Disk &disk, const std::vector<std::string> &folders, const std::string &user = "Ann")
{
	std::vector<std::string> out;
	const auto list = [&disk](const std::string &folder, std::vector<std::string> &names)
	{
		const auto found = disk.find(folder);
		if (found != disk.end()) names = found->second;
	};
	for (const FoundIni &ini : ComputeFindInis(folders, user, list)) out.push_back(ini.port + "=" + ini.path);
	return out;
}

typedef std::vector<std::string> Names;

} // namespace

TEST(ConfigLocate, NamesThePortAnIniBelongsTo)
{
	EXPECT_EQ(ComputeIniPort("zandronum.ini"), "Zandronum");
	EXPECT_EQ(ComputeIniPort("Zandronum-Ann.INI"), "Zandronum");
	EXPECT_EQ(ComputeIniPort("uzdoom_portable.ini"), "UZDoom");
	EXPECT_EQ(ComputeIniPort("q-zandronum.ini"), "Q-Zandronum");
	EXPECT_EQ(ComputeIniPort("zdoom.ini"), "ZDoom");
}

TEST(ConfigLocate, OtherFilesAreNoPortsIni)
{
	EXPECT_EQ(ComputeIniPort("forkundera.ini"), "");
	EXPECT_EQ(ComputeIniPort("zandronum.cfg"), "");
	EXPECT_EQ(ComputeIniPort("zandronumold.ini"), "");
	EXPECT_EQ(ComputeIniPort("zan"), "");
}

TEST(ConfigLocate, LooksInEachPortsSubfolderThenThePlainFolders)
{
	const Names folders = ComputeIniFolders({ "", "C:/Docs/" }, { "C:/Zan", "", "C:/Zan" });
	EXPECT_EQ(folders.front(), "C:/Docs/Zandronum");
	EXPECT_EQ(folders[1], "C:/Docs/zandronum");
	EXPECT_EQ(folders.back(), "C:/Zan");
	EXPECT_EQ(folders.size(), 15u);
}

TEST(ConfigLocate, TakesThePortableIniThenTheUsersThenTheSharedOneThenAnothers)
{
	EXPECT_EQ(Find({ { "d", { "gzdoom.ini", "gzdoom-ann.ini", "gzdoom_portable.ini" } } }, { "d" }), Names{ "GZDoom=d/gzdoom_portable.ini" });
	EXPECT_EQ(Find({ { "d", { "gzdoom-bob.ini", "gzdoom.ini", "gzdoom-ann.ini" } } }, { "d" }), Names{ "GZDoom=d/gzdoom-ann.ini" });
	EXPECT_EQ(Find({ { "d", { "gzdoom-bob.ini", "gzdoom.ini" } } }, { "d" }), Names{ "GZDoom=d/gzdoom.ini" });
	EXPECT_EQ(Find({ { "d", { "gzdoom-bob.ini", "gzdoom-cat.ini" } } }, { "d" }), Names{ "GZDoom=d/gzdoom-bob.ini" });
}

TEST(ConfigLocate, FindsEveryPortInAFolderAndOneFileOnlyOnce)
{
	const Disk disk = { { "d/", { "zandronum.ini", "uzdoom.ini", "readme.txt" } }, { "D", { "zandronum.ini" } }, { "d", { "zandronum.ini" } } };
	EXPECT_EQ(Find(disk, { "d/", "D", "missing" }), (Names{ "Zandronum=d/zandronum.ini", "UZDoom=d/uzdoom.ini" }));
	EXPECT_EQ(Find({ { "C:\\Zan\\", { "zandronum.ini" } } }, { "C:\\Zan\\" }), Names{ "Zandronum=C:\\Zan\\zandronum.ini" });
	EXPECT_EQ(Find({ { "", { "zandronum.ini" } } }, { "" }), Names{ "Zandronum=zandronum.ini" });
}

TEST(ConfigLocate, LabelsKeepTheFoldersTailWithinTheRoom)
{
	const FoundIni ini = { "C:/Games/Ports/Zan/zandronum.ini", "Zandronum" };
	EXPECT_EQ(ComputeIniLabel(ini, 60), "Zandronum (C:/Games/Ports/Zan)");
	EXPECT_EQ(ComputeIniLabel(ini, 22), "Zandronum (...rts/Zan)");
	EXPECT_EQ(ComputeIniLabel(ini, 22).size(), 22u);
	EXPECT_EQ(ComputeIniLabel(ini, 12), "Zandronum");
}

TEST(ConfigLocate, SplitsAPathAtEitherSeparator)
{
	EXPECT_EQ(ComputePathFolder("C:\\Zan/zandronum.ini"), "C:\\Zan");
	EXPECT_EQ(ComputePathFile("C:\\Zan\\zandronum.ini"), "zandronum.ini");
	EXPECT_EQ(ComputePathFolder("zandronum.ini"), "");
	EXPECT_EQ(ComputePathFile("zandronum.ini"), "zandronum.ini");
}

TEST(ConfigLocate, ABackupNeverTakesAnEarlierOnesName)
{
	Names taken;
	const auto exists = [&taken](const std::string &path)
	{
		for (const std::string &name : taken) if (name == path) return true;
		return false;
	};
	EXPECT_EQ(ComputeBackupPath("d/forkundera.ini", exists), "d/forkundera-before-import.ini");
	taken = { "d/forkundera-before-import.ini", "d/forkundera-before-import-2.ini" };
	EXPECT_EQ(ComputeBackupPath("d/forkundera.ini", exists), "d/forkundera-before-import-3.ini");
	EXPECT_EQ(ComputeBackupPath("d/settings", exists), "d/settings-before-import.ini");
}
