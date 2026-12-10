// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/standins.h"

#include <new>

#include "features/zscript/backend/codegen.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/compat/printf.h"
#include "features/zscript/computation/shadowstorage_compute.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/vm/vmintern.h"

namespace zs {

namespace {

struct StubInfo
{
	WarnKind Kind;
	bool Warned;
};

struct ShadowGlobal
{
	PField *Field;
	PType *Type;
	void *Storage;
	size_t Align;
	TArray<FTypeAndOffset> Specials;	// the strings, arrays and maps inside it, constructed and so destroyed
};

TMap<const VMFunction *, StubInfo> Stubs;

// [rc4l] The natives MakeNativeCall made, script functions to the VM.
TMap<const VMFunction *, bool> NativeCalls;
TArray<FString> LibraryStubNames;
TMap<const PContainerType *, bool> StandIns;
TMap<const PField *, FString> ShadowFields;
TMap<const PField *, FString> MissingFields;
TArray<ShadowGlobal> ShadowGlobals;

// [rc4l] What a stand-in native array view points at: an array with nothing in it.
TArray<void *> EmptyArrayView;

// [rc4l] A body of one no-op, so whatever looks at a stub's code finds a function that is neither empty nor a constant return.
VMOP StubCode = {};

// [rc4l] An empty value of the type the caller expects back.
void ClearReturn(const VMReturn &r)
{
	switch (r.RegType & REGT_TYPE)
	{
	case REGT_INT:
		*static_cast<int *>(r.Location) = 0;
		break;
	case REGT_FLOAT:
	{
		const int count = (r.RegType & REGT_MULTIREG4) ? 4 : (r.RegType & REGT_MULTIREG3) ? 3 : (r.RegType & REGT_MULTIREG2) ? 2 : 1;
		for (int i = 0; i < count; i++) static_cast<double *>(r.Location)[i] = 0;
		break;
	}
	case REGT_STRING:
		*static_cast<FString *>(r.Location) = "";
		break;
	default:
		*static_cast<void **>(r.Location) = nullptr;
		break;
	}
}

// [rc4l] Every stub's call: a warning the first time, coloured by how much skipping it can change, then empty results.
int StubCall(VMFunction *func, VMValue *, int, VMReturn *ret, int numret)
{
	StubInfo *info = Stubs.CheckKey(func);
	if (info != nullptr && !info->Warned)
	{
		info->Warned = true;
		const char *colour = info->Kind == WarnKind::StubCosmetic ? "" : info->Kind == WarnKind::Refused ? TEXTCOLOR_ORANGE : TEXTCOLOR_RED;
		Printf("%s%s\n", colour, ComputeStubMessage(info->Kind, func->PrintableName).c_str());
	}
	for (int i = 0; i < numret; i++) ClearReturn(ret[i]);
	return numret;
}

void BecomeStub(VMScriptFunction *func, WarnKind kind)
{
	func->Code = &StubCode;
	func->CodeSize = 1;
	func->ScriptCall = &StubCall;
	Stubs[func] = { kind, false };
}

FString Place(const FScriptPosition &where)
{
	return ComputeWarningPlace(where.FileName.GetChars(), where.ScriptLine).c_str();
}

} // namespace

int ContainerOf(const FCompileContext &ctx)
{
	return ctx.Lump < 0 ? -1 : fileSystem.GetFileContainer(ctx.Lump);
}

VMFunction *MakeNativeStub(PContainerType *owner, const char *name, NativeStatus status)
{
	auto func = new VMScriptFunction(name);
	func->QualifiedName = func->PrintableName = ClassDataAllocator.Strdup(FStringf("%s.%s", owner->TypeName.GetChars(), name).GetChars());
	BecomeStub(func, status == NativeStatus::Refused ? WarnKind::Refused : status == NativeStatus::StubCosmetic ? WarnKind::StubCosmetic : WarnKind::StubGameplay);
	return func;
}

VMFunction *MakeNativeCall(PContainerType *owner, FName name, int (*call)(VMFunction *, VMValue *, int, VMReturn *, int))
{
	auto func = new VMScriptFunction(name);
	func->QualifiedName = func->PrintableName = ClassDataAllocator.Strdup(FStringf("%s.%s", owner->TypeName.GetChars(), name.GetChars()).GetChars());
	func->Code = &StubCode;
	func->CodeSize = 1;
	func->ScriptCall = call;
	NativeCalls[func] = true;
	return func;
}

bool IsNativeCall(const VMFunction *func)
{
	return NativeCalls.CheckKey(func) != nullptr;
}

void MakeBodyStub(VMScriptFunction *func, int container, const FScriptPosition &where)
{
	BecomeStub(func, WarnKind::Body);
	AddLoadWarning(container, WarnKind::Body, func->PrintableName, Place(where));
}

void MakeLibraryStub(VMScriptFunction *func)
{
	BecomeStub(func, WarnKind::StubGameplay);
	LibraryStubNames.Push(func->QualifiedName);
}

const TArray<FString> &LibraryStubs()
{
	return LibraryStubNames;
}

bool IsStub(const VMFunction *func, WarnKind *kind)
{
	const StubInfo *info = Stubs.CheckKey(func);
	if (info != nullptr && kind != nullptr) *kind = info->Kind;
	return info != nullptr;
}

void NoteStubCall(const VMFunction *callee, FCompileContext &ctx, const FScriptPosition &where)
{
	WarnKind kind;
	if (!IsStub(callee, &kind) || kind == WarnKind::Body) return;
	AddLoadWarning(ContainerOf(ctx), kind, callee->QualifiedName, Place(where));
}

int StubSafeFlags(const VMFunction *impl, int flags)
{
	return IsStub(impl) || IsNativeCall(impl) ? flags & ~VARF_Native : flags;
}

void MarkStandIn(PContainerType *type)
{
	StandIns[type] = true;
}

bool IsStandIn(PContainerType *type)
{
	if (StandIns.CheckKey(type) != nullptr) return true;
	return type->isStruct() && !HasExportedFields(type);
}

void MakeShadowGlobal(PField *field)
{
	ShadowGlobal &g = ShadowGlobals[ShadowGlobals.Reserve(1)];
	g.Field = field;
	g.Type = field->Type;
	g.Storage = nullptr;
	MarkShadowField(field, nullptr);
}

void PlaceShadowGlobals()
{
	for (auto &g : ShadowGlobals)
	{
		if (g.Storage != nullptr) continue;
		const ShadowStorage shape = ComputeShadowStorage(g.Type->Size, g.Type->Align);
		g.Align = shape.Align;
		g.Storage = ::operator new(shape.Size, std::align_val_t(shape.Align));
		memset(g.Storage, 0, shape.Size);
		if (shape.EmptyArrayView) *static_cast<void **>(g.Storage) = &EmptyArrayView;
		else g.Type->SetDefaultValue(g.Storage, 0, &g.Specials);
		g.Field->Offset = size_t(g.Storage);
	}
}

void MarkShadowField(PField *field, PContainerType *owner)
{
	ShadowFields[field] = owner == nullptr ? FString(field->SymbolName.GetChars()) : FStringf("%s.%s", owner->TypeName.GetChars(), field->SymbolName.GetChars());
}

void MarkMissingField(PField *field, PContainerType *owner)
{
	MissingFields[field] = FStringf("%s.%s", owner->TypeName.GetChars(), field->SymbolName.GetChars());
}

bool IsMissingField(const PField *field)
{
	return MissingFields.CheckKey(field) != nullptr;
}

FString MissingFieldName(const PField *field)
{
	const FString *name = MissingFields.CheckKey(field);
	return name != nullptr ? *name : FString();
}

void NoteShadowAccess(const PField *field, FCompileContext &ctx, const FScriptPosition &where)
{
	const FString *name = ShadowFields.CheckKey(field);
	if (name != nullptr) AddLoadWarning(ContainerOf(ctx), WarnKind::Shadow, *name, Place(where));
}

void NoteGlobalRead(const PField *field, FCompileContext &ctx, const FScriptPosition &where)
{
	static const FName consoleplayer("consoleplayer");
	if (field->SymbolName != consoleplayer || ctx.Function == nullptr || ctx.Function->Variants.Size() == 0) return;
	if (FScopeBarrier::SideFromFlags(ctx.Function->Variants[0].Flags) == FScopeBarrier::Side_UI) return;
	AddLoadWarning(ContainerOf(ctx), WarnKind::ConsolePlayer, ctx.Function->SymbolName.GetChars(), Place(where));
}

void NoteStandInParent(PClass *cls, int container, const FString &file, int line)
{
	for (PClass *p = cls->ParentClass; p != nullptr; p = p->ParentClass)
	{
		if (p->VMType != nullptr && IsStandIn(p->VMType))
		{
			AddLoadWarning(container, WarnKind::StandIn, FStringf("%s extends %s", cls->TypeName.GetChars(), p->TypeName.GetChars()), ComputeWarningPlace(file.GetChars(), line).c_str());
			return;
		}
	}
}

void ClearStandIns()
{
	for (const auto &g : ShadowGlobals)
	{
		if (g.Storage == nullptr) continue;
		for (const auto &s : g.Specials) s.first->DestroyValue(static_cast<uint8_t *>(g.Storage) + s.second);
		::operator delete(g.Storage, std::align_val_t(g.Align));
	}
	ShadowGlobals.Clear();
	Stubs.Clear();
	NativeCalls.Clear();
	LibraryStubNames.Clear();
	StandIns.Clear();
	ShadowFields.Clear();
	MissingFields.Clear();
}

} // namespace zs
