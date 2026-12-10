// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A load that leaves its functions for later builds them once the engine has made its DECORATE classes, which the functions may name.

#include <gtest/gtest.h>
#include <string>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/loader.h"
#include "dobject.h"
#include "headless.h"

namespace
{
	const zs_harness::Files Mod = { { "zscript.zs",
		"version \"4.15.1\"\n"
		"class LateBase : Thinker\n{\n"
		"\tstatic void Check() { Class<Thinker> c = \"LateDecorate\"; Console.Printf(\"%d\", c != null); }\n}\n" } };
}

TEST(DeferredBuild, FunctionsBuiltAfterTheLoadNameClassesMadeBetween)
{
	ASSERT_TRUE(zs_harness::Reload({ { "latemod", Mod } }, false)) << zs_headless::TakeOutput();
	EXPECT_FALSE(zs::ScriptsLoaded());
	PClass *base = PClass::FindClass("LateBase");
	ASSERT_NE(base, nullptr);
	PClass *late = base->CreateDerivedClass("LateDecorate", base->Size);
	late->DeriveScriptClass(0);
	zs::BuildLoadedScripts();
	EXPECT_TRUE(zs::ScriptsLoaded());
	zs::BuildLoadedScripts();
	zs_headless::TakeOutput();
	ASSERT_TRUE(zs_harness::CallStatic("LateBase", "Check")) << zs_headless::TakeOutput();
	EXPECT_EQ(zs_headless::TakeOutput(), "1\n");
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
}

TEST(DeferredBuild, ALoadNeverBuiltStillUnloads)
{
	ASSERT_TRUE(zs_harness::Reload({ { "latemod", Mod } }, false)) << zs_headless::TakeOutput();
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
	EXPECT_TRUE(zs::ScriptsLoaded());
	EXPECT_EQ(PClass::FindClass("LateBase"), nullptr);
}
