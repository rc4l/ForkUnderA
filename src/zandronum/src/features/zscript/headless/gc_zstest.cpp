// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "dobject.h"
#include "features/zscript/core/types.h"
#include "features/zscript/headless/harness.h"
#include "headless.h"

namespace
{
	// [rc4l] Whether every override a container type holds is out of the collector's reach.
	template<class T> void ExpectOverridesReleased(T *type, std::initializer_list<const char *> names)
	{
		for (const char *name : names)
		{
			zs::PFunction **fn = type->FnOverrides.CheckKey(FName(name));
			ASSERT_NE(fn, nullptr) << name;
			EXPECT_NE((*fn)->ObjectFlags & OF_Released, 0u) << name;
		}
	}
}

// [rc4l] The dynamic array and map overrides were collectable, so a collection before a later compile freed them and the next Push called whatever reused the memory.
TEST(ScriptGC, ContainerOverridesOutliveAFullCollection)
{
	ASSERT_TRUE(zs_harness::Start());
	GC::FullGC();
	ExpectOverridesReleased(zs::NewDynArray(zs::TypeString), { "Find", "Push", "Insert" });
	ExpectOverridesReleased(zs::NewDynArray(zs::TypeSInt32), { "Find", "Push", "Insert" });
	ExpectOverridesReleased(zs::NewMap(zs::TypeString, zs::TypeSInt32), { "Get", "GetIfExists", "CheckKey", "CheckValue", "Insert", "InsertNew" });

	zs_headless::TakeOutput();
	const int errors = zs_harness::Compile({ { "zscript.zs",
		"version \"4.15.1\"\n"
		"struct GcPoint { int x; void Set(int a, int b) { x = a + b; } }\n"
		"class GcAfter\n{\n\tstatic void Run()\n\t{\n"
		"\t\tGcPoint p; p.Set(1, 2);\n"
		"\t\tArray<String> s; s.Push(\"a\");\n"
		"\t\tArray<int> i; i.Push(3); i.Insert(0, 1);\n"
		"\t\tMap<String, int> m; m.Insert(\"k\", 5);\n"
		"\t\tConsole.Printf(\"gc %d %d %d %d\", s.Size(), i.Find(3), p.x, m.Get(\"k\"));\n"
		"\t}\n}\n" } }, { "zscript.zs" });
	ASSERT_EQ(errors, 0) << zs_headless::TakeOutput();
	ASSERT_TRUE(zs_harness::CallStatic("GcAfter", "Run")) << zs_headless::TakeOutput();
	EXPECT_NE(zs_headless::TakeOutput().find("gc 1 1 3 5"), std::string::npos);
}
