// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/mcp-bridge/computation/acsprofile_compute.h"

#include <algorithm>
#include <functional>
#include <map>
#include <tuple>

#include "features/json/computation/json_compute.h"

namespace zx { namespace mcp {

void ComputeAcsTallyAdd(AcsTally &tally, uint32_t instr)
{
	tally.total += instr;
	tally.runs++;
	tally.min = std::min(tally.min, instr);
	tally.max = std::max(tally.max, instr);
}

size_t AcsCallerKeyHash::operator()(const AcsCallerKey &key) const
{
	const size_t a = std::hash<const void *>()(key.module);
	const size_t b = std::hash<int>()(key.script);
	const size_t c = std::hash<const void *>()(key.caller);
	return (a * 31 + b) * 31 + c;
}

std::vector<AcsProfileRow> ComputeAcsProfileTop(const std::vector<AcsProfileRow> &rows, size_t limit)
{
	std::map<std::tuple<std::string, std::string, std::string>, AcsProfileRow> merged;
	for (const AcsProfileRow &row : rows)
	{
		if (row.tally.runs == 0)
			continue;
		AcsProfileRow &into = merged.emplace(std::make_tuple(row.module, row.name, row.caller), AcsProfileRow{ row.module, row.name, row.caller, AcsTally() }).first->second;
		into.tally.total += row.tally.total;
		into.tally.runs += row.tally.runs;
		into.tally.min = std::min(into.tally.min, row.tally.min);
		into.tally.max = std::max(into.tally.max, row.tally.max);
	}
	std::vector<AcsProfileRow> out;
	for (const auto &entry : merged)
		out.push_back(entry.second);
	// [MGOOOOOO] The map gave name order, which the stable sort keeps among equal totals.
	std::stable_sort(out.begin(), out.end(), [](const AcsProfileRow &a, const AcsProfileRow &b) { return a.tally.total > b.tally.total; });
	if (limit > 0 && out.size() > limit)
		out.resize(limit);
	return out;
}

static void AppendRows(std::string &out, const char *key, const std::vector<AcsProfileRow> &rows, bool withCaller)
{
	out += ",\"";
	out += key;
	out += "\":[";
	for (size_t i = 0; i < rows.size(); i++)
	{
		const AcsProfileRow &row = rows[i];
		out += i > 0 ? ",{" : "{";
		out += "\"module\":" + json::ComputeJsonQuoted(row.module) + ",\"name\":" + json::ComputeJsonQuoted(row.name);
		if (withCaller)
			out += ",\"caller\":" + json::ComputeJsonQuoted(row.caller);
		out += ",\"total\":" + std::to_string(row.tally.total) + ",\"runs\":" + std::to_string(row.tally.runs)
			+ ",\"min\":" + std::to_string(row.tally.min) + ",\"max\":" + std::to_string(row.tally.max) + "}";
	}
	out += "]";
}

std::string ComputeAcsProfileJson(bool callersOn, const std::vector<AcsProfileRow> &scripts,
	const std::vector<AcsProfileRow> &functions, const std::vector<AcsProfileRow> &callers)
{
	std::string out = callersOn ? "{\"callers_on\":true" : "{\"callers_on\":false";
	AppendRows(out, "scripts", scripts, false);
	AppendRows(out, "functions", functions, false);
	AppendRows(out, "callers", callers, true);
	return out + "}";
}

}} // namespace zx::mcp
