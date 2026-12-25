// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORREFS_SPAWNLIST_H
#define ZX_ACTORREFS_SPAWNLIST_H

#include <cstddef>
#include <vector>

#include "features/actor-refs/computation/actorrefs_compute.h"

class AActor;
class DObject;
class FArchive;

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] The actors a script's last spawning call made, for fua_LastSpawned: weak pointers, so none takes a handle until a script reads it.
class SpawnList
{
public:
	void Clear() { actors_.clear(); }
	void Note(AActor *actor) { if (actors_.size() < static_cast<size_t>(kLastSpawnedCap)) actors_.push_back(actor); }
	int Count() const { return static_cast<int>(actors_.size()); }

	// [Doruk-Aksoy] The actor at `slot`, null outside the list or once it is gone.
	AActor *At(int slot) const;

	// [Doruk-Aksoy] From the owning script's PropagateMark: drops destroyed actors so none dangles.
	void Mark();

	// [Doruk-Aksoy] From DLevelScript::Serialize, from SAVEVER 4582.
	void Serialize(FArchive &arc);

private:
	std::vector<AActor *> actors_;
};

// [Doruk-Aksoy] While a script's spawning call runs, its spawns go to its list, which the call first clears.
class SpawnScope
{
public:
	SpawnScope(SpawnList &list, DObject *owner);
	~SpawnScope();
	SpawnScope(const SpawnScope &) = delete;
	SpawnScope &operator=(const SpawnScope &) = delete;

private:
	SpawnList *prevList_;
	DObject *prevOwner_;
};

}} // namespace zx::actorrefs

#endif
