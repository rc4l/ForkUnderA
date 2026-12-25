// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-sync/actorsync.h"

#include <cstddef>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "actor.h"
#include "c_console.h"
#include "d_player.h"
#include "info.h"
#include "name.h"
#include "v_text.h"
#include "w_wad.h"

namespace zx { namespace actorsync {

namespace {

// [Doruk-Aksoy] The key lists the classes point at, one for each class that declares some.
std::deque<SyncKeys> g_lists;

const Store *g_store = NULL;

// [Doruk-Aksoy] Every block's keys by class, in the order the lumps name them.
typedef std::map<const PClass *, std::vector<int> > Declared;

Declared ReadLumps()
{
	Declared declared;
	int lump, last = 0;
	while ((lump = Wads.FindLump("FUASYNC", &last)) != -1)
	{
		const std::string file = Wads.GetLumpFullPath(lump).GetChars();
		FMemLump data = Wads.ReadLump(lump);
		const SyncLump parsed = ComputeParseSyncLump(static_cast<const char *>(data.GetMem()), size_t(Wads.LumpLength(lump)));
		for (const std::string &error : parsed.errors)
			Printf(TEXTCOLOR_ORANGE "FUASYNC: %s, %s\n", file.c_str(), error.c_str());
		for (const SyncBlock &block : parsed.blocks)
		{
			const PClass *type = PClass::FindClass(block.className.c_str());
			if (type == NULL || !type->IsDescendantOf(RUNTIME_CLASS(AActor)))
			{
				Printf(TEXTCOLOR_ORANGE "FUASYNC: %s, line %d: no actor class is named %s, so its keys are not synced\n", file.c_str(), block.line, block.className.c_str());
				continue;
			}
			std::vector<int> &keys = declared[type];
			for (const std::string &key : block.keys)
				keys.push_back(FName(key.c_str()).GetIndex());
		}
	}
	return declared;
}

// [Doruk-Aksoy] Gives a class its parent's keys and its own, its parent first.
class Resolver
{
public:
	explicit Resolver(const Declared &declared) : declared_(declared) {}

	const SyncKeys *KeysFor(const PClass *type)
	{
		const auto known = known_.find(type);
		if (known != known_.end())
			return known->second;
		const SyncKeys *inherited = type != RUNTIME_CLASS(AActor) ? KeysFor(type->ParentClass) : NULL;
		const SyncKeys *keys = inherited;
		const auto own = declared_.find(type);
		if (own != declared_.end())
		{
			g_lists.push_back(inherited != NULL ? *inherited : SyncKeys{});
			for (int left : ComputeAddSyncKeys(g_lists.back(), own->second))
				Printf(TEXTCOLOR_ORANGE "FUASYNC: %s has %d synced keys, the most a class carries, so %s is not synced\n", type->TypeName.GetChars(), kMaxSyncKeys, FName(ENamedName(left)).GetChars());
			keys = &g_lists.back();
		}
		known_[type] = keys;
		return keys;
	}

private:
	const Declared &declared_;
	std::map<const PClass *, const SyncKeys *> known_;
};

// [Doruk-Aksoy] What a class with keys gets of them, its network flags cleared where they would leave it no NetID; `quiet` where its parent was warned of already.
const SyncKeys *Settle(const PClass *type, const SyncKeys *keys, bool quiet)
{
	AActor *defaults = GetDefaultByType(type);
	const char *name = type->TypeName.GetChars();
	switch (ComputeSyncClassKind(type->IsDescendantOf(RUNTIME_CLASS(APlayerPawn)), (defaults->NetworkFlags & NETFL_SERVERSIDEONLY) != 0,
		(defaults->NetworkFlags & NETFL_CLIENTSIDEONLY) != 0, (defaults->NetworkFlags & NETFL_NONETID) != 0))
	{
	case kSyncsNoPlayer:
		if (!quiet)
			Printf(TEXTCOLOR_ORANGE "FUASYNC: %s is a player class, whose keys are not synced\n", name);
		return NULL;
	case kSyncsNoCopy:
		if (!quiet)
			Printf(TEXTCOLOR_ORANGE "FUASYNC: %s is +SERVERSIDEONLY, so no client has a copy to sync its keys to\n", name);
		return NULL;
	case kSyncsOnceNetworked:
		if (!quiet)
			Printf(TEXTCOLOR_ORANGE "FUASYNC: %s has synced keys, so it is networked despite its +CLIENTSIDEONLY or +NONETID\n", name);
		defaults->NetworkFlags &= ~(NETFL_CLIENTSIDEONLY | NETFL_NONETID);
		return keys;
	default:
		return keys;
	}
}

} // namespace

void LoadDeclarations()
{
	const Declared declared = ReadLumps();
	// [Doruk-Aksoy] A restart into other files leaves no class with the last ones' keys.
	const bool had = !g_lists.empty();
	g_lists.clear();
	if (declared.empty() && !had)
		return;
	Resolver resolver(declared);
	struct Found { const PClass *type; const SyncKeys *keys; DWORD flags; };
	std::vector<Found> found;
	for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
	{
		const PClass *type = PClass::m_Types[i];
		if (type->ActorInfo == NULL || !type->IsDescendantOf(RUNTIME_CLASS(AActor)))
			continue;
		type->ActorInfo->FuaSyncKeys = NULL;
		if (const SyncKeys *keys = resolver.KeysFor(type))
			found.push_back(Found{ type, keys, DWORD(GetDefaultByType(type)->NetworkFlags) });
	}
	// [Doruk-Aksoy] A class is warned of when it's the first of its line with these keys, or its parent's flags differ.
	std::map<const PClass *, DWORD> flagsOf;
	for (const Found &f : found)
		flagsOf[f.type] = f.flags;
	for (const Found &f : found)
	{
		const auto parent = flagsOf.find(f.type->ParentClass);
		const bool playerParent = f.type->ParentClass != NULL && f.type->ParentClass->IsDescendantOf(RUNTIME_CLASS(APlayerPawn));
		const bool player = f.type->IsDescendantOf(RUNTIME_CLASS(APlayerPawn));
		const DWORD kinds = NETFL_SERVERSIDEONLY | NETFL_CLIENTSIDEONLY | NETFL_NONETID;
		const bool quiet = parent != flagsOf.end() && player == playerParent && (player || ((parent->second ^ f.flags) & kinds) == 0);
		f.type->ActorInfo->FuaSyncKeys = Settle(f.type, f.keys, quiet);
	}
}

const SyncKeys *KeysOf(const AActor *actor)
{
	const FActorInfo *info = actor->GetClass()->ActorInfo;
	return info != NULL ? info->FuaSyncKeys : NULL;
}

void SetStore(const Store *store)
{
	g_store = store;
}

const Store *GetStore()
{
	return g_store;
}

}} // namespace zx::actorsync
