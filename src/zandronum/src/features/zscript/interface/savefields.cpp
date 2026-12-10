// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields in saves, by type: numbers, names, sounds, textures, strings, objects, classes and states, and the arrays, maps and structs that hold them.

#include <algorithm>
#include "features/zscript/interface/savefields.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/core/types.h"
#include "features/zscript/core/maps.h"
#include "features/zscript/computation/savefields_compute.h"
#include "features/zscript/utility/engineerrors.h"
#include "dobject.h"

namespace zs {

namespace {

// [rc4l] A field a save holds: one the script declared, that is neither class data nor marked transient.
bool IsSaved(const PField *field)
{
	return !(field->Flags & (VARF_Native | VARF_Meta | VARF_Static | VARF_Transient));
}

// [rc4l] A struct's saved fields by offset, as its symbol table's order changes with the session's name numbering.
TArray<const PField *> StructFields(PStruct *type)
{
	TArray<const PField *> fields;
	auto it = type->Symbols.GetIterator();
	PSymbolTable::MapType::Pair *pair;
	while (it.NextPair(pair))
	{
		const PField *field = dyn_cast<PField>(pair->Value);
		if (field != nullptr && IsSaved(field)) fields.Push(field);
	}
	if (fields.Size() > 1) std::sort(&fields[0], &fields[0] + fields.Size(), [](const PField *a, const PField *b) { return a->Offset < b->Offset; });
	return fields;
}

// [rc4l] The class's saved fields and its ancestors', ancestors first.
void ClassFields(const PClass *cls, TArray<const PField *> &fields)
{
	if (cls == nullptr || cls->VMType == nullptr) return;
	ClassFields(cls->ParentClass, fields);
	for (const PField *field : cls->Fields)
	{
		if (IsSaved(field)) fields.Push(field);
	}
}

void ArchiveValue(PType *type, void *addr, FieldArchive &arc);

void ArchiveDynArray(const PDynArray *type, FArray *array, FieldArchive &arc)
{
	unsigned count = array->Count;
	arc.Count(count);
	if (!arc.Storing())
	{
		type->DestroyValue(array);
		if (type->ElementType->GetRegType() == REGT_STRING) ((TArray<FString> *)array)->Resize(count);
		else if (count > 0)
		{
			array->Array = M_Malloc(count * type->ElementType->Size);
			memset(array->Array, 0, count * type->ElementType->Size);
			array->Most = array->Count = count;
		}
	}
	for (unsigned i = 0; i < count; i++) ArchiveValue(type->ElementType, (uint8_t *)array->Array + i * type->ElementType->Size, arc);
}

template<class KT, class VT> void ArchiveMap(ZSMap<KT, VT> *map, const PMap *type, FieldArchive &arc)
{
	unsigned count = map->CountUsed();
	arc.Count(count);
	if (arc.Storing())
	{
		typename ZSMap<KT, VT>::Iterator it(*map);
		typename ZSMap<KT, VT>::Pair *pair;
		while (it.NextPair(pair))
		{
			KT key = pair->Key;
			ArchiveValue(type->KeyType, &key, arc);
			ArchiveValue(type->ValueType, &pair->Value, arc);
		}
		return;
	}
	map->Clear();
	map->info->rev++;
	for (unsigned i = 0; i < count; i++)
	{
		KT key = KT();
		ArchiveValue(type->KeyType, &key, arc);
		ArchiveValue(type->ValueType, &(*map)[key], arc);
	}
}

void ArchiveValue(PType *type, void *addr, FieldArchive &arc)
{
	if (type == TypeName) arc.Name(*(FName *)addr);
	else if (type == TypeSound) arc.Sound(*(int *)addr);
	else if (type == TypeTextureID) arc.Texture(*(int *)addr);
	else if (type->isIntCompatible())
	{
		int value = arc.Storing() ? type->GetValueInt(addr) : 0;
		arc.Int(value);
		if (!arc.Storing()) type->SetValue(addr, value);
	}
	else if (type->isFloat())
	{
		double value = arc.Storing() ? type->GetValueFloat(addr) : 0;
		arc.Float(value);
		if (!arc.Storing()) type->SetValue(addr, value);
	}
	else if (type == TypeString) arc.String(*(FString *)addr);
	else if (type->isObjectPointer()) arc.Object(*(DObject **)addr);
	else if (type->isClassPointer()) arc.Class(*(PClass **)addr);
	else if (type == TypeState) arc.State(*(FState **)addr);
	else if (type->isArray())
	{
		auto array = static_cast<PArray *>(type);
		for (unsigned i = 0; i < array->ElementCount; i++) ArchiveValue(array->ElementType, (uint8_t *)addr + i * array->ElementSize, arc);
	}
	else if (type->isDynArray()) ArchiveDynArray(static_cast<PDynArray *>(type), (FArray *)addr, arc);
	else if (type->isMap())
	{
		auto map = static_cast<PMap *>(type);
		switch (map->BackingClass)
		{
#define MAP_ARCHIVE(KT, VT) ArchiveMap(static_cast<ZSMap<KT, VT> *>(addr), map, arc); break;
			FOR_EACH_MAP_TYPE(MAP_ARCHIVE)
#undef MAP_ARCHIVE
		}
	}
	else if (type->isStruct())
	{
		for (const PField *field : StructFields(static_cast<PStruct *>(type))) ArchiveValue(field->Type, (uint8_t *)addr + field->Offset, arc);
	}
	// [rc4l] Native pointers, function pointers and map iterators are not saved, so they load as null.
}

} // namespace

bool HasSavedScriptFields(const PClass *cls)
{
	for (; cls != nullptr && cls->VMType != nullptr; cls = cls->ParentClass)
	{
		for (const PField *field : cls->Fields)
		{
			if (IsSaved(field)) return true;
		}
	}
	return false;
}

void SerializeScriptFields(DObject *obj, FieldArchive &arc)
{
	TArray<const PField *> fields;
	ClassFields(obj->GetClass(), fields);
	uint32_t signature = ComputeFieldSignatureSeed;
	for (const PField *field : fields)
	{
		signature = ComputeFieldSignature(signature, field->SymbolName.GetChars());
		signature = ComputeFieldSignature(signature, field->Type->DescriptiveName());
	}
	int saved = int(signature);
	arc.Int(saved);
	if (uint32_t(saved) != signature)
	{
		I_Error("A save's script fields for %s are not the loaded scripts'", obj->GetClass()->TypeName.GetChars());
	}
	for (const PField *field : fields) ArchiveValue(field->Type, (uint8_t *)obj + field->Offset, arc);
}

void ArchiveFieldAt(void *base, const PField *field, FieldArchive &arc)
{
	ArchiveValue(field->Type, (uint8_t *)base + field->Offset, arc);
}

void ListScriptFields(DObject *obj, FieldArchive &arc)
{
	TArray<const PField *> fields;
	ClassFields(obj->GetClass(), fields);
	for (const PField *field : fields)
	{
		arc.Field(field->SymbolName.GetChars());
		ArchiveValue(field->Type, (uint8_t *)obj + field->Offset, arc);
	}
}

} // namespace zs
