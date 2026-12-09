// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "dobject.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/interface/loadreport.h"
#include "headless.h"

namespace
{
	typedef std::vector<std::string> Lines;

	zs_harness::Files Mod(const std::string &text)
	{
		return { { "zscript.zs", "version \"4.15.1\"\n" + text } };
	}

	// [rc4l] The load's warnings as the log prints them.
	Lines Warnings()
	{
		Lines lines;
		for (const auto &w : zs::LoadWarnings())
		{
			lines.push_back(zs::ComputeWarningLine(zs::ModName(w.Container).GetChars(), w.Kind, w.Subject.GetChars(), w.Where.GetChars()));
		}
		return lines;
	}

	bool Has(const char *cls)
	{
		return PClass::FindClass(cls) != nullptr;
	}

	bool Printed(const std::string &output, const std::string &text)
	{
		return output.find(text) != std::string::npos;
	}

	const zs_harness::Files Hello = Mod("class LoadHello { static void Hello() { Console.Printf(\"hello from LoadHello\"); } }\n");

	// [rc4l] A lump source of one library lump, whose roots are what a test gives, and which records the lumps it is told were included.
	struct LibraryOnly : zs::LumpSource
	{
		std::string Text;
		std::vector<int> Roots;
		mutable std::vector<int> Includes;

		int FindFullName(const char *name) const override { return std::string(name) == "zscript.zs" ? 0 : -1; }
		int Container(int lump) const override { return 0; }
		int Length(int lump) const override { return int(Text.size()); }
		void Read(int lump, void *dest) const override { memcpy(dest, Text.data(), Text.size()); }
		FString FullName(int lump) const override { return "fua_core:zscript.zs"; }
		FString ContainerName(int container) const override { return "fua_core"; }
		std::vector<int> ScriptRoots() const override { return Roots; }
		void Included(int lump) const override { Includes.push_back(lump); }
	};

	// [rc4l] Loads from source in place of the harness's lumps, then puts those back and loads them again.
	bool LoadFrom(const zs::LumpSource &source)
	{
		const zs::LumpSource *saved = zs::GetLumpSource();
		GC::FullGC();
		zs::UnloadScripts();
		PClass::ClearRuntimeData();
		zs::SetLumpSource(&source);
		const bool loaded = zs::LoadScripts();
		zs::SetLumpSource(saved);
		return loaded;
	}
}

TEST(Load, ARestartFreesTheModsClassesAndTheNextLoadMakesThemAgain)
{
	ASSERT_TRUE(zs_harness::Reload({ { "hello.pk3", Hello } })) << zs_headless::TakeOutput();
	EXPECT_TRUE(zs::ScriptsLoaded());
	EXPECT_TRUE(Has("LoadHello"));
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
	EXPECT_FALSE(Has("LoadHello"));
	ASSERT_TRUE(zs_harness::Reload({ { "hello.pk3", Hello } })) << zs_headless::TakeOutput();
	zs_headless::TakeOutput();
	EXPECT_TRUE(zs_harness::CallStatic("LoadHello", "Hello"));
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "hello from LoadHello"));
	EXPECT_TRUE(Warnings().empty());
}

TEST(Load, ASyntaxErrorSkipsTheModWithAWarningAndTheNextModLoads)
{
	const bool loaded = zs_harness::Reload({ { "bad.pk3", Mod("class LoadBad { void F( }\n") }, { "hello.pk3", Hello } });
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(loaded) << output;
	EXPECT_FALSE(Has("LoadBad"));
	EXPECT_TRUE(Has("LoadHello"));
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: bad.pk3: skipped zscript.zs" })) << output;
	EXPECT_TRUE(Printed(output, "zscript: bad.pk3: 1 skipped lump; fua_zs_warnings lists them")) << output;
}

TEST(Load, ADeclarationErrorTakesBackTheClassesTheModMadeAndKeepsTheModBeforeIt)
{
	const bool loaded = zs_harness::Reload({ { "hello.pk3", Hello }, { "broken.pk3", Mod("class LoadHalf {}\nclass LoadBroken { NoSuchType x; }\n") } });
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(loaded) << output;
	EXPECT_TRUE(Has("LoadHello"));
	EXPECT_FALSE(Has("LoadHalf"));
	EXPECT_FALSE(Has("LoadBroken"));
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: broken.pk3: skipped zscript.zs" })) << output;
}

