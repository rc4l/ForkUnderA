// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-handles/acshandles.h"

#include <cstddef>
#include <string>
#include <vector>

#include "actor.h"
#include "d_player.h"
#include "dthinker.h"
#include "farchive.h"
#include "g_level.h"
#include "g_shared/a_pickups.h"
#include "m_png.h"
#include "name.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "features/actor-sync/actorsync.h"
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/ghostactor.h"

// [Doruk-Aksoy] The SAVEVER from which actors save their handle slot.
static const int kHandleSaveVersion = 4533;
extern int SaveVersion;

namespace zx { namespace acshandles {

namespace detail {

// [Doruk-Aksoy] This machine's table: a server's for its scripts, a client's for its CLIENTSIDE ones.
HandleTable g_table;

} // namespace detail

namespace {

using detail::g_table;

const DWORD kChunkId = MAKE_ID('f', 'h', 'N', 'd');

// [Doruk-Aksoy] Whether this map already warned of an actor out of keys, and of a client's write to a synced one.
bool g_warnedFull = false;
bool g_warnedSynced = false;

// [Doruk-Aksoy] A key as a name number, 0 for none; looking up never adds a name.
int KeyOf(const char *key, bool create)
{
	if (key == NULL || *key == 0)
		return 0;
	return FName(key, !create).GetIndex();
}

int CurrentMap()
{
	return FName(level.MapName.GetChars()).GetIndex();
}

// [Doruk-Aksoy] A player's pawn and what it carries travel to the next map rather than staying with the hub map.
bool Travels(AActor *actor)
{
	if (actor->player != NULL && actor->player->mo == actor)
		return true;
	if (actor->IsKindOf(RUNTIME_CLASS(AInventory)))
	{
		AActor *owner = static_cast<AInventory *>(actor)->Owner;
		return owner != NULL && owner->player != NULL && owner->player->mo == owner;
	}
	return false;
}

// [Doruk-Aksoy] Every actor forgets its slot, so destroying it releases nothing of a table that is about to be replaced.
void ForgetSlots()
{
	TThinkerIterator<AActor> it;
	for (AActor *actor = it.Next(); actor != NULL; actor = it.Next())
		actor->fua_handleSlot = 0;
	// [Kaori-Chani] And every snapshot mirror, in STAT_INFO where that walk never looks, whose kept
	// slot the new table would give another actor.
	unsigned int id = 0;
	for (unsigned int k = 0; k < netsnapshot::MirrorCount(); ++k)
		if (AActor *mirror = netsnapshot::MirrorAt(k, id))
			mirror->fua_handleSlot = 0;
}

// [Doruk-Aksoy] A client's snapshot mirror only draws an actor, so its handle and data are the actor's it draws, null when the client holds none.
AActor *Holder(AActor *actor)
{
	// [Kaori-Chani] A mirror standing in for its actor, no legacy copy behind it, is named itself.
	const bool behind = actor != NULL && (actor->NetworkFlags & NETFL_MIRROR);
	if (behind && !netsnapshot::MirrorStandsIn(actor))
		return netsnapshot::ActorBehindMirror(actor);
	return actor;
}

// [Doruk-Aksoy] Gives an actor with no slot one, warning when the table had to make room or has none left.
void TakeSlot(AActor *actor, bool temporary)
{
	int released = 0;
	actor->fua_handleSlot = g_table.Acquire(actor, released, temporary);
	if (released != 0)
		Printf(TEXTCOLOR_ORANGE "ACS handles: the table is full, so hub map %s gave back its handles.\n", FName(ENamedName(released)).GetChars());
	if (actor->fua_handleSlot == 0)
		Printf(TEXTCOLOR_RED "ACS handles: no handle is left for %s.\n", actor->GetClass()->TypeName.GetChars());
}

} // namespace

int32_t HandleFor(AActor *actor)
{
	actor = Holder(actor);
	if (actor == NULL)
		return 0;
	if (actor->fua_handleSlot == 0)
		TakeSlot(actor, false);
	else
		KeepRef(actor);
	return g_table.HandleOf(actor->fua_handleSlot);
}

int32_t TempRefFor(AActor *actor)
{
	if (actor == NULL)
		return 0;
	if (actor->fua_handleSlot == 0)
		TakeSlot(actor, true);
	return ComputeRefOf(g_table.HandleOf(actor->fua_handleSlot));
}

void KeepRef(AActor *actor)
{
	// [Doruk-Aksoy] A routed copy whose reference lasts takes a NetID at its flush, as one spawned with FUA_NEWREF does.
	if (g_table.MakeLasting(actor->fua_handleSlot))
		netsnapshot::NoteSpawnRef(actor);
}

void EndTempRef(DThinker *thinker)
{
	if (!thinker->IsKindOf(RUNTIME_CLASS(AActor)))
		return;
	AActor *actor = static_cast<AActor *>(thinker);
	if (g_table.IsTemporary(actor->fua_handleSlot))
		ReleaseActor(actor);
}

void ReleaseActor(AActor *actor)
{
	if (actor->fua_handleSlot == 0)
		return;
	g_table.Release(actor->fua_handleSlot);
	actor->fua_handleSlot = 0;
}

void SerializeActor(FArchive &arc, AActor *actor)
{
	if (SaveVersion < kHandleSaveVersion)
	{
		if (arc.IsLoading())
			actor->fua_handleSlot = 0;
		return;
	}
	DWORD slot = actor->fua_handleSlot;
	arc << slot;
	if (arc.IsLoading())
	{
		actor->fua_handleSlot = (slot != 0 && g_table.Attach(slot, actor)) ? slot : 0;
		g_table.FindSyncMarks(actor->fua_handleSlot, actorsync::KeysOf(actor));
	}
}

void ParkLevel()
{
	const int map = CurrentMap();
	TThinkerIterator<AActor> it;
	for (AActor *actor = it.Next(); actor != NULL; actor = it.Next())
		if (actor->fua_handleSlot != 0 && !Travels(actor))
			g_table.Park(actor->fua_handleSlot, map);
}

void EnterLevel()
{
	g_table.Visit(CurrentMap());
	g_warnedFull = false;
	g_warnedSynced = false;
}

void ReleaseParked()
{
	g_table.ReleaseAllParked();
}

void ResetTable()
{
	ForgetSlots();
	g_table.Reset();
	// [Doruk-Aksoy] The server's synced keys outlive a client's table, so each mirror takes them again.
	netsnapshot::GiveMirrorsSyncKeys();
}

void WriteTable(FILE *file)
{
	TableState state = g_table.Save();
	std::vector<int> keys;
	std::vector<std::string> names;
	// [Doruk-Aksoy] Map and data keys alike are name numbers, saved as their names.
	const auto toIndex = [&](int name) {
		for (size_t i = 0; i < keys.size(); ++i)
			if (keys[i] == name)
				return int(i + 1);
		keys.push_back(name);
		names.push_back(FName(ENamedName(name)).GetChars());
		return int(keys.size());
	};
	ComputeRemapMaps(state, toIndex);
	ComputeRemapDataKeys(state, toIndex);
	const std::vector<uint8_t> chunk = ComputeEncodeTable(state, names);
	M_AppendPNGChunk(file, kChunkId, chunk.data(), DWORD(chunk.size()));
}

void ReadTable(PNGHandle *png)
{
	ForgetSlots();
	const unsigned int length = M_FindPNGChunk(png, kChunkId);
	if (length == 0)
	{
		g_table.Reset();
		return;
	}
	std::vector<uint8_t> chunk(length);
	const size_t read = fread(chunk.data(), 1, length, png->File->GetFile());
	png->File->ResetFilePtr();
	TableState state;
	std::vector<std::string> names;
	if (read != length || !ComputeDecodeTable(chunk.data(), chunk.size(), state, names))
	{
		Printf(TEXTCOLOR_ORANGE "ACS handles: the savegame's handle table is damaged, so no saved handle resolves.\n");
		g_table.Reset();
		return;
	}
	const auto toName = [&](int index) {
		return index >= 1 && size_t(index) <= names.size() ? FName(names[index - 1].c_str()).GetIndex() : 0;
	};
	ComputeRemapMaps(state, toName);
	ComputeRemapDataKeys(state, toName);
	g_table.Load(state);
}

void FinishLoad()
{
	g_table.ReleaseUnattached();
}

namespace {

// [Doruk-Aksoy] The slot an actor's data is kept in, 0 for none yet.
uint32_t DataSlot(AActor *actor)
{
	actor = Holder(actor);
	return actor != NULL ? actor->fua_handleSlot : 0;
}

// [Doruk-Aksoy] A client's copy of the server's actor, whose synced keys are the server's to change.
bool IsServersCopy(const AActor *actor)
{
	return (actor->NetworkFlags & NETFL_MIRROR) != 0;
}

// [Doruk-Aksoy] Whether a change to `key` is refused, being a client's to a synced key, warned of once a map.
bool RefusesSyncedChange(const AActor *actor, const actorsync::SyncKeys *keys, int key)
{
	if (!IsServersCopy(actor) || actorsync::ComputeSyncPlace(keys, key) < 0)
		return false;
	if (!g_warnedSynced)
		Printf(TEXTCOLOR_ORANGE "FUASYNC: \"%s\" is a synced key of %s, so only the server changes it.\n", FName(ENamedName(key)).GetChars(), actor->GetClass()->TypeName.GetChars());
	g_warnedSynced = true;
	return true;
}

// [Doruk-Aksoy] `keyText` spells the key in the full actor's warning, the name's own spelling when null.
bool SetData(AActor *actor, int key, int32_t value, const char *keyText)
{
	actor = Holder(actor);
	if (actor == NULL || key == 0 || HandleFor(actor) == 0)
		return false;
	const actorsync::SyncKeys *keys = actorsync::KeysOf(actor);
	if (RefusesSyncedChange(actor, keys, key))
		return false;
	const DataResult result = g_table.SetData(actor->fua_handleSlot, key, value, keys);
	if (result == kDataFull && !g_warnedFull)
	{
		Printf(TEXTCOLOR_ORANGE "fua_SetActorData: a %s already carries %u keys%s, so \"%s\" was not set.\n", actor->GetClass()->TypeName.GetChars(),
			unsigned(actorsync::ComputeLocalKeyRoom(keys, kMaxDataKeys)), keys != NULL ? " beside its synced ones" : "",
			keyText != NULL ? keyText : FName(ENamedName(key)).GetChars());
		g_warnedFull = true;
	}
	return result == kDataSet;
}

} // namespace

bool SetActorData(AActor *actor, const char *key, int32_t value)
{
	return SetData(actor, KeyOf(key, true), value, key);
}

int32_t GetActorData(AActor *actor, const char *key, int32_t fallback)
{
	return GetActorDataByName(actor, KeyOf(key, false), fallback);
}

bool HasActorData(AActor *actor, const char *key)
{
	return HasActorDataByName(actor, KeyOf(key, false));
}

void ClearActorData(AActor *actor, const char *key)
{
	// [Doruk-Aksoy] A key named but unknown clears nothing, where a left-out one clears every key.
	const int name = key == NULL ? 0 : KeyOf(key, false);
	if (key == NULL || name != 0)
		ClearActorDataByName(actor, name);
}

bool SetActorDataByName(AActor *actor, int key, int32_t value)
{
	return SetData(actor, key, value, NULL);
}

int32_t GetActorDataByName(AActor *actor, int key, int32_t fallback)
{
	int32_t value = fallback;
	g_table.GetData(DataSlot(actor), key, value);
	return value;
}

bool HasActorDataByName(AActor *actor, int key)
{
	int32_t value;
	return g_table.GetData(DataSlot(actor), key, value);
}

void ClearActorDataByName(AActor *actor, int key)
{
	actor = Holder(actor);
	if (actor == NULL || actor->fua_handleSlot == 0)
		return;
	const actorsync::SyncKeys *keys = actorsync::KeysOf(actor);
	if (key == 0 && keys != NULL && IsServersCopy(actor))
		g_table.ClearLocalData(actor->fua_handleSlot, *keys);
	else if (!RefusesSyncedChange(actor, keys, key))
		g_table.ClearData(actor->fua_handleSlot, key, keys);
}

namespace {

// [Doruk-Aksoy] features/actor-sync's store, which the snapshot reads a server's synced keys from and gives a client's to.
actorsync::SyncMarks TakeSyncMarks(AActor *actor)
{
	return g_table.TakeSyncMarks(actor->fua_handleSlot);
}

void ReadSyncKeys(AActor *actor, int32_t values[actorsync::kMaxSyncKeys])
{
	const actorsync::SyncKeys *keys = actorsync::KeysOf(actor);
	for (int i = 0; i < actorsync::kMaxSyncKeys; ++i)
	{
		values[i] = 0;
		if (keys != NULL && i < keys->count)
			g_table.GetData(actor->fua_handleSlot, keys->names[i], values[i]);
	}
}

void GiveSyncKeys(AActor *copy, uint8_t set, const int32_t values[actorsync::kMaxSyncKeys])
{
	AActor *actor = Holder(copy);
	const actorsync::SyncKeys *keys = actor != NULL ? actorsync::KeysOf(actor) : NULL;
	if (keys == NULL || (set != 0 && HandleFor(actor) == 0))
		return;
	for (int i = 0; i < keys->count; ++i)
	{
		if (set & (1u << i))
			g_table.SetData(actor->fua_handleSlot, keys->names[i], values[i], keys);
		else
			g_table.ClearData(actor->fua_handleSlot, keys->names[i], keys);
	}
}

const actorsync::Store kSyncStore = { TakeSyncMarks, ReadSyncKeys, GiveSyncKeys };
const bool g_storeSet = (actorsync::SetStore(&kSyncStore), true);

} // namespace

}} // namespace zx::acshandles

// [Doruk-Aksoy] How this machine's table stands, for tests: its slots by state.
DIAG_ONLY_CCMD(fua_handles)
{
	using namespace zx::acshandles;
	Printf("fua_handles: live %u parked %u free %u retired %u\n", unsigned(g_table.CountState(kSlotLive)), unsigned(g_table.CountState(kSlotParked)),
		unsigned(g_table.CountState(kSlotFree)), unsigned(g_table.CountState(kSlotRetired)));
}
