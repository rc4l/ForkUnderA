// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "dobject.h"

namespace
{
	// [rc4l] The class table is registered once per process, as the engine does at startup.
	struct ObjectCore : ::testing::Test
	{
		static void SetUpTestSuite()
		{
			static bool registered = false;
			if (!registered) PClass::StaticInit();
			registered = true;
		}
	};
}

TEST_F(ObjectCore, RegistersDObjectWithoutTheEngine)
{
	const PClass *cls = PClass::FindClass("Object");
	ASSERT_NE(cls, nullptr);
	EXPECT_EQ(cls, RUNTIME_CLASS(DObject));
	EXPECT_EQ(cls->ParentClass, nullptr);
	EXPECT_EQ(PClass::ActorHooks.Derived, nullptr);
}

TEST_F(ObjectCore, DerivedRuntimeClassMakesObjectsOfItsSize)
{
	PClass *base = RUNTIME_CLASS(DObject);
	PClass *derived = base->CreateDerivedClass(FName("ZsHeadlessThing"), base->Size + 16);
	ASSERT_NE(derived, nullptr);
	EXPECT_TRUE(derived->bRuntimeClass);
	EXPECT_TRUE(derived->IsDescendantOf(base));
	EXPECT_EQ(PClass::FindClass("ZsHeadlessThing"), derived);
	DObject *obj = derived->CreateNew();
	EXPECT_EQ(obj->GetClass(), derived);
	EXPECT_TRUE(obj->IsKindOf(base));
	obj->Destroy();
	GC::FullGC();
}

TEST_F(ObjectCore, FullCollectionFreesWhatNothingReaches)
{
	GC::FullGC();
	size_t before = 0;
	for (DObject *p = GC::Root; p != nullptr; p = p->ObjNext) before++;
	for (int i = 0; i < 10; i++) new DObject;
	GC::FullGC();
	size_t after = 0;
	for (DObject *p = GC::Root; p != nullptr; p = p->ObjNext) after++;
	EXPECT_EQ(after, before);
}
