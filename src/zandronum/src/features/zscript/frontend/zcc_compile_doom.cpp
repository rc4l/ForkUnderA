// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/scripting/zscript/zcc_compile_doom.cpp, inside namespace zs, with FUA's actor info, DECORATE properties, flags and states reached through ActorCompileHooks.
/*
** zcc_compile_doom.cpp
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

#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/frontend/zcc_parser.h"
#include "zcc-parse.h"
#include "features/zscript/frontend/zcc_compile_doom.h"
#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/backend/vmbuilder.h"
#include "features/zscript/compat/printf.h"
#include "features/zscript/core/symbols.h"
#include "features/zscript/interface/standins.h"

namespace zs {

FActorCompileHooks ActorCompileHooks = {};

int GetIntConst(FxExpression* ex, FCompileContext& ctx);
double GetFloatConst(FxExpression* ex, FCompileContext& ctx);
PFunction * FindFunctionPointer(PClass * cls, int fn_name);
PFunction *NativeFunctionPointerCast(PFunction *from, const PFunctionPointer *to);

// [rc4l] A script actor class is one this compile made, a class FUA's engine or DECORATE made keeping its own defaults and states.
static bool IsScriptActor(ZCC_ClassWork *c)
{
	return isActor(c->Type()) && !(c->cls->Flags & ZCC_Native);
}

// [rc4l] UZDoom sets DefaultStateUsage in Weapon's and CustomInventory's Default blocks, which FUA's engine classes do not read.
static int DefaultStateUsage(PClass *cls)
{
	if (cls->IsDescendantOf(NAME_Weapon)) return SUF_ACTOR | SUF_OVERLAY | SUF_WEAPON;
	if (cls->IsDescendantOf(NAME_CustomInventory)) return SUF_ACTOR | SUF_ITEM;
	return SUF_ACTOR | SUF_OVERLAY;
}

//==========================================================================
//
// SetImplicitArgs
//
// Adds the parameters implied by the function flags.
//
//==========================================================================

static void DoomImplicitArgs(TArray<PType *> *args, TArray<uint32_t> *argflags, TArray<FName> *argnames, PContainerType *cls, uint32_t funcflags, int useflags)
{
	// Must be called before adding any other arguments.
	assert(args == nullptr || args->Size() == 0);
	assert(argflags == nullptr || argflags->Size() == 0);

	if (funcflags & VARF_Method)
	{
		// implied self pointer
		if (args != nullptr)		args->Push(NewPointer(cls, !!(funcflags & VARF_ReadOnly)));
		if (argflags != nullptr)	argflags->Push(VARF_Implicit | VARF_ReadOnly);
		if (argnames != nullptr)	argnames->Push(NAME_self);
	}
	if (funcflags & VARF_Action)
	{
		assert(!(funcflags & VARF_ReadOnly));
		// implied caller and callingstate pointers
		if (args != nullptr)
		{
			// Special treatment for weapons and CustomInventory flagged functions: 'self' is not the defining class but the actual user of the item, so this pointer must be of type 'Actor'
			if (useflags & (SUF_WEAPON|SUF_ITEM))
			{
				args->Insert(0, NewPointer(PClass::FindClass(NAME_Actor)));	// this must go in before the real pointer to the containing class.
			}
			else
			{
				args->Push(NewPointer(cls));
			}
			args->Push(NewPointer(NewStruct("FStateParamInfo", nullptr)));
		}
		if (argflags != nullptr)
		{
			argflags->Push(VARF_Implicit | VARF_ReadOnly);
			argflags->Push(VARF_Implicit | VARF_ReadOnly);
		}
		if (argnames != nullptr)
		{
			argnames->Push(NAME_invoker);
			argnames->Push(NAME_stateinfo);
		}
	}
}

void ZCCDoomCompiler::SetImplicitArgs(TArray<PType *> *args, TArray<uint32_t> *argflags, TArray<FName> *argnames, PContainerType *cls, uint32_t funcflags, int useflags)
{
	DoomImplicitArgs(args, argflags, argnames, cls, funcflags, useflags);
}

//==========================================================================
//
// CreateAnonymousFunction
//
// Creates a function symbol for an anonymous function
// This contains actual info about the implied variables which is needed
// during code generation.
//
//==========================================================================

PFunction *CreateAnonymousFunction(PContainerType *containingclass, PType *returntype, int flags)
{
	TArray<PType *> rets;
	TArray<PType *> args;
	TArray<uint32_t> argflags;
	TArray<FName> argnames;

	// Functions that only get flagged for actors do not need the additional two context parameters.
	int fflags = (flags& (SUF_OVERLAY | SUF_WEAPON | SUF_ITEM)) ? VARF_Action | VARF_Method : VARF_Method;

	// [ZZ] give anonymous functions the scope of their class
	//      (just give them VARF_Play, whatever)
	fflags |= VARF_Play;

	if (returntype) rets.Push(returntype);
	DoomImplicitArgs(&args, &argflags, &argnames, containingclass, fflags, flags);

	PFunction *sym = Create<PFunction>(containingclass, NAME_None);	// anonymous functions do not have names.
	sym->AddVariant(NewPrototype(rets, args), argflags, argnames, nullptr, fflags, flags);
	return sym;
}

//==========================================================================
//
// ZCCCompiler :: Compile
//
// Compile everything defined at this level.
//
//==========================================================================

int ZCCDoomCompiler::Compile()
{
	CreateClassTypes();
	if (ActorCompileHooks.AddNativeFields != nullptr)
	{
		for (auto c : Classes) if (c->cls->Flags & ZCC_Native) ActorCompileHooks.AddNativeFields(c->ClassType());
	}
	AdoptEngineClasses();
	CreateStructTypes();
	CompileAllConstants();
	CompileAllFields();
	CompileAllProperties();
	InitDefaults();
	// [rc4l] The adopted classes get their parents' meta block, as UZDoom gives every actor class one.
	for (auto cls : Adopted)
	{
		cls->MetaSize = cls->ParentClass->MetaSize;
		cls->InheritScriptMeta();
		cls->InitializeDefaults();
	}
	InitFunctions();
	// [rc4l] The adopted classes take the virtual tables their parents now have, as UZDoom's DECORATE classes, made after its scripts, take them.
	for (auto cls : Adopted) cls->Virtuals = cls->ParentClass->Virtuals;
	CompileStates();
	InitDefaultFunctionPointers();
	return FScriptPosition::ErrorCounter;
}

//==========================================================================
//
// [rc4l] FUA's C++ and DECORATE actor classes, which the library does not declare, get a script type so scripts can name them, as UZDoom's DECORATE gives its classes one.
//
//==========================================================================

void ZCCDoomCompiler::Adopt(PClass *cls)
{
	if (cls->VMType != nullptr) return;
	if (cls->ParentClass->VMType == nullptr) Adopt(cls->ParentClass);
	NewClassType(cls, AST.FileNo);
	// [rc4l] A type symbol too, as UZDoom's script-declared actors have, so explicit class names and comparisons with strings find it.
	Namespaces.GlobalNamespace->Symbols.AddSymbol(Create<PSymbolType>(cls->TypeName, cls->VMType));
	Adopted.Push(cls);
}

void ZCCDoomCompiler::AdoptEngineClasses()
{
	auto actor = PClass::FindClass(NAME_Actor);
	if (actor == nullptr || actor->VMType == nullptr) return;
	// [rc4l] FUA's C++ menus too, so a script holding one of them calls Menu's virtuals on it.
	auto menu = PClass::FindClass("Menu");
	if (menu != nullptr && menu->VMType == nullptr) menu = nullptr;
	for (unsigned i = 0; i < PClass::m_Types.Size(); i++)
	{
		auto cls = PClass::m_Types[i];
		if (cls->VMType != nullptr || cls->Size == TentativeClass) continue;
		if (cls->ActorInfo != nullptr && cls->IsDescendantOf(actor)) Adopt(cls);
		else if (menu != nullptr && !cls->bRuntimeClass && cls->IsDescendantOf(menu)) Adopt(cls);
	}
}


//==========================================================================
//
// ZCCCompiler :: CompileAllProperties
//
// builds the property lists of all actor classes
//
//==========================================================================

void ZCCDoomCompiler::CompileAllProperties()
{
	for (auto c : Classes)
	{
		if (c->Properties.Size() > 0)
			CompileProperties(c->ClassType(), c->Properties, c->Type()->TypeName);

		if (c->FlagDefs.Size() > 0)
			CompileFlagDefs(c->ClassType(), c->FlagDefs, c->Type()->TypeName);

	}
}

//==========================================================================
//
// ZCCCompiler :: CompileProperties
//
// builds the internal structure of a single class or struct
//
//==========================================================================

bool ZCCDoomCompiler::CompileProperties(PClass *type, TArray<ZCC_Property *> &Properties, FName prefix)
{
	if (!type->IsDescendantOf(NAME_Actor))
	{
		Error(Properties[0], "Properties can only be defined for actors");
		return false;
	}
	for(auto p : Properties)
	{
		TArray<PField *> fields;
		ZCC_Identifier *id = (ZCC_Identifier *)p->Body;

		if (FName(p->NodeName) == FName("prefix") && fileSystem.GetFileContainer(Lump) == 0)
		{
			// only for internal definitions: Allow setting a prefix. This is only for compatiblity with the old DECORATE property parser, but not for general use.
			prefix = id->Id;
		}
		else
		{
			do
			{
				auto f = dyn_cast<PField>(type->FindSymbol(id->Id, true));
				if (f == nullptr)
				{
					Error(id, "Variable %s not found in %s", FName(id->Id).GetChars(), type->TypeName.GetChars());
				}
				fields.Push(f);
				id = (ZCC_Identifier*)id->SiblingNext;
			} while (id != p->Body);

			FString qualifiedname;
			// Store the full qualified name and prepend some 'garbage' to the name so that no conflicts with other symbol types can happen.
			// All these will be removed from the symbol table after the compiler finishes to free up the allocated space.
			FName name = FName(p->NodeName);
			if (prefix == NAME_None) qualifiedname.Format("@property@%s", name.GetChars());
			else qualifiedname.Format("@property@%s.%s", prefix.GetChars(), name.GetChars());

			fields.ShrinkToFit();
			if (!type->VMType->Symbols.AddSymbol(Create<PProperty>(qualifiedname, fields)))
			{
				Error(id, "Unable to add property %s to class %s", FName(p->NodeName).GetChars(), type->TypeName.GetChars());
			}
		}
	}
	return true;
}

//==========================================================================
//
// ZCCCompiler :: CompileProperties
//
// builds the internal structure of a single class or struct
//
//==========================================================================

bool ZCCDoomCompiler::CompileFlagDefs(PClass *type, TArray<ZCC_FlagDef *> &Properties, FName prefix)
{
	//[RL0] allow property-less flagdefs for non-actors
	bool isActor = type->IsDescendantOf(NAME_Actor);
	for (auto p : Properties)
	{
		PField *field;
		FName referenced = FName(p->RefName);

		if (isActor && FName(p->NodeName) == FName("prefix") && fileSystem.GetFileContainer(Lump) == 0)
		{
			// only for internal definitions: Allow setting a prefix. This is only for compatiblity with the old DECORATE property parser, but not for general use.
			prefix = referenced;
		}
		else
		{
			if (referenced != NAME_None)
			{
				field = dyn_cast<PField>(type->FindSymbol(referenced, true));
				if (field == nullptr)
				{
					Error(p, "Variable %s not found in %s", referenced.GetChars(), type->TypeName.GetChars());
				}
				else if (!field->Type->isInt() || field->Type->Size != 4)
				{
					Error(p, "Variable %s in %s must have a size of 4 bytes for use as flag storage", referenced.GetChars(), type->TypeName.GetChars());
				}
			}
			else field = nullptr;

			FName name = FName(p->NodeName);

			if(isActor)
			{
				FString qualifiedname;
				// Store the full qualified name and prepend some 'garbage' to the name so that no conflicts with other symbol types can happen.
				// All these will be removed from the symbol table after the compiler finishes to free up the allocated space.

				for (int i = 0; i < 2; i++)
				{
					if (i == 0) qualifiedname.Format("@flagdef@%s", name.GetChars());
					else
					{
						if (prefix == NAME_None) continue;
						qualifiedname.Format("@flagdef@%s.%s", prefix.GetChars(), name.GetChars());
					}

					if (!type->VMType->Symbols.AddSymbol(Create<PPropFlag>(qualifiedname, field, p->BitValue, i == 0 && prefix != NAME_None)))
					{
						Error(p, "Unable to add flag definition %s to class %s", FName(p->NodeName).GetChars(), type->TypeName.GetChars());
					}
				}
			}

			if (field != nullptr)
				type->VMType->AddNativeField(FStringf("b%s", name.GetChars()), TypeSInt32, field->Offset, 0, 1 << p->BitValue);
		}
	}
	return true;
}

//==========================================================================
//
// Parses an actor property's parameters and calls the handler
//
// [rc4l] The parameters are read by FUA's DECORATE spec string, and the engine's handler gets them as DECORATE's parser gives them.
//
//==========================================================================

void ZCCDoomCompiler::DispatchProperty(PClass *cls, const FString &propname, ZCC_PropertyStmt *property)
{
	FString error;
	const char *spec = nullptr;
	const int found = ActorCompileHooks.FindNativeProperty(cls, propname.GetChars(), &spec, error);
	if (found < 0)
	{
		Error(property, "%s", error.GetChars());
		return;
	}
	TArray<FPropValue> values;
	if (spec[0] != '0')
	{
		if (property->Values == nullptr)
		{
			Error(property, "%s: arguments missing", propname.GetChars());
			return;
		}
		const char * p = spec;
		auto exp = property->Values;

		FCompileContext ctx(OutNamespace, cls->VMType, false, mVersion);
		while (true)
		{
			FxExpression *ex = ConvertNode(exp);
			ex = ex->Resolve(ctx);
			if (ex == nullptr)
			{
				return;
			}
			else if (!ex->isConstant())
			{
				// If we get TypeError, there has already been a message from deeper down so do not print another one.
				if (exp->Type != TypeError) Error(exp, "%s: non-constant parameter", propname.GetChars());
				return;
			}
			auto push = [&](FPropValue::EKind kind, int i, double d, const char *s) { values.Push({ kind, i, d, s != nullptr ? FString(s) : FString() }); };
			switch ((*p) & 223)
			{
			case 'X':	// Expression in parentheses or number. We only support the constant here. The function will have to be handled by a separate property to get past the parser.
			case 'I':
			case 'M':	// special case for morph styles in DECORATE . This expression-aware parser will not need this.
			case 'N':	// special case for thing activations in DECORATE. This expression-aware parser will not need this.
				push(FPropValue::Int, GetIntConst(ex, ctx), 0, nullptr);
				break;

			case 'F':
				push(FPropValue::Float, 0, GetFloatConst(ex, ctx), nullptr);
				break;

			case 'Z':	// an optional string. Does not allow any numeric value.
				if (ex->ValueType != TypeString)
				{
					// apply this expression to the next argument on the list.
					p++;
					continue;
				}
				push(FPropValue::String, 0, 0, GetStringConst(ex, ctx));
				break;

			case 'C':	// this parser accepts colors only in string form.
				push(FPropValue::Int, 1, 0, nullptr);
				push(FPropValue::String, 0, 0, GetStringConst(ex, ctx));
				break;

			case 'S':
			case 'T': // a filtered string (ZScript only parses filtered strings so there's nothing to do here.)
				push(FPropValue::String, 0, 0, GetStringConst(ex, ctx));
				break;

			case 'L':	// Either a number or a list of strings
				if (ex->ValueType != TypeString)
				{
					push(FPropValue::Int, 0, 0, nullptr);
					push(FPropValue::Int, GetIntConst(ex, ctx), 0, nullptr);
				}
				else
				{
					push(FPropValue::Int, 1, 0, nullptr);

					do
					{
						const char *s = GetStringConst(ex, ctx);
						if (s != nullptr) push(FPropValue::String, 0, 0, s);
						exp = static_cast<ZCC_Expression *>(exp->SiblingNext);
						if (exp != property->Values)
						{
							ex = ConvertNode(exp);
							ex = ex->Resolve(ctx);
							if (ex == nullptr) return;
						}
					} while (exp != property->Values);
					goto endofparm;
				}
				break;

			default:
				assert(false);
				break;

			}
			exp = static_cast<ZCC_Expression *>(exp->SiblingNext);
		endofparm:
			p++;
			// Skip the DECORATE 'no comma' marker
			if (*p == '_') p++;

			if (*p == 0)
			{
				if (exp != property->Values)
				{
					Error(property, "Too many values for '%s'", propname.GetChars());
					return;
				}
				break;
			}
			else if (exp == property->Values)
			{
				if (*p < 'a')
				{
					Error(property, "Insufficient parameters for %s", propname.GetChars());
					return;
				}
				break;
			}
		}
	}
	// call the handler
	if (!ActorCompileHooks.SetNativeProperty(cls, propname.GetChars(), values, error))
	{
		Error(property, "%s", error.GetChars());
	}
}


//==========================================================================
//
// Parses an actor property's parameters and calls the handler
//
//==========================================================================

struct FunctionPointerProperties
{
	ZCC_PropertyStmt *prop;
	PClass * cls;
	FName name;
	const PFunctionPointer * type;
	PFunction ** addr;
};

static TArray<FunctionPointerProperties> DefaultFunctionPointers;

void ZCCDoomCompiler::InitDefaultFunctionPointers()
{
	for(auto &d : DefaultFunctionPointers)
	{
		PFunction * fn = FindFunctionPointer(d.cls, d.name.GetIndex());
		if(!fn)
		{
			Error(d.prop, "Could not find function '%s' in class '%s'",d.name.GetChars(), d.cls->TypeName.GetChars());
		}
		else
		{
			PFunction * casted = NativeFunctionPointerCast(fn,d.type);
			if(!casted)
			{
				FString fn_proto_name = PFunctionPointer::GenerateNameForError(fn);
				Error(d.prop, "Function has incompatible types, cannot convert from '%s' to '%s'",fn_proto_name.GetChars(), d.type->DescriptiveName());
			}
			else
			{
				(*d.addr) = casted;
			}
		}
	}
	DefaultFunctionPointers.Clear();
}

void ZCCDoomCompiler::DispatchScriptProperty(PProperty *prop, ZCC_PropertyStmt *property, PClass *cls)
{
	ZCC_ExprConstant one;
	unsigned parmcount = 1;
	ZCC_TreeNode *x = property->Values;
	if (x == nullptr)
	{
		parmcount = 0;
	}
	else
	{
		while (x->SiblingNext != property->Values)
		{
			x = x->SiblingNext;
			parmcount++;
		}
	}
	if (parmcount == 0 && prop->Variables.Size() == 1 && prop->Variables[0]->Type == TypeBool)
	{
		// allow boolean properties to have the parameter omitted
		memset(&one, 0, sizeof(one));
		one.SourceName = property->SourceName;	// This may not be null!
		one.Operation = PEX_ConstValue;
		one.NodeType = AST_ExprConstant;
		one.Type = TypeBool;
		one.IntVal = 1;
		property->Values = &one;
	}
	else if (parmcount != prop->Variables.Size())
	{
		Error(x == nullptr? property : x, "Argument count mismatch: Got %u, expected %u", parmcount, prop->Variables.Size());
		return;
	}

	auto exp = property->Values;
	FCompileContext ctx(OutNamespace, cls->VMType, false, mVersion);
	for (auto f : prop->Variables)
	{
		void *addr;
		if (f == nullptr)
		{
			// This variable was missing. The error had been reported for the property itself already.
			return;
		}

		if (f->Flags & VARF_Meta)
		{
			addr = ((char*)cls->ScriptMeta) + f->Offset;
		}
		else
		{
			addr = ((char*)cls->Defaults) + f->Offset;
		}

		FxExpression *ex = ConvertNode(exp);
		ex = ex->Resolve(ctx);
		if (ex == nullptr)
		{
			return;
		}
		else if (!ex->isConstant())
		{
			if (ex->ExprType == EFX_VectorValue && ex->ValueType == f->Type)
			{
				auto v = static_cast<FxVectorValue *>(ex);
				const int dim = f->Type == TypeVector2 || f->Type == TypeFVector2 ? 2 : f->Type == TypeVector3 || f->Type == TypeFVector3 ? 3 : f->Type == TypeVector4 || f->Type == TypeFVector4 ? 4 : 0;
				if (dim == 0)
				{
					Error(exp, "%s: invalid vector parameter", prop->SymbolName.GetChars());
					return;
				}
				if (!v->isConstVector(dim))
				{
					Error(exp, "%s: non-constant %s parameter", prop->SymbolName.GetChars(), f->Type->DescriptiveName());
					return;
				}
				// [rc4l] Each component stored through its own float type, as UZDoom's six cases do.
				PType *component = f->Type == TypeFVector2 || f->Type == TypeFVector3 || f->Type == TypeFVector4 ? (PType *)TypeFloat32 : (PType *)TypeFloat64;
				for (int i = 0; i < dim; i++)
				{
					static_cast<PFloat *>(component)->SetValue((char *)addr + i * component->Size, static_cast<FxConstant *>(v->xyzw[i])->GetValue().GetFloat());
				}
				goto vector_ok;
			}
			else
			{
				if (exp->Type != TypeError) Error(exp, "%s: non-constant parameter", prop->SymbolName.GetChars());
				return;
			}
			// If we get TypeError, there has already been a message from deeper down so do not print another one.
		}

		if (f->Type == TypeBool)
		{
			static_cast<PBool*>(f->Type)->SetValue(addr, !!GetIntConst(ex, ctx));
		}
		else if (f->Type == TypeName)
		{
			*(FName*)addr = GetStringConst(ex, ctx);
		}
		else if (f->Type == TypeSound)
		{
			*(FSoundID*)addr = S_FindSound(GetStringConst(ex, ctx));
		}
		else if (f->Type == TypeColor && ex->ValueType == TypeString)	// colors can also be specified as ints.
		{
			*(uint32_t*)addr = (uint32_t)V_GetColor(GetStringConst(ex, ctx), &ex->ScriptPosition);
		}
		else if (f->Type->isIntCompatible())
		{
			static_cast<PInt*>(f->Type)->SetValue(addr, GetIntConst(ex, ctx));
		}
		else if (f->Type->isFloat())
		{
			static_cast<PFloat*>(f->Type)->SetValue(addr, GetFloatConst(ex, ctx));
		}
		else if (f->Type == TypeString)
		{
			*(FString*)addr = GetStringConst(ex, ctx);
		}
		else if (f->Type->isClassPointer())
		{
			auto clsname = GetStringConst(ex, ctx);
			if (*clsname == 0 || !stricmp(clsname, "none"))
			{
				*(PClass**)addr = nullptr;
			}
			else
			{
				auto pcls = PClass::FindClass(clsname);
				auto cp = static_cast<PClassPointer*>(f->Type);
				if (pcls == nullptr)
				{
					pcls = cp->ClassRestriction->FindClassTentative(clsname);
				}
				else if (!pcls->IsDescendantOf(cp->ClassRestriction))
				{
					Error(property, "class %s is not compatible with property type %s", clsname, cp->ClassRestriction->TypeName.GetChars());
				}
				*(PClass**)addr = pcls;
			}
		}
		else if (f->Type->isFunctionPointer())
		{
			const char * fn_str = GetStringConst(ex, ctx);
			if (*fn_str == 0 || !stricmp(fn_str, "none"))
			{
				*(PFunction**)addr = nullptr;
			}
			else
			{
				TArray<FString> fn_info(FString(fn_str).Split("::", FString::TOK_SKIPEMPTY));
				if(fn_info.Size() != 2)
				{
					Error(property, "Malformed function pointer property \"%s\", must be \"Class::Function\"",fn_str);
				}
				PClass * fcls = fn_info.Size() == 2 ? PClass::FindClass(fn_info[0]) : nullptr;
				if(!fcls)
				{
					if (fn_info.Size() == 2) Error(property, "Could not find class '%s'",fn_info[0].GetChars());
					*(PFunction**)addr = nullptr;
				}
				else
				{
					FName fn_name(fn_info[1].GetChars(), true);
					if(fn_name.GetIndex() == 0)
					{
						Error(property, "Could not find function '%s' in class '%s'",fn_info[1].GetChars(),fn_info[0].GetChars());
						*(PFunction**)addr = nullptr;
					}
					else
					{
						DefaultFunctionPointers.Push({property, fcls, fn_name, static_cast<const PFunctionPointer *>(f->Type), (PFunction**)addr});
						*(PFunction**)addr = nullptr;
					}

				}
			}

		}
		else
		{
			Error(property, "unhandled property type %s", f->Type->DescriptiveName());
		}
vector_ok:
		exp->ToErrorNode();	// invalidate after processing.
		exp = static_cast<ZCC_Expression *>(exp->SiblingNext);
	}
}

//==========================================================================
//
// Parses an actor property
//
//==========================================================================

void ZCCDoomCompiler::ProcessDefaultProperty(PClass *cls, ZCC_PropertyStmt *prop)
{
	auto namenode = prop->Prop;
	FString propname;

	if (namenode->SiblingNext == namenode)
	{
		if (namenode->Id == NAME_DamageFunction)
		{
			// [rc4l] FUA's actors keep an integer Damage and no damage function, so the property is left out until they have one.
			Warn(prop, "DamageFunction is not supported yet and is ignored");
			return;
		}

		// a one-name property
		propname = FName(namenode->Id).GetChars();

	}
	else if (namenode->SiblingNext->SiblingNext == namenode)
	{
		FName name(namenode->Id);

		if(name == NAME_self)
		{
			name = cls->TypeName;
		}

		// a two-name property
		propname << name.GetChars() << "." << FName(static_cast<ZCC_Identifier *>(namenode->SiblingNext)->Id).GetChars();
	}
	else
	{
		Error(prop, "Property name may at most contain two parts");
		return;
	}

	FString error;
	const char *spec = nullptr;
	if (ActorCompileHooks.FindNativeProperty(cls, propname.GetChars(), &spec, error) != 0)
	{
		DispatchProperty(cls, propname, prop);
	}
	else
	{
		propname.Insert(0, "@property@");
		FName name(propname.GetChars(), true);
		if (name != NAME_None)
		{
			auto propp = dyn_cast<PProperty>(cls->FindSymbol(name, true));
			if (propp != nullptr)
			{
				DispatchScriptProperty(propp, prop, cls);
				return;
			}
		}
		Error(prop, "'%s' is an unknown actor property\n", propname.GetChars() + 10);
	}
}

//==========================================================================
//
// Finds a flag and sets or clears it
//
//==========================================================================

void ZCCDoomCompiler::ProcessDefaultFlag(PClass *cls, ZCC_FlagStmt *flg)
{
	auto namenode = flg->name;
	const char *n1 = FName(namenode->Id).GetChars(), *n2;

	if (namenode->SiblingNext == namenode)
	{
		// a one-name flag
		n2 = nullptr;
	}
	else if (namenode->SiblingNext->SiblingNext == namenode)
	{
		// a two-name flag

		if(namenode->Id == NAME_self)
		{
			n1 = cls->TypeName.GetChars();
		}


		n2 = FName(static_cast<ZCC_Identifier *>(namenode->SiblingNext)->Id).GetChars();
	}
	else
	{
		Error(flg, "Flag name may at most contain two parts");
		return;
	}

	FString error;
	if (ActorCompileHooks.SetFlag(cls, n1, n2, flg->set, error))
	{
		if (error.IsNotEmpty()) Error(flg, "%s", error.GetChars());
		return;
	}
	// [rc4l] A flag the engine lacks may be one a script class defined with flagdef, as UZDoom's FindFlag searches after its tables.
	FString qualified = n2 == nullptr ? FStringf("@flagdef@%s", n1) : FStringf("@flagdef@%s.%s", n1, n2);
	FName name(qualified.GetChars(), true);
	auto fd = name != NAME_None ? dyn_cast<PPropFlag>(cls->FindSymbol(name, true)) : nullptr;
	if (fd != nullptr && !(n2 == nullptr && fd->decorateOnly) && fd->Offset != nullptr)
	{
		auto bits = (int *)(cls->Defaults + fd->Offset->Offset);
		if (flg->set) *bits |= 1 << fd->bitval;
		else *bits &= ~(1 << fd->bitval);
	}
	else
	{
		Error(flg, "Unknown flag '%s%s%s'", n1, n2 ? "." : "", n2 ? n2 : "");
	}
}

//==========================================================================
//
// Parses the default list
//
//==========================================================================

void ZCCDoomCompiler::InitDefaults()
{
	for (auto c : Classes)
	{
		// This may be removed if the conditions change, but right now only subclasses of Actor can define a Default block.
		if (!c->ClassType()->IsDescendantOf(NAME_Actor))
		{
			if (c->Defaults.Size()) Error(c->cls, "%s: Non-actor classes may not have defaults", c->ClassType()->TypeName.GetChars());
			if (c->ClassType()->ParentClass)
			{
				auto ti = c->ClassType();
				ti->InitializeDefaults();
			}
		}
		// [rc4l] Native actor classes keep the engine's defaults and get the meta block their script fields need.
		else if (!IsScriptActor(c))
		{
			c->ClassType()->InheritScriptMeta();
			c->ClassType()->InitializeDefaults();
		}
		// [rc4l] Actor classes the engine or DECORATE made keep the defaults those gave them, and without an engine no actor class gets any.
		else if (ActorCompileHooks.InitActorClass != nullptr)
		{
			auto cls = c->ClassType();
			// This should never happen.
			if (cls->Defaults != nullptr)
			{
				Error(c->cls, "%s already has defaults", cls->TypeName.GetChars());
			}
			// This can only occur if a native parent is not initialized. In all other cases the sorting of the class list should prevent this from ever happening.
			else if (cls->ParentClass->Defaults == nullptr || cls->ParentClass->ActorInfo == nullptr)
			{
				Error(c->cls, "Parent class %s of %s is not initialized", cls->ParentClass->TypeName.GetChars(), cls->TypeName.GetChars());
			}
			else
			{
				// Copy the parent's defaults and meta data.
				ActorCompileHooks.InitActorClass(cls);
				cls->InitializeDefaults();

				// Replacements require that the meta data has been allocated by InitializeDefaults.
				if (c->cls->Replaces != nullptr && !ActorCompileHooks.SetReplacement(cls, c->cls->Replaces->Id))
				{
					Warn(c->cls, "Replaced type '%s' not found for %s", FName(c->cls->Replaces->Id).GetChars(), cls->TypeName.GetChars());
				}

				for (auto d : c->Defaults)
				{
					auto content = d->Content;
					if (content != nullptr) do
					{
						switch (content->NodeType)
						{
						case AST_PropertyStmt:
							ProcessDefaultProperty(cls, static_cast<ZCC_PropertyStmt *>(content));
							break;

						case AST_FlagStmt:
							ProcessDefaultFlag(cls, static_cast<ZCC_FlagStmt *>(content));
							break;

						default:
							break;
						}
						content = static_cast<decltype(content)>(content->SiblingNext);
					} while (content != d->Content);
				}
			}
		}
	}
}

//==========================================================================
//
// very complicated check for random duration.
//
//==========================================================================

static bool CheckRandom(ZCC_Expression *duration)
{
	if (duration->NodeType != AST_ExprFuncCall) return false;
	auto func = static_cast<ZCC_ExprFuncCall *>(duration);
	if (func->Function == nullptr) return false;
	if (func->Function->NodeType != AST_ExprID) return false;
	auto f2 = static_cast<ZCC_ExprID *>(func->Function);
	return f2->Identifier == NAME_Random;
}

//==========================================================================
//
// Sets up the action function call
//
//==========================================================================
FxExpression *ZCCDoomCompiler::SetupActionFunction(PClass *cls, ZCC_TreeNode *af, int StateFlags)
{
	// We have 3 cases to consider here:
	// 1. A function without parameters. This can be called directly
	// 2. A functon with parameters. This needs to be wrapped into a helper function to set everything up.
	// 3. An anonymous function.

	// 1. and 2. are exposed through AST_ExprFunctionCall
	if (af->NodeType == AST_ExprFuncCall)
	{
		auto fc = static_cast<ZCC_ExprFuncCall *>(af);
		assert(fc->Function->NodeType == AST_ExprID);
		auto id = static_cast<ZCC_ExprID *>(fc->Function);

		// We must skip ACS_NamedExecuteWithResult here, because this name both exists as an action function and as a builtin.
		// The code which gets called from here can easily make use of the builtin, so let's just pass this name without any checks.
		// The actual action function is still needed by DECORATE:
		if (id->Identifier != NAME_ACS_NamedExecuteWithResult)
		{
			PFunction *afd = dyn_cast<PFunction>(cls->VMType->Symbols.FindSymbol(id->Identifier, true));
			if (afd != nullptr)
			{
				if (fc->Parameters == nullptr && !(afd->Variants[0].Flags & VARF_Virtual))
				{
					FArgumentList argumentlist;
					// We can use this function directly without wrapping it in a caller.
					assert(PType::toClass(afd->Variants[0].SelfClass) != nullptr);	// non classes are not supposed to get here.

					int comboflags = afd->Variants[0].UseFlags & StateFlags;
					if (comboflags == StateFlags)	// the function must satisfy all the flags the state requires
					{
						if ((afd->Variants[0].Flags & VARF_Private) && afd->OwningClass != cls->VMType)
						{
							Error(af, "%s is declared private and not accessible", FName(id->Identifier).GetChars());
						}

						return new FxVMFunctionCall(new FxSelf(*af), afd, argumentlist, *af, false);
					}
					else
					{
						Error(af, "Cannot use non-action function %s here.", FName(id->Identifier).GetChars());
					}
				}
			}
			else
			{
				// it may also be an action special so check that first before printing an error.
				if (ActorCodegenHooks.FindLineSpecial == nullptr || !ActorCodegenHooks.FindLineSpecial(FName(id->Identifier).GetChars(), nullptr, nullptr))
				{
					Error(af, "%s: action function not found in %s", FName(id->Identifier).GetChars(), cls->TypeName.GetChars());
					return nullptr;
				}
				// Action specials fall through to the code generator.
			}
		}
	}
	return ConvertAST(cls->VMType, af);
}

//==========================================================================
//
// Compile the states
//
// [rc4l] FUA's engine builds the states; without an engine the state functions still compile, so their errors show.
//
//==========================================================================

void ZCCDoomCompiler::CompileStates()
{
	const bool engine = ActorCompileHooks.BeginStates != nullptr;
	for (auto c : Classes)
	{

		if (!c->ClassType()->IsDescendantOf(NAME_Actor))
		{
			if (c->States.Size()) Error(c->cls, "%s: States can only be defined for actors.", c->Type()->TypeName.GetChars());
			continue;
		}
		// [rc4l] An actor class the engine or DECORATE made keeps the states those gave it.
		if (!IsScriptActor(c)) continue;
		const bool build = engine && c->ClassType()->ActorInfo != nullptr;

		FString statename;	// The state builder wants the label as one complete string, not separated into tokens.
		FString error;
		if (build) ActorCompileHooks.BeginStates(c->ClassType());
		int localcount = 0;

		for (auto s : c->States)
		{
			int flags;
			if (s->Flags != nullptr)
			{
				flags = 0;
				auto p = s->Flags;
				do
				{
					switch (p->Id)
					{
					case NAME_Actor:
						flags |= SUF_ACTOR;
						break;
					case NAME_Overlay:
						flags |= SUF_OVERLAY;
						break;
					case NAME_Weapon:
						flags |= SUF_WEAPON;
						break;
					case NAME_Item:
						flags |= SUF_ITEM;
						break;
					default:
						Error(p, "Unknown States qualifier %s", FName(p->Id).GetChars());
						break;
					}

					p = static_cast<decltype(p)>(p->SiblingNext);
				} while (p != s->Flags);
			}
			else
			{
				flags = DefaultStateUsage(c->ClassType());
			}
			auto st = s->Body;
			if (st != nullptr) do
			{
				switch (st->NodeType)
				{
				case AST_StateLabel:
				{
					auto sl = static_cast<ZCC_StateLabel *>(st);
					statename = FName(sl->Label).GetChars();
					if (build) ActorCompileHooks.AddStateLabel(statename.GetChars());
					break;
				}
				case AST_StateLine:
				{
					auto sl = static_cast<ZCC_StateLine *>(st);
					FStateLineSpec state = {};
					state.UseFlags = flags;
					state.Sprite = sl->Sprite->GetChars();
					if (sl->Sprite->Len() != 4)
					{
						Error(sl, "Sprite name must be exactly 4 characters. Found '%s'", sl->Sprite->GetChars());
					}
					if (CheckRandom(sl->Duration))
					{
						auto func = static_cast<ZCC_ExprFuncCall *>(sl->Duration);
						if (func->Parameters == func->Parameters->SiblingNext || func->Parameters != func->Parameters->SiblingNext->SiblingNext)
						{
							Error(sl, "Random duration requires exactly 2 parameters");
						}
						int v1 = IntConstFromNode(func->Parameters->Value, c->Type());
						int v2 = IntConstFromNode(static_cast<ZCC_FuncParm *>(func->Parameters->SiblingNext)->Value, c->Type());
						if (v1 > v2) std::swap(v1, v2);
						state.Tics = (int16_t)clamp<int>(v1, 0, INT16_MAX);
						state.TicRange = (uint16_t)clamp<int>(v2 - v1, 0, UINT16_MAX);
					}
					else
					{
						state.Tics = (int16_t)IntConstFromNode(sl->Duration, c->Type());
						state.TicRange = 0;
					}
					state.Bright = sl->bBright;
					state.Fast = sl->bFast;
					state.Slow = sl->bSlow;
					state.CanRaise = sl->bCanRaise;
					state.NoDelay = sl->bNoDelay;
					const int index = build ? ActorCompileHooks.StateCount() : localcount;
					if (sl->bNoDelay && build)
					{
						if (ActorCompileHooks.StateLabelIndex(NAME_Spawn) != index)
						{
							Warn(sl, "NODELAY only has an effect on the first state after 'Spawn:'");
						}
					}
					if (sl->Offset != nullptr)
					{
						state.Misc1 = IntConstFromNode(sl->Offset, c->Type());
						state.Misc2 = IntConstFromNode(static_cast<ZCC_Expression *>(sl->Offset->SiblingNext), c->Type());
					}

					if (sl->Lights != nullptr)
					{
						// [rc4l] FUA attaches lights to frames through GLDEFS only, so a state's Light is read and left out.
						Warn(sl, "State lights are not supported yet and are ignored");
					}

					if (sl->Action != nullptr)
					{
						auto code = SetupActionFunction(c->ClassType(), sl->Action, state.UseFlags);
						if (code != nullptr)
						{
							auto funcsym = CreateAnonymousFunction(c->Type(), nullptr, state.UseFlags);
							state.Action = FunctionBuildList.AddFunction(OutNamespace, mVersion, funcsym, code, FStringf("%s.StateFunction.%d", c->Type()->TypeName.GetChars(), index), false, index, (int)sl->Frames->Len(), Lump);
						}
					}

					if (build)
					{
						if (!ActorCompileHooks.AddStates(state, sl->Frames->GetChars(), error))
						{
							Error(sl, "%s", error.GetChars());
						}
					}
					else localcount += (int)sl->Frames->Len();
					break;
				}
				case AST_StateGoto:
				{
					auto sg = static_cast<ZCC_StateGoto *>(st);
					statename = "";
					if (sg->Qualifier != nullptr)
					{
						statename << FName(sg->Qualifier->Id).GetChars() << "::";
					}
					auto part = sg->Label;
					do
					{
						statename << FName(part->Id).GetChars() << '.';
						part = static_cast<decltype(part)>(part->SiblingNext);
					} while (part != sg->Label);
					statename.Truncate((long)statename.Len() - 1);	// remove the last '.' in the label name
					if (sg->Offset != nullptr)
					{
						int offset = IntConstFromNode(sg->Offset, c->Type());
						if (offset < 0)
						{
							Error(sg, "GOTO offset must be positive");
							offset = 0;
						}
						if (offset > 0)
						{
							statename.AppendFormat("+%d", offset);
						}
					}
					if (build && !ActorCompileHooks.SetGoto(statename.GetChars()))
					{
						Error(sg, "GOTO before first state");
					}
					break;
				}
				case AST_StateFail:
				case AST_StateWait:
					if (build && !ActorCompileHooks.SetWait())
					{
						Error(st, "%s before first state", st->NodeType == AST_StateFail ? "Fail" : "Wait");
					}
					break;

				case AST_StateLoop:
					if (build && !ActorCompileHooks.SetLoop())
					{
						Error(st, "LOOP before first state");
					}
					break;

				case AST_StateStop:
					if (build && !ActorCompileHooks.SetStop())
					{
						Error(st, "STOP before first state");
					}
					break;

				default:
					assert(0 && "Bad AST node in state");
				}
				st = static_cast<decltype(st)>(st->SiblingNext);
			} while (st != s->Body);
		}
		if (build && !ActorCompileHooks.FinishStates(c->ClassType(), error))
		{
			Error(c->cls, "%s", error.GetChars());
		}
	}
}

//==========================================================================
//
// 'action' is a Doom specific keyword. The default implementation just
// errors out on it
//
//==========================================================================

int ZCCDoomCompiler::CheckActionKeyword(ZCC_FuncDeclarator* f, uint32_t &varflags, int useflags, ZCC_StructWork *c)
{
	if (varflags & VARF_ReadOnly)
	{
		Error(f, "Action functions cannot be declared const");
		varflags &= ~VARF_ReadOnly;
	}
	if (varflags & VARF_UI)
	{
		Error(f, "Action functions cannot be declared UI");
	}
	// Non-Actors cannot have action functions.
	if (!isActor(c->Type()))
	{
		Error(f, "'Action' can only be used in child classes of Actor");
	}

	varflags |= VARF_Final;	// Action implies Final.
	if (useflags & (SUF_OVERLAY | SUF_WEAPON | SUF_ITEM))
	{
		varflags |= VARF_Action;
		return 3;
	}
	else
	{
		return 1;
	}
}

} // namespace zs
