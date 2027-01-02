// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATE_METHODTABLE_H
#define ZX_DECORATE_METHODTABLE_H

#include <cstddef>

#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "m_fixed.h"
#include "features/decorate-methods/computation/actorchange_compute.h"
#include "features/decorate-methods/computation/methodsig_compute.h"

class AActor;
struct FState;
struct PClass;

namespace zx { namespace decoratemethods {

// [Kaori-Chani] An actor a method was given, a mirror at rest woken first.
AActor *AwakeActor(AActor *actor);

// [Doruk-Aksoy] A call's arguments, those it left out holding the declaration's defaults.
struct MethodArgs
{
	ExpVal v[kMaxMethodArgs];

	int Int(unsigned i) const { return v[i].GetInt(); }
	double Float(unsigned i) const { return v[i].GetFloat(); }
	bool Bool(unsigned i) const { return v[i].GetBool(); }
	FName Name(unsigned i) const { return v[i].GetName(); }
	FString String(unsigned i) const { return v[i].GetString(); }
	const PClass *Class(unsigned i) const { return v[i].GetClass(); }
	AActor *Actor(unsigned i) const { return AwakeActor(v[i].GetPointer<AActor>()); }
	// [Doruk-Aksoy] A sound's number, a default given as a number (-1, any sound) read as that number.
	int Sound(unsigned i) const { return v[i].Type == VAL_Sound ? int(v[i].GetSoundID()) : v[i].GetInt(); }
	// [Doruk-Aksoy] A colour's RGB, which GetInt reads as 0.
	int Color(unsigned i) const { return v[i].Type == VAL_Color ? v[i].Int : v[i].GetInt(); }
	// [Doruk-Aksoy] A state label: a state as given, else its text looked up among self's states.
	FState *State(AActor *self, unsigned i, bool exact = false) const;
};

// [Doruk-Aksoy] Map units as fixed_t, the full 64 bits FLOAT2FIXED's 32-bit path loses.
inline fixed_t ToFixed(double units) { return fixed_t::FromRaw(ComputeFixedRaw(units)); }

typedef ExpVal (*MethodBody)(AActor *self, const MethodArgs &a);

// [Doruk-Aksoy] One method: its declaration as UZDoom's .zs file writes it, and what it does.
struct MethodEntry
{
	const char *declaration;
	MethodBody body;
};

struct MethodTable
{
	const MethodEntry *entries;
	size_t count;
};

ExpVal IntResult(int v);
ExpVal BoolResult(bool v);
ExpVal FloatResult(double v);
ExpVal ObjectResult(const void *v);
ExpVal StateResult(FState *v);
ExpVal NameResult(FName v);
ExpVal StringResult(const char *v);
ExpVal ClassResult(const PClass *v);

// [Doruk-Aksoy] The groups, one file each.
extern const MethodTable kValueMethods;
extern const MethodTable kQueryMethods;
extern const MethodTable kInventoryMethods;
extern const MethodTable kActorMethods;
extern const MethodTable kSpawnMethods;
extern const MethodTable kActorDataMethods;

}} // namespace zx::decoratemethods

#endif // ZX_DECORATE_METHODTABLE_H
