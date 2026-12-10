// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What FUA's library keeps for the parts of UZDoom's API FUA lacks: stub functions, stand-in types, and storage for globals the engine ignores.
#pragma once

#include "features/zscript/computation/loadreport_compute.h"
#include "features/zscript/computation/nativestatus_compute.h"
#include "tarray.h"
#include "zstring.h"

struct PClass;
class FString;

namespace zs {

class VMFunction;
class VMScriptFunction;
struct VMValue;
struct VMReturn;
class PContainerType;
class PField;
class PType;
struct FCompileContext;
struct FScriptPosition;

// [rc4l] The mod's container a compile context's code comes from, or -1 for code outside any lump.
int ContainerOf(const FCompileContext &ctx);

// [rc4l] A stub for a library native that is not bound, which warns the first time it runs and returns empty values.
VMFunction *MakeNativeStub(PContainerType *owner, const char *name, NativeStatus status);

// [rc4l] A library native that runs call with itself, as a stub runs, for a binding that needs to know which native it is.
VMFunction *MakeNativeCall(PContainerType *owner, FName name, int (*call)(VMFunction *, VMValue *, int, VMReturn *, int));

// [rc4l] Whether MakeNativeCall made a function, which runs the engine's code as a native does.
bool IsNativeCall(const VMFunction *func);

// [rc4l] Turns a compiled function into a stub that warns the first time it runs, for a body that failed to compile.
void MakeBodyStub(VMScriptFunction *func, int container, const FScriptPosition &where);

// [rc4l] Turns a library function whose body uses what FUA lacks into a stub that warns when a mod's code calls it.
void MakeLibraryStub(VMScriptFunction *func);

// [rc4l] The library functions the last load made stubs, by qualified name.
const TArray<FString> &LibraryStubs();

// [rc4l] Whether a function is a stub, and if so its kind.
bool IsStub(const VMFunction *func, WarnKind *kind = nullptr);

// [rc4l] Records a load warning when a mod's code calls a stub.
void NoteStubCall(const VMFunction *callee, FCompileContext &ctx, const FScriptPosition &where);

// [rc4l] Marks a native class FUA lacks, which the library declares as a script class the engine never creates.
void MarkStandIn(PContainerType *type);

// [rc4l] Whether a type is one FUA lacks: a class marked so, or a struct FUA exports no field of.
bool IsStandIn(PContainerType *type);

// [rc4l] Gives a native global FUA does not export storage of its own, placed once every type's size is known.
void MakeShadowGlobal(PField *field);

// [rc4l] Places the globals' storage, each set to its type's empty value and freed at teardown; their fields' offsets become its address.
void PlaceShadowGlobals();

// [rc4l] Marks a field the engine ignores, a stand-in type's or a global with storage of its own, by its owner (null for a global).
void MarkShadowField(PField *field, PContainerType *owner);

// [rc4l] Marks an engine class's field FUA does not export yet, which code may not use.
void MarkMissingField(PField *field, PContainerType *owner);

// [rc4l] Whether a field is one FUA does not export yet, and its owner-qualified name.
bool IsMissingField(const PField *field);
FString MissingFieldName(const PField *field);

// [rc4l] Records a load warning when a mod's code reads or writes a field the engine ignores.
void NoteShadowAccess(const PField *field, FCompileContext &ctx, const FScriptPosition &where);

// [rc4l] Warns when a mod's play or clearscope code reads consoleplayer, which a server answers with its lowest player.
void NoteGlobalRead(const PField *field, FCompileContext &ctx, const FScriptPosition &where);

// [rc4l] The flags a function's VM object carries: the VM calls an object with VARF_Native as native code, so a stub or a MakeNativeCall native leaves it out.
int StubSafeFlags(const VMFunction *impl, int flags);

// [rc4l] Records a load warning when a mod's class descends from a class FUA lacks, whose hooks never run.
void NoteStandInParent(PClass *cls, int container, const FString &file, int line);

// [rc4l] Forgets every stub, stand-in and shadow field, and frees the globals' storage, when the scripts are torn down.
void ClearStandIns();

} // namespace zs
