// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSQUERIES_H
#define ZX_ACSQUERIES_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "features/acs-queries/computation/queries_compute.h"

class AActor;
class FArchive;
class PClass;
struct FFlagDef;
struct PNGHandle;

namespace zx { namespace acsqueries {

// [Doruk-Aksoy] Tests actors against FQ_ filters: classes and handles looked up once, each actor then tested in cost order; queries and trace rules share it.
class ActorFilters
{
public:
	explicit ActorFilters(const std::vector<Filter> &filters);

	// [Doruk-Aksoy] False when a handle filter's actor is gone, so nothing can match.
	bool Resolve();
	bool Matches(AActor *actor);
	RangeShape Shape() const { return shape; }

private:
	bool Test(size_t i, AActor *actor);
	FFlagDef *Flag(size_t i, const PClass *type);

	std::vector<Filter> filters;
	std::vector<size_t> order;
	RangeShape shape;
	std::vector<const PClass *> classes;
	std::vector<AActor *> refs;
	std::vector<std::vector<std::pair<const PClass *, FFlagDef *>>> flags;
};

// [Doruk-Aksoy] fua_QueryCreate: a new query of the calling script, 0 when it already holds 16 (warned once a map).
int32_t QueryCreate(ScriptQueries &queries);
void QueryFree(ScriptQueries &queries, int32_t id);
void QueryClear(ScriptQueries &queries, int32_t id, int kind);

// [Doruk-Aksoy] Whether a class or flag filter's name names a class or flag; a data key always does.
bool FilterNameKnown(int kind, const char *name);

// [Doruk-Aksoy] fua_QueryFilter with `count` arguments after its kind, `name` the first one's string for class and flag filters.
bool QueryFilter(ScriptQueries &queries, int32_t id, int kind, int count, int32_t a, int32_t b, const char *name);

// [Doruk-Aksoy] fua_HandleMatches: whether one actor passes one FQ_ filter, made from the same arguments; false for no actor or a bad filter.
bool HandleMatches(AActor *actor, int kind, int count, int32_t a, int32_t b, const char *name);
void QuerySort(ScriptQueries &queries, int32_t id, int mode, int32_t max);

// [Doruk-Aksoy] fua_FindActors: the blockmap's actors in range of an ACS fixed-point centre, the query's results replaced; returns their count.
int FindActors(ScriptQueries &queries, int32_t id, int32_t x, int32_t y, int32_t z, int32_t radius);

// [Doruk-Aksoy] fua_FindActorsOfClass: every actor of the class on the map, sorted from the centre when one is given.
int FindActorsOfClass(ScriptQueries &queries, int32_t id, const char *cls, bool subclasses, const int32_t *centre);

// [Doruk-Aksoy] fua_FoundActor: the i-th result's handle, 0 once its actor is gone; fua_FoundCount: how many results; fua_FoundTotal: how many matched before the cap.
int32_t FoundActor(const ScriptQueries &queries, int32_t id, int index);
int FoundCount(const ScriptQueries &queries, int32_t id);
int FoundTotal(const ScriptQueries &queries, int32_t id);

// [Doruk-Aksoy] From DLevelScript::Serialize: the script's queries, results included.
void SerializeScript(FArchive &arc, ScriptQueries &queries);

// [Doruk-Aksoy] The next script-object id; queries and tracers share one serial, so their ids never meet.
int32_t NextObjectId();

// [Doruk-Aksoy] A loaded script holds `id`, so the serial goes on past it.
void NoteObjectId(int32_t id);

// [Doruk-Aksoy] A script object's run of ints and the names it holds, saved as names since name numbers change between runs.
void SerializeNamedRun(FArchive &arc, std::vector<int32_t> &names, std::vector<int32_t> &flat);

// [Doruk-Aksoy] The next query id in savegames, so no saved id is granted again.
void WriteIds(FILE *file);
void ReadIds(PNGHandle *png);

// [Doruk-Aksoy] A new game: no script holds a query, so ids start over.
void ResetIds();

// [Doruk-Aksoy] A level was entered, so the full-script warning may show again.
void EnterLevel();

}} // namespace zx::acsqueries

#endif
