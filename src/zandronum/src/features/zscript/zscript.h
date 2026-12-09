// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the engine calls in the ZScript feature: loading mods' scripts, running a script class's overrides, saving its fields and unloading.
#pragma once

#include <cstdint>

class AActor;
class DObject;
class FArchive;
class FName;

namespace zs {

// [rc4l] Whether a file past the engine's has a ZSCRIPT lump.
bool HasModScripts();

// [rc4l] From LoadActors between the engine's DECORATE and the mods': when a mod has a ZSCRIPT lump, loads the library and every mod's scripts, skipping those that fail.
void LoadModScripts();

// [rc4l] From LoadActors after the mods' DECORATE: builds the scripts' functions, which may name DECORATE's classes, as UZDoom builds them after its DECORATE.
void BuildModScripts();

// [rc4l] Frees everything a load made but its classes, which PClass::ClearRuntimeData frees on a restart; does nothing when nothing is loaded.
void UnloadScripts();

// [rc4l] Writes or reads the object's script fields after its user variables, only for a class that has any, so other objects' saves keep their bytes.
void ArchiveScriptFields(DObject *obj, FArchive &arc);

// [rc4l] The engine virtuals a script class may override, one bit each in PClass::ScriptOverrides.
enum EScriptOverride : uint8_t
{
	SO_Tick = 1,
	SO_PostBeginPlay = 2,
	SO_BeginPlay = 4,
	SO_DamageMobj = 8,
};

// [rc4l] Calls the script override of a virtual that takes only self.
void RunOverride(DObject *self, EScriptOverride which);

// [rc4l] Runs a script class's DamageMobj override, which the engine's damage calls in place of its own.
int CallDamageMobj(AActor *target, AActor *inflictor, AActor *source, int damage, FName mod, int flags);

// [rc4l] Runs a thinker's virtual, its class's script override when it has one, else the C++ one.
template<class T> inline void CallTick(T *self)
{
	if (self->GetClass()->ScriptOverrides & SO_Tick) RunOverride(self, SO_Tick);
	else self->Tick();
}

template<class T> inline void CallPostBeginPlay(T *self)
{
	if (self->GetClass()->ScriptOverrides & SO_PostBeginPlay) RunOverride(self, SO_PostBeginPlay);
	else self->PostBeginPlay();
}

template<class T> inline void CallBeginPlay(T *self)
{
	if (self->GetClass()->ScriptOverrides & SO_BeginPlay) RunOverride(self, SO_BeginPlay);
	else self->BeginPlay();
}

} // namespace zs
