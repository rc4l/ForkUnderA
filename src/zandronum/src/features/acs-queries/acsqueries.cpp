// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-queries/acsqueries.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <utility>
#include <vector>

#include "actor.h"
#include "d_player.h"
#include "dthinker.h"
#include "farchive.h"
#include "g_shared/a_pickups.h"
#include "m_bbox.h"
#include "m_fixed.h"
#include "m_png.h"
#include "name.h"
#include "p_local.h"
#include "c_console.h"
#include "thingdef/thingdef.h"
#include "features/acs-handles/acshandles.h"
#include "features/actor-refs/computation/actorindex_compute.h"
#include "features/actor-refs/computation/actorrefs_compute.h"
#include "features/net-snapshot/ghostactor.h"
#include "features/sticky/sticky.h"   // [MGOOOOOO] FQ_FUA_STUCKTO's host

// [Doruk-Aksoy] The SAVEVER from which scripts save their queries, and from which each query's total too.
static const int kQuerySaveVersion = 4540;
static const int kQueryTotalSaveVersion = 4579;
extern int SaveVersion;

namespace zx { namespace acsqueries {

namespace {

// [Doruk-Aksoy] The last id granted on this machine; ids never repeat within a game.
int32_t g_lastId = 0;

const DWORD kChunkId = MAKE_ID('f', 'q', 'I', 'd');

// [Doruk-Aksoy] Whether this map already warned of a script out of queries.
bool g_warnedFull = false;

const char *NameOf(int32_t name)
{
	return FName(ENamedName(name)).GetChars();
}

// [Doruk-Aksoy] A flag name with an optional class prefix, looked up for one class.
FFlagDef *FlagOf(const PClass *type, const char *flag)
{
	const char *dot = strchr(flag, '.');
	if (dot == NULL)
		return FindFlag(type, flag, NULL);
	return FindFlag(type, FString(flag, dot - flag), dot + 1);
}

// [Doruk-Aksoy] Whether any actor class has the flag: the actor, inventory, weapon and player pawn lists.
bool FlagExists(const char *flag)
{
	const PClass *types[] = { RUNTIME_CLASS(AActor), RUNTIME_CLASS(AInventory), RUNTIME_CLASS(AWeapon), RUNTIME_CLASS(APlayerPawn) };
	for (const PClass *type : types)
		if (FlagOf(type, flag) != NULL)
			return true;
	return false;
}

bool IsActorClass(const PClass *type)
{
	return type != NULL && type->IsDescendantOf(RUNTIME_CLASS(AActor));
}

bool OfClass(AActor *actor, const PClass *type, bool subclasses)
{
	return subclasses ? actor->IsKindOf(type) : actor->GetClass() == type;
}

// [Doruk-Aksoy] The candidates sorted and capped, kept as the query's results by handle.
int Keep(Query &q, std::vector<Candidate> &found)
{
	q.total = int32_t(found.size());
	ComputeQuerySort(found, q.sort, q.max);
	for (const Candidate &c : found)
		if (const int32_t h = acshandles::RefFor(const_cast<AActor *>(static_cast<const AActor *>(c.actor))))
			q.results.push_back(h);
	return int(q.results.size());
}

// [Doruk-Aksoy] An actor's origin in map units, and its distance from `centre` by the run's shape.
double DistanceOf(AActor *actor, const double centre[3], RangeShape shape)
{
	const double origin[3] = { FIXED2DBL(actor->x), FIXED2DBL(actor->y), FIXED2DBL(actor->z) };
	return ComputeQueryDistance(centre, origin, FIXED2DBL(actor->radius), FIXED2DBL(actor->height), shape);
}

// [Doruk-Aksoy] Whether an actor lies within `range` of `centre` by the run's shape.
bool InRange(AActor *actor, const double centre[3], RangeShape shape, double range)
{
	const double origin[3] = { FIXED2DBL(actor->x), FIXED2DBL(actor->y), FIXED2DBL(actor->z) };
	return ComputeQueryInRange(centre, origin, FIXED2DBL(actor->radius), FIXED2DBL(actor->height), shape, range);
}

// [Doruk-Aksoy] A search starting over: no results and no total.
void Restart(Query &q)
{
	q.results.clear();
	q.total = 0;
}

} // namespace

ActorFilters::ActorFilters(const std::vector<Filter> &f)
	: filters(f), order(ComputeQueryFilterOrder(f)), shape(ComputeQueryShape(f)), classes(f.size(), NULL), refs(f.size(), NULL), flags(f.size())
{
}

bool ActorFilters::Resolve()
{
	for (size_t i = 0; i < filters.size(); ++i)
	{
		const Filter &f = filters[i];
		if (f.kind == kFqClass || f.kind == kFqNotClass)
		{
			classes[i] = PClass::FindClass(FName(ENamedName(f.a)));
			if (!IsActorClass(classes[i]))
				classes[i] = NULL;
		}
		// [Doruk-Aksoy] features/actor-refs: a reference as FQ_TID resolves once here, a gone actor matching nothing.
		else if (f.kind == kFqTid && zx::actorrefs::ComputeIsRef(f.a))
			refs[i] = acshandles::ActorOf(f.a);
		else if (ComputeFilterArg(f.kind) == kArgHandle && (refs[i] = acshandles::ActorOf(f.a)) == NULL)
			return false;
	}
	return true;
}

// [Doruk-Aksoy] A client's snapshot mirror only draws the hidden copy scripts read, so no filter keeps it.
// [Kaori-Chani] A mirror standing in for its actor, no hidden copy behind it, is the actor kept.
bool ActorFilters::Matches(AActor *actor)
{
	const bool mirror = (actor->NetworkFlags & NETFL_MIRROR) != 0;
	if (mirror && !netsnapshot::MirrorStandsIn(actor))
		return false;
	return ComputeQueryMatch(filters, order,
		[&](const Filter &f) { return Test(size_t(&f - filters.data()), actor); });
}

bool ActorFilters::Test(size_t i, AActor *actor)
{
	const Filter &f = filters[i];
	switch (f.kind)
	{
	case kFqClass: return classes[i] != NULL && OfClass(actor, classes[i], f.b != 0);
	case kFqNotClass: return classes[i] == NULL || !OfClass(actor, classes[i], f.b != 0);
	case kFqAlive: return actor->health > 0;
	case kFqDead: return actor->health <= 0;
	case kFqMonster: return (actor->flags3 & MF3_ISMONSTER) != 0;
	case kFqPlayer: return actor->player != NULL && actor->player->mo == actor;
	case kFqMissile: return (actor->flags & MF_MISSILE) != 0;
	case kFqShootable: return (actor->flags & MF_SHOOTABLE) != 0;
	case kFqFlag:
	{
		FFlagDef *fd = Flag(i, actor->GetClass());
		return fd != NULL && (CheckActorFlag(actor, fd) != 0) == (f.b != 0);
	}
	case kFqTid: return zx::actorrefs::ComputeTidMatches(f.a, actor->tid, actor == refs[i]);
	case kFqFriendly: return refs[i]->IsFriend(actor);
	case kFqHostile: return refs[i]->IsHostile(actor);
	case kFqSight: return P_CheckSight(refs[i], actor);
	case kFqExclude: return actor != refs[i];
	case kFqFuaStuckTo: return sticky::HostOf(actor) == refs[i];
	case kFqIndex: return zx::actorrefs::ComputeIndexInRange(actor->fua_index, f.a, f.b);
	// [Doruk-Aksoy] An unset key reads back the fallback, which is never the value asked for.
	case kFqData: return acshandles::GetActorDataByName(actor, f.a, ~f.b) == f.b;
	case kFqHasData: return acshandles::HasActorDataByName(actor, f.a) == (f.b != 0);
	default: return true;
	}
}

// [Doruk-Aksoy] Filter i's flag for a class, looked up once per class it meets.
FFlagDef *ActorFilters::Flag(size_t i, const PClass *type)
{
	for (const auto &known : flags[i])
		if (known.first == type)
			return known.second;
	FFlagDef *fd = FlagOf(type, NameOf(filters[i].a));
	flags[i].push_back(std::make_pair(type, fd));
	return fd;
}

int32_t QueryCreate(ScriptQueries &queries)
{
	if (queries.Count() >= kMaxQueriesPerScript)
	{
		if (!g_warnedFull)
			Printf(TEXTCOLOR_ORANGE "fua_QueryCreate: a script already holds %u queries; free one with fua_QueryFree.\n", unsigned(kMaxQueriesPerScript));
		g_warnedFull = true;
		return 0;
	}
	const int32_t id = NextObjectId();
	queries.Create(id);
	return id;
}

void QueryFree(ScriptQueries &queries, int32_t id)
{
	queries.Free(id);
}

void QueryClear(ScriptQueries &queries, int32_t id, int kind)
{
	queries.Clear(id, kind);
}

// [Doruk-Aksoy] The filter fua_QueryFilter's arguments make, false for none; `known` whether its class, flag or handle exists.
static bool MakeFilter(int kind, int count, int32_t a, int32_t b, const char *name, Filter &f, bool &known)
{
	const ArgKind arg = ComputeFilterArg(kind);
	if (arg == kArgInvalid || count < ComputeFilterNeeds(kind))
		return false;
	f = Filter{ kind, arg == kArgNone ? 0 : a, count >= 2 ? b : ComputeFilterDefaultB(kind) };
	known = true;
	if (arg == kArgName)
	{
		if (name == NULL || *name == 0)
			return false;
		f.a = FName(name).GetIndex();
		known = FilterNameKnown(kind, name);
	}
	else if (arg == kArgHandle)
		known = acshandles::ActorOf(a) != NULL;
	return true;
}

bool QueryFilter(ScriptQueries &queries, int32_t id, int kind, int count, int32_t a, int32_t b, const char *name)
{
	Filter f;
	bool known;
	return MakeFilter(kind, count, a, b, name, f, known) && queries.AddFilter(id, f) && known;
}

bool HandleMatches(AActor *actor, int kind, int count, int32_t a, int32_t b, const char *name)
{
	Filter f;
	bool known;
	if (actor == NULL || !MakeFilter(kind, count, a, b, name, f, known))
		return false;
	ActorFilters filters(std::vector<Filter>{ f });
	return filters.Resolve() && filters.Matches(actor);
}

bool FilterNameKnown(int kind, const char *name)
{
	// [Doruk-Aksoy] Any name is a data key, whether or not an actor has it yet.
	if (kind == kFqData || kind == kFqHasData)
		return true;
	return kind == kFqFlag ? FlagExists(name) : IsActorClass(PClass::FindClass(FName(name)));
}

void QuerySort(ScriptQueries &queries, int32_t id, int mode, int32_t max)
{
	queries.SetSort(id, mode, max < 0 ? 0 : uint32_t(max));
}

int FindActors(ScriptQueries &queries, int32_t id, int32_t x, int32_t y, int32_t z, int32_t radius)
{
	Query *q = queries.Find(id);
	if (q == NULL)
		return 0;
	Restart(*q);
	ActorFilters run(q->filters);
	if (radius < 0 || !run.Resolve())
		return 0;
	const double centre[3] = { x / 65536.0, y / 65536.0, z / 65536.0 };
	const double range = radius / 65536.0;
	const fixed_t fx = x, fy = y, fr = radius;
	FBlockThingsIterator it(FBoundingBox(fx, fy, fr));
	std::vector<Candidate> found;
	while (AActor *actor = it.Next())
	{
		if (InRange(actor, centre, run.Shape(), range) && run.Matches(actor))
			found.push_back(Candidate{ actor, DistanceOf(actor, centre, run.Shape()), found.size() });
	}
	return Keep(*q, found);
}

int FindActorsOfClass(ScriptQueries &queries, int32_t id, const char *cls, bool subclasses, const int32_t *centre)
{
	Query *q = queries.Find(id);
	if (q == NULL)
		return 0;
	Restart(*q);
	const PClass *type = cls != NULL ? PClass::FindClass(cls) : NULL;
	ActorFilters run(q->filters);
	if (!IsActorClass(type) || !run.Resolve())
		return 0;
	const double from[3] = { centre ? centre[0] / 65536.0 : 0, centre ? centre[1] / 65536.0 : 0, centre ? centre[2] / 65536.0 : 0 };
	TThinkerIterator<AActor> it(type);
	std::vector<Candidate> found;
	const auto consider = [&](AActor *actor) {
		// [Doruk-Aksoy] Carried inventory isn't on the map.
		if ((actor->ObjectFlags & OF_EuthanizeMe) || !OfClass(actor, type, subclasses) ||
			(actor->IsKindOf(RUNTIME_CLASS(AInventory)) && static_cast<AInventory *>(actor)->Owner != NULL) || !run.Matches(actor))
			return;
		found.push_back(Candidate{ actor, centre ? DistanceOf(actor, from, run.Shape()) : 0.0, found.size() });
	};
	while (AActor *actor = it.Next())
		consider(actor);
	// [Kaori-Chani] A client's mirrors standing in for actors, in STAT_INFO, never walked above.
	unsigned int snapId = 0;
	for (unsigned int k = 0; k < netsnapshot::MirrorCount(); ++k)
		if (AActor *mirror = netsnapshot::StandingMirrorAt(k, snapId))
			consider(mirror);
	return Keep(*q, found);
}

int32_t FoundActor(const ScriptQueries &queries, int32_t id, int index)
{
	const Query *q = queries.Find(id);
	if (q == NULL || index < 0 || size_t(index) >= q->results.size())
		return 0;
	const int32_t h = q->results[index];
	return acshandles::ActorOf(h) != NULL ? h : 0;
}

int FoundCount(const ScriptQueries &queries, int32_t id)
{
	const Query *q = queries.Find(id);
	return q != NULL ? int(q->results.size()) : 0;
}

int FoundTotal(const ScriptQueries &queries, int32_t id)
{
	const Query *q = queries.Find(id);
	return q != NULL ? q->total : 0;
}

void SerializeScript(FArchive &arc, ScriptQueries &queries)
{
	if (SaveVersion < kQuerySaveVersion)
	{
		if (arc.IsLoading())
			queries.queries.clear();
		return;
	}
	std::vector<int32_t> names;
	std::vector<int32_t> flat;
	if (arc.IsStoring())
	{
		ScriptQueries saved = queries;
		ComputeRemapQueryNames(saved, [&](int32_t name) { return ComputeInternName(names, name); });
		flat = ComputeFlattenQueries(saved);
	}
	SerializeNamedRun(arc, names, flat);
	if (arc.IsStoring())
		return;
	if (!ComputeUnflattenQueries(flat.data(), flat.size(), queries, SaveVersion >= kQueryTotalSaveVersion))
	{
		Printf(TEXTCOLOR_ORANGE "ACS queries: a script's saved queries are damaged, so it starts with none.\n");
		queries.queries.clear();
		return;
	}
	ComputeRemapQueryNames(queries, [&](int32_t index) { return ComputeNameAt(names, index); });
	NoteObjectId(ComputeHighestId(queries));
}

int32_t NextObjectId()
{
	g_lastId = ComputeNextQueryId(g_lastId);
	return g_lastId;
}

void NoteObjectId(int32_t id)
{
	g_lastId = std::max(g_lastId, id);
}

void SerializeNamedRun(FArchive &arc, std::vector<int32_t> &names, std::vector<int32_t> &flat)
{
	DWORD count = DWORD(names.size());
	arc << count;
	names.resize(count);
	for (int32_t &name : names)
	{
		FName n = ENamedName(name);
		arc << n;
		name = n.GetIndex();
	}
	count = DWORD(flat.size());
	arc << count;
	flat.resize(count);
	for (int32_t &v : flat)
	{
		SDWORD word = v;
		arc << word;
		v = word;
	}
}

void WriteIds(FILE *file)
{
	const uint32_t id = uint32_t(g_lastId);
	const BYTE bytes[4] = { BYTE(id), BYTE(id >> 8), BYTE(id >> 16), BYTE(id >> 24) };
	M_AppendPNGChunk(file, kChunkId, bytes, 4);
}

void ReadIds(PNGHandle *png)
{
	BYTE bytes[4];
	if (M_FindPNGChunk(png, kChunkId) == 4 && fread(bytes, 1, 4, png->File->GetFile()) == 4)
		g_lastId = std::max(g_lastId, int32_t(uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24)));
	png->File->ResetFilePtr();
}

void ResetIds()
{
	g_lastId = 0;
}

void EnterLevel()
{
	g_warnedFull = false;
}

}} // namespace zx::acsqueries
