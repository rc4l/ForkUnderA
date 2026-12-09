// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The compiler's game-specific calls, answered by whatever hooks the game installed.

#include "features/zscript/backend/gamecodegen.h"

namespace zs {

FGameCodegenHooks GameCodegenHooks = {};

bool ShouldAllowGameSpecificVirtual(FName name, unsigned index, PType *arg, PType *varg)
{
	return GameCodegenHooks.AllowVirtual != nullptr && GameCodegenHooks.AllowVirtual(name, index, arg, varg);
}

bool IsGameSpecificForEachLoop(FxForEachLoop *loop)
{
	return GameCodegenHooks.IsForEach != nullptr && GameCodegenHooks.IsForEach(loop);
}

FxExpression *ResolveGameSpecificForEachLoop(FxForEachLoop *loop)
{
	return GameCodegenHooks.ResolveForEach(loop);
}

bool HasGameSpecificTwoArgForEachLoopTypeNames()
{
	return GameCodegenHooks.TwoArgTypeNames != nullptr;
}

const char *GetGameSpecificTwoArgForEachLoopTypeNames()
{
	return GameCodegenHooks.TwoArgTypeNames;
}

bool IsGameSpecificTwoArgForEachLoop(FxTwoArgForEachLoop *loop)
{
	return GameCodegenHooks.IsTwoArg != nullptr && GameCodegenHooks.IsTwoArg(loop);
}

FxExpression *ResolveGameSpecificTwoArgForEachLoop(FxTwoArgForEachLoop *loop)
{
	return GameCodegenHooks.ResolveTwoArg(loop);
}

bool HasGameSpecificThreeArgForEachLoopTypeNames()
{
	return GameCodegenHooks.ThreeArgTypeNames != nullptr;
}

const char *GetGameSpecificThreeArgForEachLoopTypeNames()
{
	return GameCodegenHooks.ThreeArgTypeNames;
}

bool IsGameSpecificThreeArgForEachLoop(FxThreeArgForEachLoop *loop)
{
	return GameCodegenHooks.IsThreeArg != nullptr && GameCodegenHooks.IsThreeArg(loop);
}

FxExpression *ResolveGameSpecificThreeArgForEachLoop(FxThreeArgForEachLoop *loop)
{
	return GameCodegenHooks.ResolveThreeArg(loop);
}

bool HasGameSpecificTypedForEachLoopTypeNames()
{
	return GameCodegenHooks.TypedTypeNames != nullptr;
}

const char *GetGameSpecificTypedForEachLoopTypeNames()
{
	return GameCodegenHooks.TypedTypeNames;
}

bool IsGameSpecificTypedForEachLoop(FxTypedForEachLoop *loop)
{
	return GameCodegenHooks.IsTyped != nullptr && GameCodegenHooks.IsTyped(loop);
}

FxExpression *ResolveGameSpecificTypedForEachLoop(FxTypedForEachLoop *loop)
{
	return GameCodegenHooks.ResolveTyped(loop);
}

} // namespace zs
