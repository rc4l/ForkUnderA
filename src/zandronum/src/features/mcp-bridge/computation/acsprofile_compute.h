// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] The bridge's perf.acsprofile (mcp_acsprofile.cpp): acsprofile's counts as JSON, and each script's runs split by the class of the actor they started with.

#ifndef ZX_ACSPROFILE_COMPUTE_H
#define ZX_ACSPROFILE_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace zx { namespace mcp {

// [MGOOOOOO] The instructions some runs took: how many runs, their total, and the fewest and most one run took.
struct AcsTally
{
	uint64_t total = 0;
	uint32_t runs = 0;
	uint32_t min = UINT32_MAX;
	uint32_t max = 0;
};

// [MGOOOOOO] One run of instr instructions added to a tally.
void ComputeAcsTallyAdd(AcsTally &tally, uint32_t instr);

// [MGOOOOOO] A module, a script's index in it, and the class of the actor the run started with (null for none).
struct AcsCallerKey
{
	const void *module;
	int script;
	const void *caller;

	bool operator==(const AcsCallerKey &other) const
	{
		return module == other.module && script == other.script && caller == other.caller;
	}
};

// [MGOOOOOO] A hash of every field of a key.
struct AcsCallerKeyHash
{
	size_t operator()(const AcsCallerKey &key) const;
};

typedef std::unordered_map<AcsCallerKey, AcsTally, AcsCallerKeyHash> AcsCallerTable;

// [MGOOOOOO] A tally with names: a module, a script or function, and for a split row the caller's class ("" for none).
struct AcsProfileRow
{
	std::string module;
	std::string name;
	std::string caller;
	AcsTally tally;
};

// [MGOOOOOO] rows with a run, those of the same names summed, most instructions first (ties by module, name, caller), the first limit of them (0 for all).
std::vector<AcsProfileRow> ComputeAcsProfileTop(const std::vector<AcsProfileRow> &rows, size_t limit);

// [MGOOOOOO] The reply: whether the split is on, then the scripts, functions and split rows as given, a split row with its caller.
std::string ComputeAcsProfileJson(bool callersOn, const std::vector<AcsProfileRow> &scripts,
	const std::vector<AcsProfileRow> &functions, const std::vector<AcsProfileRow> &callers);

}} // namespace zx::mcp

#endif // ZX_ACSPROFILE_COMPUTE_H
