// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's C++ virtuals a script class overrides, which the engine's call sites check by a bit of the class.
#pragma once

#include <cstdint>

class DObject;
struct PClass;

namespace zs {

class VMFunction;
struct VMValue;
struct VMReturn;

// [rc4l] The engine virtuals a script class may override, one bit each in PClass::ScriptOverrides.
enum EScriptOverride : uint8_t
{
	SO_Tick = 1,
	SO_PostBeginPlay = 2,
	SO_BeginPlay = 4,
	SO_DamageMobj = 8,
};

// [rc4l] After a load builds: finds each engine virtual's slot and marks every script class that overrides one.
void FindScriptOverrides();

// [rc4l] Forgets the slots, as a restart frees the classes they were found in.
void ClearScriptOverrides();

// [rc4l] The function a class runs for the engine virtual, which its script override put in its virtual table.
VMFunction *ScriptOverride(const PClass *cls, EScriptOverride which);

// [rc4l] Calls a class's script override with its parameters, self first; a script abort ends the game, as on UZDoom.
void CallOverride(DObject *self, EScriptOverride which, VMValue *params, int count, VMReturn *ret, int numret);

// [rc4l] Calls the script override of a virtual that takes only self.
void RunOverride(DObject *self, EScriptOverride which);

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
