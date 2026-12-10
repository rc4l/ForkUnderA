// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/scripting/zscript/zcc_compile_doom.h, inside namespace zs, with the engine's actor info, properties, flags and states behind ActorCompileHooks.
/*
** zcc_compile_doom.h
**
**---------------------------------------------------------------------------
**
** Copyright 2016-2017 Christoph Oelckers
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

#include "features/zscript/frontend/zcc_compile.h"

namespace zs {

// [rc4l] One constant a Default block's property gave, for the engine's DECORATE property handlers.
struct FPropValue
{
	enum EKind { Int, Float, String } Kind;
	int IntVal;
	double FloatVal;
	FString StringVal;
};

// [rc4l] One state line as the compiler read it, for the engine's state builder.
struct FStateLineSpec
{
	const char *Sprite;
	int Tics;
	int TicRange;
	bool Bright, Fast, Slow, CanRaise, NoDelay;
	int Misc1, Misc2;
	VMFunction *Action;
	int UseFlags;
};

// [rc4l] What compiling a script actor asks the engine; with none (the headless tests) Default and States blocks are read and left out.
struct FActorCompileHooks
{
	// [rc4l] Adds the engine's own fields to a native class the lump declares, such as Actor's flag bits.
	void (*AddNativeFields)(PClass *cls);
	// [rc4l] Gives the class the engine's actor info and defaults copied from its parent, as DECORATE's CreateNewActor does.
	void (*InitActorClass)(PClass *cls);
	// [rc4l] 1 with its DECORATE parameter spec when the engine has the property for this class, 0 when it has none of that name, -1 with an error when the class may not use it.
	int (*FindNativeProperty)(PClass *cls, const char *name, const char **spec, FString &error);
	bool (*SetNativeProperty)(PClass *cls, const char *name, const TArray<FPropValue> &values, FString &error);
	// [rc4l] True when the engine knows the flag, with an error set when the class may not use it.
	bool (*SetFlag)(PClass *cls, const char *part1, const char *part2, bool set, FString &error);
	bool (*SetReplacement)(PClass *cls, FName replaced);

	void (*BeginStates)(PClass *cls);
	void (*AddStateLabel)(const char *label);
	int (*StateLabelIndex)(FName label);
	int (*StateCount)();
	bool (*AddStates)(const FStateLineSpec &spec, const char *frames, FString &error);
	bool (*SetGoto)(const char *label);
	bool (*SetStop)();
	bool (*SetWait)();
	bool (*SetLoop)();
	bool (*FinishStates)(PClass *cls, FString &error);
};

extern FActorCompileHooks ActorCompileHooks;

PFunction *CreateAnonymousFunction(PContainerType *containingclass, PType *returntype, int flags);

class ZCCDoomCompiler : public ZCCCompiler
{
public:
	ZCCDoomCompiler(ZCC_AST &tree, DObject *outer, PSymbolTable &symbols, PNamespace *outnamespace, int lumpnum, const VersionInfo & ver)
		: ZCCCompiler(tree, outer, symbols, outnamespace, lumpnum, ver)
		{}
	int Compile() override;
protected:
	void SetImplicitArgs(TArray<PType*>* args, TArray<uint32_t>* argflags, TArray<FName>* argnames, PContainerType* cls, uint32_t funcflags, int useflags) override;
private:
	void CompileAllProperties();
	bool CompileProperties(PClass *type, TArray<ZCC_Property *> &Properties, FName prefix);
	bool CompileFlagDefs(PClass *type, TArray<ZCC_FlagDef *> &Properties, FName prefix);
	void DispatchProperty(PClass *cls, const FString &propname, ZCC_PropertyStmt *property);
	void DispatchScriptProperty(PProperty *prop, ZCC_PropertyStmt *property, PClass *cls);
	void ProcessDefaultProperty(PClass *cls, ZCC_PropertyStmt *prop);
	void ProcessDefaultFlag(PClass *cls, ZCC_FlagStmt *flg);
	void InitDefaults() override final;
	void InitDefaultFunctionPointers();
	FxExpression *SetupActionFunction(PClass *cls, ZCC_TreeNode *af, int StateFlags);
	void CompileStates();
	int CheckActionKeyword(ZCC_FuncDeclarator *f, uint32_t &varflags, int useflags, ZCC_StructWork *c) override;
	void AdoptEngineClasses();
	void Adopt(PClass *cls);

	TArray<PClass *> Adopted;	// [rc4l] engine and DECORATE actor classes this compile gave a script type, parents first
};

} // namespace zs
