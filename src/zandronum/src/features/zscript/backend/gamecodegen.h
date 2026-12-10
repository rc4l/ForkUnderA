// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What a game adds to the script compiler, installed by the game: its own foreach loops and the virtual overrides it allows.
#pragma once

#include "name.h"

namespace zs {

class PType;
class FxExpression;
class FxForEachLoop;
class FxTwoArgForEachLoop;
class FxThreeArgForEachLoop;
class FxTypedForEachLoop;

// [rc4l] Every member may stay null, which adds nothing; a type-names string is what an error names as the loop's other choices.
struct FGameCodegenHooks
{
	bool (*AllowVirtual)(FName name, unsigned index, PType *arg, PType *varg);

	bool (*IsForEach)(FxForEachLoop *loop);
	FxExpression *(*ResolveForEach)(FxForEachLoop *loop);

	const char *TwoArgTypeNames;
	bool (*IsTwoArg)(FxTwoArgForEachLoop *loop);
	FxExpression *(*ResolveTwoArg)(FxTwoArgForEachLoop *loop);

	const char *ThreeArgTypeNames;
	bool (*IsThreeArg)(FxThreeArgForEachLoop *loop);
	FxExpression *(*ResolveThreeArg)(FxThreeArgForEachLoop *loop);

	const char *TypedTypeNames;
	bool (*IsTyped)(FxTypedForEachLoop *loop);
	FxExpression *(*ResolveTyped)(FxTypedForEachLoop *loop);
};

extern FGameCodegenHooks GameCodegenHooks;

bool ShouldAllowGameSpecificVirtual(FName name, unsigned index, PType *arg, PType *varg);

bool IsGameSpecificForEachLoop(FxForEachLoop *loop);
FxExpression *ResolveGameSpecificForEachLoop(FxForEachLoop *loop);

bool HasGameSpecificTwoArgForEachLoopTypeNames();
const char *GetGameSpecificTwoArgForEachLoopTypeNames();
bool IsGameSpecificTwoArgForEachLoop(FxTwoArgForEachLoop *loop);
FxExpression *ResolveGameSpecificTwoArgForEachLoop(FxTwoArgForEachLoop *loop);

bool HasGameSpecificThreeArgForEachLoopTypeNames();
const char *GetGameSpecificThreeArgForEachLoopTypeNames();
bool IsGameSpecificThreeArgForEachLoop(FxThreeArgForEachLoop *loop);
FxExpression *ResolveGameSpecificThreeArgForEachLoop(FxThreeArgForEachLoop *loop);

bool HasGameSpecificTypedForEachLoopTypeNames();
const char *GetGameSpecificTypedForEachLoopTypeNames();
bool IsGameSpecificTypedForEachLoop(FxTypedForEachLoop *loop);
FxExpression *ResolveGameSpecificTypedForEachLoop(FxTypedForEachLoop *loop);

} // namespace zs
