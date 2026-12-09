// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The symbol dump the functionality tracker reads UZDoom's ZScript surface from, walked from the ported parser's tree.
#pragma once
#include <string>

namespace zs
{
	struct ZCC_TreeNode;
}

namespace zs_symbols
{
	// [rc4l] The columns of each dump line, in order.
	constexpr const char *Columns = "kind owner name file line flags scope version deprecated parent replaces parts hash";

	// [rc4l] One line per declaration in a parsed tree: classes, structs and mixins with what they hold, enums, constants, fields, functions, properties and flags.
	std::string Dump(const zs::ZCC_TreeNode *top);
}
