// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/scripting/backend/codegen_doom.h, inside namespace zs, with the engine's state and line special tables behind ActorCodegenHooks.
/*
** codegen_doom.h
**
** Doom-specific code generation nodes.
**
**---------------------------------------------------------------------------
**
** Copyright 2008-2017 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#pragma once

#include "features/zscript/backend/codegen.h"

struct FState;
class FRandom;

namespace zs {

// [rc4l] What the game's codegen asks the engine, left null where there is no engine (the headless tests).
struct FActorCodegenHooks
{
	int (*FindLineSpecial)(const char *name, int *min, int *max);
	void (*StateNames)(const char *label, TArray<FName> &names);
	FState *(*FindState)(PClass *cls, int count, FName *names, bool exact);
	FState *(*OwnStates)(PClass *cls, int *count);
	FState *(*StateAt)(FState *states, int index);
	FRandom *CustomJump;
	// [rc4l] Set by the headless tests, which have no DECORATE classes: the library's references to them become null instead of errors.
	bool LenientLibraryClasses;
};

extern FActorCodegenHooks ActorCodegenHooks;

// [rc4l] State labels as scripts hold them: a pointer, a list of names, or one name, decoded by the engine at run time.
struct FStateLabelStorage
{
	TArray<uint8_t> Storage;

	int AddPointer(FState *ptr);
	int AddNames(TArray<FName> &names);
	// [rc4l] The state a label names in a class, as UZDoom decodes it, through the engine's FindState.
	FState *GetState(int pos, PClass *cls, bool exact = false);
	void Clear() { Storage.Clear(); }
};

extern FStateLabelStorage StateLabels;

bool isActor(PContainerType *type);
PClass *ValidateActor(PClass *cls);
void SetDoomCompileEnvironment();

//==========================================================================
//
//	FxActionSpecialCall
//
//==========================================================================

class FxActionSpecialCall : public FxExpression
{
	int Special;
	FxExpression *Self;
	FArgumentList ArgList;

public:

	FxActionSpecialCall(FxExpression *self, int special, FArgumentList &args, const FScriptPosition &pos);
	~FxActionSpecialCall();
	FxExpression *Resolve(FCompileContext&);
	ExpEmit Emit(VMFunctionBuilder *build);
};

//==========================================================================
//
//	FxClassDefaults
//
//==========================================================================

class FxClassDefaults : public FxExpression
{
	FxExpression *obj;

public:
	FxClassDefaults(FxExpression *, const FScriptPosition &);
	~FxClassDefaults();
	FxExpression *Resolve(FCompileContext&);
	ExpEmit Emit(VMFunctionBuilder *build);
};

//==========================================================================
//
//	FxGetDefaultByType
//
//==========================================================================

class FxGetDefaultByType : public FxExpression
{
	FxExpression *Self;

public:

	FxGetDefaultByType(FxExpression *self);
	~FxGetDefaultByType();
	FxExpression *Resolve(FCompileContext&);
	ExpEmit Emit(VMFunctionBuilder *build);
};

//==========================================================================
//
// Only used to resolve the old jump by index feature of DECORATE
//
//==========================================================================

class FxStateByIndex : public FxExpression
{
	unsigned index;

public:

	FxStateByIndex(int i, const FScriptPosition &pos) : FxExpression(EFX_StateByIndex, pos)
	{
		index = i;
	}
	FxExpression *Resolve(FCompileContext&);
};

//==========================================================================
//
// Same as above except for expressions which means it will have to be
// evaluated at runtime
//
//==========================================================================

class FxRuntimeStateIndex : public FxExpression
{
	FxExpression *Index;
	int symlabel;

public:
	FxRuntimeStateIndex(FxExpression *index);
	~FxRuntimeStateIndex();
	FxExpression *Resolve(FCompileContext&);
	ExpEmit Emit(VMFunctionBuilder *build);
};

//==========================================================================
//
//
//
//==========================================================================

class FxMultiNameState : public FxExpression
{
	PClass *scope;
	TArray<FName> names;
public:

	FxMultiNameState(const char *statestring, const FScriptPosition &pos, PClass *checkclass = nullptr);
	FxExpression *Resolve(FCompileContext&);
};

//==========================================================================
//
//
//
//==========================================================================

class FxFStateOffset : public FxExpression
{
	FxExpression* State;
	FxExpression* Offset;

public:

	FxFStateOffset(FxExpression* state, FxExpression* offset, const FScriptPosition& pos);
	~FxFStateOffset();
	FxExpression* Resolve(FCompileContext&);
	ExpEmit Emit(VMFunctionBuilder* build);
};

} // namespace zs
