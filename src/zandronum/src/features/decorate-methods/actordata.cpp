// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] FUA's own methods: features/acs-handles' actor data, each key a name resolved when DECORATE loads.

#include <chrono>
#include <cstdlib>
#include <vector>

#include "actor.h"
#include "actorptrselect.h"
#include "a_pickups.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "network.h"
#include "thingdef/thingdef.h"
#include "features/acs-handles/acshandles.h"
#include "features/decorate-methods/methodtable.h"
#include "features/decorate-methods/computation/methods_compute.h"
#include "features/handoff/gamethread.h"

namespace zx { namespace decoratemethods {

namespace {

// [Doruk-Aksoy] Reads run on every side, each reading its own machine's store.
ExpVal GetActorData(AActor *self, const MethodArgs &a)
{
	return IntResult(acshandles::GetActorDataByName(COPY_AAPTR(self, a.Int(2)), a.Name(0).GetIndex(), a.Int(1)));
}

ExpVal HasActorData(AActor *self, const MethodArgs &a)
{
	return BoolResult(acshandles::HasActorDataByName(COPY_AAPTR(self, a.Int(1)), a.Name(0).GetIndex()));
}

// [Doruk-Aksoy] Writes run where the inventory methods do and send nothing, so a monster's state online writes on the server alone.
ExpVal SetActorData(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		acshandles::SetActorDataByName(COPY_AAPTR(self, a.Int(2)), a.Name(0).GetIndex(), a.Int(1));
	return IntResult(0);
}

ExpVal ClearActorData(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		acshandles::ClearActorDataByName(COPY_AAPTR(self, a.Int(1)), a.Name(0).GetIndex());
	return IntResult(0);
}

const MethodEntry kEntries[] = {
	{ "int fua_GetActorData(name key, int fallback = 0, int ptr = AAPTR_DEFAULT)", GetActorData },
	{ "bool fua_HasActorData(name key, int ptr = AAPTR_DEFAULT)", HasActorData },
	{ "void fua_SetActorData(name key, int value, int ptr = AAPTR_DEFAULT)", SetActorData },
	{ "void fua_ClearActorData(name key = 'None', int ptr = AAPTR_DEFAULT)", ClearActorData },
};

// [Doruk-Aksoy] The bench's arguments: a key, then a number and a pointer, as the methods read them.
MethodArgs ArgsOf(FName key, int number)
{
	MethodArgs a;
	a.v[0] = NameResult(key);
	a.v[1] = IntResult(number);
	a.v[2] = IntResult(AAPTR_DEFAULT);
	return a;
}

template <class Call>
double NsPerCall(int calls, Call call)
{
	const auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < calls; ++i)
		call(i);
	return ComputeNsPerCall(std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count(), calls);
}

// [Doruk-Aksoy] Plain items the bench's monster carries, at most 20 of them.
const char *const kBenchItems[] = { "Clip", "Shell", "RocketAmmo", "Cell", "RedCard", "BlueCard", "YellowCard", "RedSkull", "BlueSkull", "YellowSkull",
	"GoldWandAmmo", "CrossbowAmmo", "BlasterAmmo", "SkullRodAmmo", "PhoenixRodAmmo", "MaceAmmo", "Mana1", "Mana2", "KeyGreen", "KeyBlue" };
const int kBenchKeys = 8;
const int kBenchFreshActors = 20000;

// [Doruk-Aksoy] fua_actordata_bench [calls]: each method body's nanoseconds a call on a monster holding 20 items and 8 keys, beside A_JumpIfInventory's find.
void RunActorDataBench(int calls)
{
	const PClass *imp = PClass::FindClass("DoomImp");
	AActor *monster = Spawn(imp != NULL ? imp : RUNTIME_CLASS(AActor), 0, 0, 0, NO_REPLACE);
	monster->ClearCounters();
	int items = 0;
	for (const char *name : kBenchItems)
	{
		const PClass *type = PClass::FindClass(name);
		if (type != NULL && type->IsDescendantOf(RUNTIME_CLASS(AInventory)) && monster->GiveInventoryType(type) != NULL)
			++items;
	}
	// [Doruk-Aksoy] A new item goes first, so the last one held is the first given.
	AInventory *last = monster->Inventory;
	while (last != NULL && last->Inventory != NULL)
		last = last->Inventory;
	const PClass *lastType = last != NULL ? last->GetClass() : NULL;

	std::vector<FName> keys;
	for (int i = 1; i <= kBenchKeys; ++i)
	{
		FString name;
		name.Format("fua_bench_k%d", i);
		keys.push_back(FName(name.GetChars()));
		acshandles::SetActorDataByName(monster, keys.back().GetIndex(), i);
	}

	volatile int sink = 0;
	const MethodArgs firstKey = ArgsOf(keys.front(), 0), eighthKey = ArgsOf(keys.back(), 0), write = ArgsOf(keys.front(), 1);
	const double readFirst = NsPerCall(calls, [&](int) { sink = sink + GetActorData(monster, firstKey).Int; });
	const double readEighth = NsPerCall(calls, [&](int) { sink = sink + GetActorData(monster, eighthKey).Int; });
	const double findLast = NsPerCall(calls, [&](int) {
		AActor *owner = COPY_AAPTR(monster, AAPTR_DEFAULT);
		const AInventory *item = owner->FindInventory(lastType);
		sink = sink + (item != NULL && item->Amount >= 1);
	});
	const double laterWrite = NsPerCall(calls, [&](int) { SetActorData(monster, write); });

	// [Doruk-Aksoy] The first write on an actor grants its slot and the first key's storage.
	const int fresh = calls < kBenchFreshActors ? calls : kBenchFreshActors;
	const PClass *spot = PClass::FindClass("MapSpot");
	std::vector<AActor *> spawned;
	for (int i = 0; i < fresh; ++i)
		spawned.push_back(Spawn(spot != NULL ? spot : RUNTIME_CLASS(AActor), 0, 0, 0, NO_REPLACE));
	const double firstWrite = NsPerCall(fresh, [&](int i) { SetActorData(spawned[i], write); });
	for (AActor *actor : spawned)
		actor->Destroy();
	monster->Destroy();

	Printf("fua_actordata_bench: %d calls on a monster holding %d items and %d keys, ns a call\n", calls, items, kBenchKeys);
	Printf("  fua_GetActorData, 1st key        %8.2f\n", readFirst);
	Printf("  fua_GetActorData, 8th key        %8.2f\n", readEighth);
	Printf("  A_JumpIfInventory's find         %8.2f  (%s, the last item held)\n", findLast, lastType != NULL ? lastType->TypeName.GetChars() : "none");
	Printf("  fua_SetActorData, later writes   %8.2f\n", laterWrite);
	Printf("  fua_SetActorData, first write    %8.2f  (%d fresh actors)\n", firstWrite, fresh);
}

} // namespace

const MethodTable kActorDataMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods

DIAG_ONLY_CCMD(fua_actordata_bench)
{
	if (gamestate != GS_LEVEL || NETWORK_GetState() != NETSTATE_SINGLE)
	{
		Printf("fua_actordata_bench: start a single-player map first.\n");
		return;
	}
	// [Doruk-Aksoy] The bench spawns and removes actors, so no tic may run beside it.
	zx::handoff::FinishTicInFlight();
	const int calls = argv.argc() > 1 ? atoi(argv[1]) : 1000000;
	zx::decoratemethods::RunActorDataBench(calls > 0 ? calls : 1000000);
}