TEST(Load, ABodyThatDoesNotCompileBecomesAStubThatWarnsWhenCalled)
{
	const bool loaded = zs_harness::Reload({ { "body.pk3", Mod("class LoadBody\n{\n\tstatic void Broken() { int x = NoSuchName; }\n\tstatic void Fine() { Console.Printf(\"fine\"); }\n}\n") } });
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(loaded) << output;
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: body.pk3: body LoadBody.Broken (zscript.zs:4)" })) << output;
	EXPECT_TRUE(zs_harness::CallStatic("LoadBody", "Broken"));
	EXPECT_TRUE(zs_harness::CallStatic("LoadBody", "Broken"));
	const std::string calls = zs_headless::TakeOutput();
	EXPECT_TRUE(Printed(calls, "zscript: LoadBody.Broken failed to compile, so it does nothing")) << calls;
	EXPECT_EQ(calls.find("failed to compile"), calls.rfind("failed to compile")) << calls;
	EXPECT_TRUE(zs_harness::CallStatic("LoadBody", "Fine"));
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "fine"));
}

TEST(Load, ARefusedCallWarnsWhereTheModMakesItAndTheModStillLoads)
{
	const bool loaded = zs_harness::Reload({ { "sandbox.pk3", Mod("class LoadSandbox\n{\n\tstatic void Save()\n\t{\n\t\tCVar.SaveConfig();\n\t\tConsole.Printf(\"after\");\n\t}\n}\n") } });
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(loaded) << output;
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: sandbox.pk3: refused CVar.SaveConfig (zscript.zs:6)" })) << output;
	EXPECT_TRUE(zs_harness::CallStatic("LoadSandbox", "Save"));
	const std::string calls = zs_headless::TakeOutput();
	EXPECT_TRUE(Printed(calls, "zscript: CVar.SaveConfig is refused by NetsafeZScript, so it does nothing")) << calls;
	EXPECT_TRUE(Printed(calls, "after")) << calls;
}

TEST(Load, ALibraryThatDoesNotCompileOrIsMissingLoadsNoScript)
{
	LibraryOnly broken;
	broken.Text = "version \"4.15.1\"\nclass LoadBroken {\n";
	broken.Roots = { 0 };
	EXPECT_FALSE(LoadFrom(broken));
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "FUA's script library did not compile, so no mod's ZScript is loaded"));
	EXPECT_FALSE(zs::ScriptsLoaded());
	LibraryOnly missing;
	EXPECT_FALSE(LoadFrom(missing));
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "FUA's script library did not compile"));
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
	EXPECT_TRUE(zs::ScriptsLoaded());
}

TEST(Load, UnloadingWhatIsNotLoadedDoesNothing)
{
	ASSERT_TRUE(zs_harness::Reload({ { "hello.pk3", Hello } })) << zs_headless::TakeOutput();
	GC::FullGC();
	zs::UnloadScripts();
	EXPECT_FALSE(zs::ScriptsLoaded());
	zs::UnloadScripts();
	EXPECT_FALSE(zs::ScriptsLoaded());
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
}

TEST(Load, AnIncludeIsPassedToTheLumpSourceWhenThereIsOne)
{
	LibraryOnly source;
	const zs::LumpSource *saved = zs::GetLumpSource();
	zs::SetLumpSource(&source);
	zs::fileSystem.NoteInclude(3);
	zs::SetLumpSource(nullptr);
	zs::fileSystem.NoteInclude(4);
	zs::SetLumpSource(saved);
	EXPECT_EQ(source.Includes, std::vector<int>({ 3 }));
}

TEST(Load, FuaZsWarningsListsEachWarningOrSaysThereAreNone)
{
	ASSERT_TRUE(zs_harness::Reload({ { "hello.pk3", Hello } })) << zs_headless::TakeOutput();
	zs::PrintLoadWarnings();
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "zscript: no mod's script met anything FUA stubs, refuses or left out"));
	ASSERT_TRUE(zs_harness::Reload({ { "sandbox.pk3", Mod("class LoadList { static void Save() { CVar.SaveConfig(); } }\n") } })) << zs_headless::TakeOutput();
	zs::PrintLoadWarnings();
	EXPECT_TRUE(Printed(zs_headless::TakeOutput(), "zscript warning: sandbox.pk3: refused CVar.SaveConfig (zscript.zs:2)\n"));
}

TEST(Load, AGlobalFUAIgnoresAndAStandInParentWarn)
{
	const bool loaded = zs_harness::Reload({ { "shadow.pk3", Mod("class LoadShape : Shape2D\n{\n\tstatic uint Game() { return gameaction; }\n}\n") } });
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(loaded) << output;
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: shadow.pk3: standin LoadShape extends Shape2D (zscript.zs:2)", "zscript warning: shadow.pk3: shadow gameaction (zscript.zs:4)" })) << output;
}
