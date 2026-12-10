// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/objects/dobjtype.cpp, the script compiler's side of FUA's PClass.
/*
** dobjtype.cpp
** Implements the type information class
**
**---------------------------------------------------------------------------
**
** Copyright 1998-2016 Marisa Heit
** Copyright 2005-2018 Christoph Oelckers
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

#include <algorithm>
#include "features/zscript/core/maps.h"
#include "features/zscript/backend/gamecodegen.h"
#include "features/zscript/compat/objects.h"
#include "i_system.h"
#include "features/zscript/compat/printf.h"
#include "features/zscript/core/types.h"
#include "features/zscript/vm/vm.h"

TArray<zs::VMFunction **> PClass::FunctionPtrList;
bool PClass::bVMOperational;

namespace zs {

FMemArena ClassDataAllocator(32768);	// use this for all static class data that can be released in bulk when the type system is shut down.

static const std::pair<size_t, PType *> TheEnd = { ~(size_t)0, nullptr };

bool AreCompatiblePointerTypes(PType *dest, PType *source, bool forcompare = false);

int FindVirtualIndex(PClass *cls, FName name, PFunction::Variant *variant, PFunction *parentfunc, bool exactReturnType, bool ignorePointerReadOnly)
{
	auto proto = variant->Proto;
	auto &flags = variant->ArgFlags;
	for (unsigned i = 0; i < cls->Virtuals.Size(); i++)
	{
		if (cls->Virtuals[i]->Name == name)
		{
			auto vproto = cls->Virtuals[i]->Proto;
			auto &vflags = cls->Virtuals[i]->ArgFlags;

			int n = flags.SSize();

			bool flagsOk = true;

			for (int j = 0; j < n; j++)
			{
				int argA = j >= vflags.SSize() ? 0 : vflags[j];
				int argB = j >= flags.SSize() ? 0 : flags[j];

				bool AisRef = argA & (VARF_Out | VARF_Ref);
				bool BisRef = argB & (VARF_Out | VARF_Ref);

				if (AisRef != BisRef)
				{
					flagsOk = false;
					break;
				}
			}

			if (!flagsOk || vproto->ReturnTypes.Size() != proto->ReturnTypes.Size() ||
				vproto->ArgumentTypes.Size() < proto->ArgumentTypes.Size())
			{
				continue;	// number of parameters does not match, so it's incompatible
			}
			bool fail = false;
			// The first argument is self and will mismatch so just skip it.
			for (unsigned a = 1; a < proto->ArgumentTypes.Size(); a++)
			{
				if (proto->ArgumentTypes[a] != vproto->ArgumentTypes[a])
				{
					if (ignorePointerReadOnly && proto->ArgumentTypes[a]->isPointer() && vproto->ArgumentTypes[a]->isPointer())
					{
						PPointer *ppa = proto->ArgumentTypes[a]->toPointer();
						PPointer *ppb = vproto->ArgumentTypes[a]->toPointer();

						if (ppa->PointedType != ppb->PointedType)
						{
							fail = true;
							break;
						}
					}
					else if (!ShouldAllowGameSpecificVirtual(name, a, proto->ArgumentTypes[a], vproto->ArgumentTypes[a]))
					{
						fail = true;
						break;
					}
				}
			}
			if (fail) continue;

			for (unsigned a = 0; a < proto->ReturnTypes.Size(); a++)
			{
				PType *expected = vproto->ReturnTypes[a];
				PType *actual = proto->ReturnTypes[a];

				if (expected != actual && (exactReturnType || !AreCompatiblePointerTypes(expected, actual)))
				{
					fail = true;
					break;
				}
			}
			if (!fail)
			{
				if (vproto->ArgumentTypes.Size() > proto->ArgumentTypes.Size() && parentfunc)
				{
					// Check if the difference between both functions is only some optional arguments.
					for (unsigned a = proto->ArgumentTypes.Size(); a < vproto->ArgumentTypes.Size(); a++)
					{
						if (!(parentfunc->Variants[0].ArgFlags[a] & VARF_Optional)) return -1;
					}

					// Extend the prototype
					TArray<PType *> argumentTypes = proto->ArgumentTypes;

					for (unsigned a = proto->ArgumentTypes.Size(); a < vproto->ArgumentTypes.Size(); a++)
					{
						argumentTypes.Push(vproto->ArgumentTypes[a]);
						variant->ArgFlags.Push(parentfunc->Variants[0].ArgFlags[a]);
						variant->ArgNames.Push(NAME_None);
					}

					variant->Proto = NewPrototype(proto->ReturnTypes, argumentTypes);
				}
				return i;
			}
		}
	}
	return -1;
}

unsigned GetVirtualIndex(PClass *cls, const char *funcname)
{
	// Look up the virtual function index in the defining class because this may have gotten overloaded in subclasses with something different than a virtual override.
	auto sym = dyn_cast<PFunction>(cls->FindSymbol(funcname, false));
	assert(sym != nullptr);
	auto VIndex = sym->Variants[0].Implementation->VirtualIndex;
	return VIndex;
}

} // namespace zs

using zs::PType;
using zs::PField;
using zs::PMap;
using zs::PDynArray;
using zs::PFunction;
using zs::VMFunction;
using zs::FTypeAndOffset;
using zs::ClassDataAllocator;
using zs::TheEnd;

zs::PSymbol *PClass::FindSymbol(FName symname, bool searchparents) const
{
	if (VMType == nullptr) return nullptr;
	return VMType->Symbols.FindSymbol(symname, searchparents);
}

void PClass::InitializeSpecials(void *addr, void *defaults, TArray<FTypeAndOffset> PClass::*Inits)
{
	// Once we reach a native class, we can stop going up the family tree,
	// since native classes handle initialization natively.
	if ((!bRuntimeClass && Inits == &PClass::SpecialInits) || ParentClass == nullptr)
	{
		return;
	}
	ParentClass->InitializeSpecials(addr, defaults, Inits);
	for (auto tao : (this->*Inits))
	{
		tao.first->InitializeValue((char *)addr + tao.second, defaults == nullptr ? nullptr : ((char *)defaults) + tao.second);
	}
}

void PClass::DestroySpecials(void *addr)
{
	if (!bRuntimeClass)
	{
		return;
	}
	assert(ParentClass != nullptr);
	ParentClass->DestroySpecials(addr);
	for (auto tao : SpecialInits)
	{
		tao.first->DestroyValue((uint8_t *)addr + tao.second);
	}
}

void PClass::DestroyMeta(void *addr)
{
	if (ParentClass != nullptr) ParentClass->DestroyMeta(addr);
	for (auto tao : MetaInits)
	{
		tao.first->DestroyValue((uint8_t *)addr + tao.second);
	}
}

void PClass::DestroyScriptValues()
{
	if (VMType == nullptr) return;
	if (Defaults != nullptr) DestroySpecials(Defaults);
	if (ScriptMeta != nullptr) DestroyMeta(ScriptMeta);
}

void PClass::ForgetScriptData()
{
	if (VMType == nullptr) return;
	M_Free(ScriptMeta);
	ScriptMeta = nullptr;
	MetaSize = 0;
	SourceLumpName = NAME_None;
	bDecorateClass = bAbstract = bSealed = bFinal = bOptional = false;
	Virtuals.Clear();
	ScriptOverrides = 0;
	MetaInits.Clear();
	SpecialInits.Clear();
	Fields.Clear();
	VMType = nullptr;
	SealedRestriction.Clear();
	ArrayPointers = MapPointers = ScriptPointers = nullptr;
	ArrayPointersSize = MapPointersSize = ScriptPointersSize = 0;
}

PClass *PClass::CreateDerivedClass(FName name, unsigned int size, bool *newlycreated, int fileno)
{
	if (newlycreated) *newlycreated = false;
	const PClass *existclass = FindClass(name);
	if (existclass != nullptr && existclass->Size != zs::TentativeClass)
	{
		// a different class with the same name already exists. Let the calling code deal with this.
		return nullptr;
	}
	if (size == zs::TentativeClass)
	{
		// [rc4l] FUA's FindClassTentative makes the placeholder, or hands back the one already made.
		PClass *type = FindClassTentative(name);
		type->bRuntimeClass = true;
		type->ParentClass = this;
		type->ConstructNative = ConstructNative;
		type->ConstructShim = ConstructShim;
		type->MetaSize = MetaSize;
		type->bOptional = false;
		return type;
	}
	PClass *type = CreateDerivedClass(name, size);
	type->bRuntimeClass = true;
	type->MetaSize = MetaSize;
	zs::NewClassType(type, fileno);
	if (newlycreated) *newlycreated = true;
	type->Virtuals = Virtuals;
	return type;
}

PField *PClass::AddField(FName name, PType *type, uint32_t flags, int fileno)
{
	PField *field;
	if (!(flags & zs::VARF_Meta))
	{
		unsigned oldsize = Size;
		field = VMType->Symbols.AddField(name, type, flags, Size, nullptr, fileno);

		// Only initialize the defaults if they have already been created.
		// For ZScript this is not the case, it will first define all fields before
		// setting up any defaults for any class.
		if (field != nullptr && !(flags & zs::VARF_Native) && Defaults != nullptr)
		{
			Defaults = (BYTE *)M_Realloc(Defaults, Size);
			memset(Defaults + oldsize, 0, Size - oldsize);
		}
	}
	else
	{
		// Same as above, but a different data storage.
		unsigned oldsize = MetaSize;
		field = VMType->Symbols.AddField(name, type, flags, MetaSize, nullptr, fileno);

		if (field != nullptr && !(flags & zs::VARF_Native) && ScriptMeta != nullptr)
		{
			ScriptMeta = (BYTE *)M_Realloc(ScriptMeta, MetaSize);
			memset(ScriptMeta + oldsize, 0, MetaSize - oldsize);
		}
	}
	if (field != nullptr) Fields.Push(field);
	return field;
}

void PClass::BuildArrayPointers()
{
	using pairType = std::pair<size_t, PType *>;

	if (ArrayPointers != nullptr)
	{ // Already built: Do nothing.
		return;
	}
	else if (ParentClass == nullptr)
	{ // No parent (i.e. DObject): Make ArrayPointers a harmless non-nullptr.
		ArrayPointers = &TheEnd;
		ArrayPointersSize = 0;
	}
	else
	{
		ParentClass->BuildArrayPointers();

		TArray<std::pair<size_t, PDynArray *>> ScriptPointers;

		// Collect all arrays to pointers in scripted fields.
		for (auto field : Fields)
		{
			if (!(field->Flags & zs::VARF_Native))
			{
				field->Type->SetPointerArray(Defaults, unsigned(field->Offset), &ScriptPointers);
			}
		}

		if (ScriptPointers.Size() == 0)
		{ // No new pointers: Just use the same ArrayPointers as the parent.
			ArrayPointers = ParentClass->ArrayPointers;
			ArrayPointersSize = ParentClass->ArrayPointersSize;
		}
		else
		{	// New pointers: Concatenate them into a new array.
			pairType *flat = (pairType *)ClassDataAllocator.Alloc(sizeof(pairType) * (ParentClass->ArrayPointersSize + ScriptPointers.Size()));
			std::copy(ParentClass->ArrayPointers, ParentClass->ArrayPointers + ParentClass->ArrayPointersSize, flat);
			for (unsigned i = 0; i < ScriptPointers.Size(); i++)
			{
				flat[ParentClass->ArrayPointersSize + i] = { ScriptPointers[i].first, ScriptPointers[i].second };
			}
			ArrayPointers = flat;
			ArrayPointersSize = ParentClass->ArrayPointersSize + ScriptPointers.Size();
		}
	}
}

void PClass::BuildMapPointers()
{
	using pairType = std::pair<size_t, PType *>;

	if (MapPointers != nullptr)
	{ // Already built: Do nothing.
		return;
	}
	else if (ParentClass == nullptr)
	{ // No parent (i.e. DObject): Make MapPointers a harmless non-nullptr.
		MapPointers = &TheEnd;
		MapPointersSize = 0;
	}
	else
	{
		ParentClass->BuildMapPointers();

		TArray<std::pair<size_t, PMap *>> ScriptPointers;

		// Collect all maps holding pointers in scripted fields.
		for (auto field : Fields)
		{
			if (!(field->Flags & zs::VARF_Native))
			{
				field->Type->SetPointerMap(Defaults, unsigned(field->Offset), &ScriptPointers);
			}
		}

		if (ScriptPointers.Size() == 0)
		{ // No new pointers: Just use the same MapPointers as the parent.
			MapPointers = ParentClass->MapPointers;
			MapPointersSize = ParentClass->MapPointersSize;
		}
		else
		{	// New pointers: Concatenate them into a new array.
			pairType *flat = (pairType *)ClassDataAllocator.Alloc(sizeof(pairType) * (ParentClass->MapPointersSize + ScriptPointers.Size()));
			std::copy(ParentClass->MapPointers, ParentClass->MapPointers + ParentClass->MapPointersSize, flat);
			for (unsigned i = 0; i < ScriptPointers.Size(); i++)
			{
				flat[ParentClass->MapPointersSize + i] = { ScriptPointers[i].first, ScriptPointers[i].second };
			}
			MapPointers = flat;
			MapPointersSize = ParentClass->MapPointersSize + ScriptPointers.Size();
		}
	}
}

void PClass::BuildScriptPointers()
{
	using pairType = std::pair<size_t, PType *>;

	if (ScriptPointers != nullptr)
	{
		return;
	}
	else if (ParentClass == nullptr)
	{
		ScriptPointers = &TheEnd;
		ScriptPointersSize = 0;
	}
	else
	{
		ParentClass->BuildScriptPointers();

		TArray<std::pair<size_t, zs::PObjectPointer *>> Found;
		for (auto field : Fields)
		{
			if (!(field->Flags & zs::VARF_Native))
			{
				field->Type->SetPointer(Defaults, unsigned(field->Offset), &Found);
			}
		}

		if (Found.Size() == 0)
		{
			ScriptPointers = ParentClass->ScriptPointers;
			ScriptPointersSize = ParentClass->ScriptPointersSize;
		}
		else
		{
			pairType *flat = (pairType *)ClassDataAllocator.Alloc(sizeof(pairType) * (ParentClass->ScriptPointersSize + Found.Size()));
			std::copy(ParentClass->ScriptPointers, ParentClass->ScriptPointers + ParentClass->ScriptPointersSize, flat);
			for (unsigned i = 0; i < Found.Size(); i++)
			{
				flat[ParentClass->ScriptPointersSize + i] = { Found[i].first, Found[i].second };
			}
			ScriptPointers = flat;
			ScriptPointersSize = ParentClass->ScriptPointersSize + Found.Size();
		}
	}
}

template<typename M>
static void MarkMapValues(M *map)
{
	TMapIterator<typename M::KeyType, DObject *> it(*map);
	typename M::Pair *p;
	while (it.NextPair(p))
	{
		GC::Mark(&p->Value);
	}
}

void PClass::MarkScriptFields(DObject *obj)
{
	BuildScriptPointers();
	BuildArrayPointers();
	BuildMapPointers();

	for (unsigned i = 0; i < ScriptPointersSize; i++)
	{
		GC::Mark((DObject **)((uint8_t *)obj + ScriptPointers[i].first));
	}
	for (unsigned i = 0; i < ArrayPointersSize; i++)
	{
		auto aray = (TArray<DObject *> *)((uint8_t *)obj + ArrayPointers[i].first);
		for (auto &p : *aray)
		{
			GC::Mark(&p);
		}
	}
	for (unsigned i = 0; i < MapPointersSize; i++)
	{
		auto type = static_cast<PMap *>(MapPointers[i].second);
		if (type->KeyType->RegType == zs::REGT_STRING)
		{
			MarkMapValues((zs::ZSMap<FString, DObject *> *)((uint8_t *)obj + MapPointers[i].first));
		}
		else
		{
			MarkMapValues((zs::ZSMap<uint32_t, DObject *> *)((uint8_t *)obj + MapPointers[i].first));
		}
	}
}

template<typename M>
static size_t SubstituteMapValues(M *map, DObject *old, DObject *notOld)
{
	size_t changed = 0;
	TMapIterator<typename M::KeyType, DObject *> it(*map);
	typename M::Pair *p;
	while (it.NextPair(p))
	{
		if (p->Value == old)
		{
			p->Value = notOld;
			changed++;
		}
	}
	return changed;
}

size_t PClass::SubstituteScriptFields(DObject *obj, DObject *old, DObject *notOld)
{
	BuildScriptPointers();
	BuildArrayPointers();
	BuildMapPointers();

	// [rc4l] A typed script field takes the replacement only when it is of the field's class, as on UZDoom.
	auto fits = [notOld](PType *pointer) { return notOld == nullptr || notOld->IsKindOf(static_cast<zs::PObjectPointer *>(pointer)->PointedClass()); };
	size_t changed = 0;
	for (unsigned i = 0; i < ScriptPointersSize; i++)
	{
		auto &p = *(DObject **)((uint8_t *)obj + ScriptPointers[i].first);
		if (p == old && fits(ScriptPointers[i].second))
		{
			p = notOld;
			changed++;
		}
	}
	for (unsigned i = 0; i < ArrayPointersSize; i++)
	{
		if (!fits(static_cast<PDynArray *>(ArrayPointers[i].second)->ElementType)) continue;
		auto aray = (TArray<DObject *> *)((uint8_t *)obj + ArrayPointers[i].first);
		for (auto &p : *aray)
		{
			if (p == old)
			{
				p = notOld;
				changed++;
			}
		}
	}
	for (unsigned i = 0; i < MapPointersSize; i++)
	{
		auto type = static_cast<PMap *>(MapPointers[i].second);
		if (!fits(type->ValueType)) continue;
		if (type->KeyType->RegType == zs::REGT_STRING)
		{
			changed += SubstituteMapValues((zs::ZSMap<FString, DObject *> *)((uint8_t *)obj + MapPointers[i].first), old, notOld);
		}
		else
		{
			changed += SubstituteMapValues((zs::ZSMap<uint32_t, DObject *> *)((uint8_t *)obj + MapPointers[i].first), old, notOld);
		}
	}
	return changed;
}

VMFunction *PClass::FindFunction(FName clsname, FName funcname)
{
	auto cls = PClass::FindClass(clsname);
	if (!cls) return nullptr;
	auto func = zs::dyn_cast<PFunction>(cls->FindSymbol(funcname, true));
	if (!func) return nullptr;
	return func->Variants[0].Implementation;
}

void PClass::FindFunction(VMFunction **pptr, FName clsname, FName funcname)
{
	auto cls = PClass::FindClass(clsname);
	if (!cls) return;
	auto func = zs::dyn_cast<PFunction>(cls->FindSymbol(funcname, true));
	if (!func) return;
	*pptr = func->Variants[0].Implementation;
	FunctionPtrList.Push(pptr);
}

void PClass::InheritScriptMeta()
{
	if (MetaSize == 0 || ScriptMeta != nullptr) return;
	ScriptMeta = (BYTE *)M_Malloc(MetaSize);
	memset(ScriptMeta, 0, MetaSize);
	if (ParentClass->ScriptMeta != nullptr) memcpy(ScriptMeta, ParentClass->ScriptMeta, ParentClass->MetaSize);
}

void PClass::DeriveScriptClass(int fileno)
{
	if (ParentClass == nullptr || ParentClass->VMType == nullptr || VMType != nullptr) return;
	bRuntimeClass = true;
	MetaSize = ParentClass->MetaSize;
	zs::NewClassType(this, fileno);
	Virtuals = ParentClass->Virtuals;
	ScriptOverrides = ParentClass->ScriptOverrides;
	InheritScriptMeta();
	InitializeDefaults();
}

void PClass::InitializeDefaults()
{
	if (VMType != nullptr)	// purely internal classes have no symbol table
	{
		if (bRuntimeClass)
		{
			// Copy parent values from the parent defaults.
			assert(ParentClass != nullptr);
			if (Defaults != nullptr) ParentClass->InitializeSpecials(Defaults, ParentClass->Defaults, &PClass::SpecialInits);
			for (const PField *field : Fields)
			{
				if (!(field->Flags & zs::VARF_Native) && !(field->Flags & zs::VARF_Meta))
				{
					field->Type->SetDefaultValue(Defaults, unsigned(field->Offset), &SpecialInits);
				}
			}
		}
		if (ScriptMeta != nullptr) ParentClass->InitializeSpecials(ScriptMeta, ParentClass->ScriptMeta, &PClass::MetaInits);
		for (const PField *field : Fields)
		{
			if (!(field->Flags & zs::VARF_Native) && (field->Flags & zs::VARF_Meta))
			{
				field->Type->SetDefaultValue(ScriptMeta, unsigned(field->Offset), &MetaInits);
			}
		}
	}
}

void *DObject::ScriptVar(FName field, PType *type)
{
	auto cls = GetClass();
	auto sym = zs::dyn_cast<PField>(cls->FindSymbol(field, true));
	if (sym && (sym->Type == type || type == nullptr))
	{
		if (!(sym->Flags & zs::VARF_Meta))
		{
			return (((char *)this) + sym->Offset);
		}
		else
		{
			return (cls->ScriptMeta + sym->Offset);
		}
	}
	// This is only for internal use so I_Error is fine.
	I_Error("Variable %s not found in %s\n", field.GetChars(), cls->TypeName.GetChars());
	return nullptr;
}
