// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] GLDEFS shaders' pipelines of one kind (the world's or the 2D layer's) by (pipeline, shader), each made on the device's pool and finished, its statics bound and its bindings checked, once it is ready, most started before any frame asks for one.

#ifndef ZX_HWRENDER_USERPIPELINES_COMPUTE_H
#define ZX_HWRENDER_USERPIPELINES_COMPUTE_H

#include <cstddef>
#include <deque>
#include <map>
#include <memory>
#include <utility>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] What a pipeline's status reads: still compiling, ready, or failed.
enum { kUserPipelineCompiling, kUserPipelineReady, kUserPipelineFailed };

// [Doruk-Aksoy] The pipelines started, each pending until it is finished; an empty one is left out, for its plain one to draw.
template <class Pso> struct UserPipelines
{
	// [Doruk-Aksoy] `version` is its shader source's as it was made, so a kept one made from a source since read again is made again.
	struct Entry { Pso pso; bool pending = false; unsigned version = 0; };
	std::map<std::pair<int, int>, Entry> made;
};

// [Doruk-Aksoy] Entry `e` of `key` once `status` (waiting for it when `wait`) reads its pipeline done: handed to `finish`, empty if it failed, and kept only if that returns true; false while it still compiles.
template <class Pso, class Status, class Finish>
bool ComputeLandUserPipeline(const std::pair<int, int> &key, typename UserPipelines<Pso>::Entry &e, bool wait, Status status, Finish finish)
{
	if (!e.pending) return true;
	const int s = e.pso ? status(e.pso, wait) : kUserPipelineFailed;
	if (s == kUserPipelineCompiling) return false;
	e.pending = false;
	if (s == kUserPipelineFailed) e.pso = Pso();
	if (!finish(key, e.pso)) e.pso = Pso();
	return true;
}

// [Doruk-Aksoy] Whether the pipeline for `key` is started and landed, made or left out, asked without starting or waiting for it.
template <class Pso>
bool ComputeUserPipelineIn(const UserPipelines<Pso> &table, const std::pair<int, int> &key)
{
	const auto found = table.made.find(key);
	return found != table.made.end() && !found->second.pending;
}

// [Doruk-Aksoy] The pipeline for `key`, started by `start` the first time it is asked for at its source's `version` and landed as above; null while it compiles and once left out, for the caller to draw with its plain one.
template <class Pso, class Start, class Status, class Finish>
Pso *ComputeUserPipeline(UserPipelines<Pso> &table, const std::pair<int, int> &key, bool wait, Start start, Status status, Finish finish, unsigned version = 0)
{
	auto found = table.made.find(key);
	if (found != table.made.end() && found->second.version != version)
	{
		table.made.erase(found);
		found = table.made.end();
	}
	if (found == table.made.end())
	{
		typename UserPipelines<Pso>::Entry started;
		started.pso = start();
		started.pending = true;
		started.version = version;
		found = table.made.emplace(key, started).first;
	}
	typename UserPipelines<Pso>::Entry &e = found->second;
	if (!ComputeLandUserPipeline<Pso>(key, e, wait, status, finish)) return nullptr;
	return e.pso ? std::addressof(e.pso) : nullptr;
}

// [Doruk-Aksoy] Every pipeline still compiling, waited for and landed, so what a level asked for is ready before its first frame.
template <class Pso, class Status, class Finish>
void ComputeLandAllUserPipelines(UserPipelines<Pso> &table, Status status, Finish finish)
{
	for (auto &m : table.made) ComputeLandUserPipeline<Pso>(m.first, m.second, true, status, finish);
}

// [Doruk-Aksoy] Only the pipelines of `keys` the table holds, waited for and landed, so a level waits for what it asked for and not for those the frames' queue has in flight.
template <class Pso, class Keys, class Status, class Finish>
void ComputeLandUserPipelines(UserPipelines<Pso> &table, const Keys &keys, Status status, Finish finish)
{
	for (const std::pair<int, int> &key : keys)
	{
		auto found = table.made.find(key);
		if (found != table.made.end()) ComputeLandUserPipeline<Pso>(found->first, found->second, true, status, finish);
	}
}

// [Doruk-Aksoy] The pipelines of `keys` the table holds landed without a wait; true once every one of them is in the table and landed.
template <class Pso, class Keys, class Status, class Finish>
bool ComputeUserPipelinesLanded(UserPipelines<Pso> &table, const Keys &keys, Status status, Finish finish)
{
	bool all = true;
	for (const std::pair<int, int> &key : keys)
	{
		auto found = table.made.find(key);
		all = found != table.made.end() && ComputeLandUserPipeline<Pso>(found->first, found->second, false, status, finish) && all;
	}
	return all;
}

// [Doruk-Aksoy] One frame's share of the pipelines queued ahead of their first draw: each finished one landed without a wait, then the oldest queued whose programs `ready(key)` says are in started by `start` (which adds it to the table) while fewer than `inFlight` compile, one not ready put behind the rest and any the table holds already skipped; returns how many it started.
template <class Pso, class Ready, class Start, class Status, class Finish>
int ComputeStepQueuedPipelines(UserPipelines<Pso> &table, std::deque<std::pair<int, int>> &queue, int inFlight, Ready ready, Start start, Status status, Finish finish)
{
	int compiling = 0;
	for (auto &m : table.made)
		if (!ComputeLandUserPipeline<Pso>(m.first, m.second, false, status, finish)) compiling++;
	int started = 0;
	for (size_t looked = 0, waiting = queue.size(); looked < waiting && compiling < inFlight; looked++)
	{
		const std::pair<int, int> key = queue.front();
		queue.pop_front();
		if (table.made.count(key) != 0) continue;
		if (!ready(key)) { queue.push_back(key); continue; }
		start(key);
		compiling++;
		started++;
	}
	return started;
}

// [Doruk-Aksoy] The same where every queued pipeline's programs are in from the start.
struct UserProgramsAlwaysIn { bool operator()(const std::pair<int, int> &) const { return true; } };
template <class Pso, class Start, class Status, class Finish>
int ComputeStepQueuedPipelines(UserPipelines<Pso> &table, std::deque<std::pair<int, int>> &queue, int inFlight, Start start, Status status, Finish finish)
{
	return ComputeStepQueuedPipelines(table, queue, inFlight, UserProgramsAlwaysIn(), start, status, finish);
}

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_USERPIPELINES_COMPUTE_H
