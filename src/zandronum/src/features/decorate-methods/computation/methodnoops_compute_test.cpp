// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methodnoops_compute.h"
#include "features/decorate-methods/computation/methodsig_compute.h"

#include <cstddef>
#include <set>
#include <string>

#include <gtest/gtest.h>

using namespace zx::decoratemethods;

TEST(NoOpMethods, EveryDeclarationIsOneDecorateMayCall)
{
	size_t count = 0;
	const char *const *decls = ComputeNoOpMethodDeclarations(&count);
	for (size_t i = 0; i < count; i++)
	{
		const MethodSignature s = ComputeMethodSignature(decls[i]);
		EXPECT_TRUE(s.ok) << decls[i] << ": " << s.error;
		EXPECT_TRUE(ComputeCallableFromDecorate(s)) << decls[i];
		EXPECT_LE(s.params.size(), size_t(kMaxMethodArgs)) << decls[i];
	}
}

TEST(NoOpMethods, EachNameOnce)
{
	size_t count = 0;
	const char *const *decls = ComputeNoOpMethodDeclarations(&count);
	std::set<std::string> names;
	for (size_t i = 0; i < count; i++)
		EXPECT_TRUE(names.insert(ComputeMethodSignature(decls[i]).name).second) << decls[i];
	// [Doruk-Aksoy] The plan's 67 functions of PRs 4-7 and its 44 that stay calls doing nothing.
	EXPECT_EQ(111u, count);
	EXPECT_EQ(count, names.size());
}

TEST(NoOpMethods, SpawnTakesOnlyItsClass)
{
	size_t count = 0;
	const char *const *decls = ComputeNoOpMethodDeclarations(&count);
	bool found = false;
	for (size_t i = 0; i < count; i++)
	{
		const MethodSignature s = ComputeMethodSignature(decls[i]);
		if (s.name != "Spawn")
			continue;
		found = true;
		EXPECT_EQ(kKindObject, s.result);
		// [Doruk-Aksoy] A call stops passing arguments at Spawn's vector, as UZDoom's parser does.
		EXPECT_EQ(1u, ComputeMethodMaxArgs(s));
	}
	EXPECT_TRUE(found);
}
