// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/glwarm_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] A batch's first line, so a helper handed some other file reads nothing.
static const char kGLWarmMagic[] = "fua_glwarm 2\n";

std::string ComputeGLWarmBatch(const std::vector<GLWarmProgram> &programs)
{
	std::string out = kGLWarmMagic;
	for (const GLWarmProgram &p : programs)
	{
		out += p.vertex ? "v " : "f ";
		out += std::to_string(p.text.size()) + " " + std::to_string(p.path.size()) + " " + std::to_string(p.key.size());
		out += '\n';
		out += p.text + p.path + p.key;
	}
	return out;
}

// [Doruk-Aksoy] A program line's three sizes, each digits only and at most nine of them, so no sum overflows.
static bool ReadSizes(const std::string &line, size_t (&sizes)[3])
{
	size_t at = 0;
	for (int i = 0; i < 3; i++)
	{
		const size_t end = i < 2 ? line.find(' ', at) : line.size();
		if (end == std::string::npos || end == at || end - at > 9) return false;
		const std::string digits = line.substr(at, end - at);
		if (digits.find_first_not_of("0123456789") != std::string::npos) return false;
		sizes[i] = (size_t)strtoull(digits.c_str(), NULL, 10);
		at = end + 1;
	}
	return true;
}

bool ComputeReadGLWarmBatch(const std::string &bytes, std::vector<GLWarmProgram> &out)
{
	out.clear();
	const std::string magic = kGLWarmMagic;
	if (bytes.compare(0, magic.size(), magic) != 0) return false;
	size_t at = magic.size();
	while (at < bytes.size())
	{
		const size_t eol = bytes.find('\n', at);
		if (eol == std::string::npos || eol - at < 3 || (bytes[at] != 'v' && bytes[at] != 'f') || bytes[at + 1] != ' ') return false;
		size_t sizes[3] = { 0, 0, 0 };
		if (!ReadSizes(bytes.substr(at + 2, eol - at - 2), sizes)) return false;
		const size_t from = eol + 1, total = sizes[0] + sizes[1] + sizes[2];
		if (total > bytes.size() - from) return false;
		out.push_back({ bytes[at] == 'v', bytes.substr(from, sizes[0]), bytes.substr(from + sizes[0], sizes[1]), bytes.substr(from + sizes[0] + sizes[1], sizes[2]) });
		at = from + total;
	}
	return true;
}

std::vector<int> ComputeGLWarmOrder(const std::vector<int> &owner)
{
	std::vector<int> order;
	for (size_t i = 0; i < owner.size(); i++) order.push_back((int)i);
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return owner[(size_t)a] < owner[(size_t)b]; });
	return order;
}

std::vector<std::pair<int, int>> ComputeGLWarmChunks(int programs, int perChunk)
{
	std::vector<std::pair<int, int>> out;
	const int step = perChunk > 0 ? perChunk : 1;
	for (int begin = 0; begin < programs; begin += step) out.emplace_back(begin, begin + step < programs ? begin + step : programs);
	return out;
}

int ComputeGLWarmLanes(int hardwareThreads, int chunks)
{
	int lanes = hardwareThreads / 4;
	if (lanes < 1) lanes = 1;
	if (lanes > kGLWarmMaxLanes) lanes = kGLWarmMaxLanes;
	return lanes < chunks ? lanes : (chunks > 0 ? chunks : 0);
}

int ComputeNextGLWarmChunk(const std::vector<int> &state, const std::vector<bool> &wanted)
{
	int first = -1;
	for (size_t i = 0; i < state.size(); i++)
	{
		if (state[i] != kGLWarmQueued) continue;
		if (i < wanted.size() && wanted[i]) return (int)i;
		if (first < 0) first = (int)i;
	}
	return first;
}

std::vector<bool> ComputeGLWarmChunksWanted(const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &owner, const std::vector<bool> &wantedShader)
{
	std::vector<bool> out(chunks.size(), false);
	for (size_t c = 0; c < chunks.size(); c++)
		for (int i = chunks[c].first; i < chunks[c].second && i < (int)owner.size() && !out[c]; i++)
		{
			const int s = owner[(size_t)i];
			out[c] = s < 0 || ((size_t)s < wantedShader.size() && wantedShader[(size_t)s]);
		}
	return out;
}

bool ComputeGLWarmWantedEnded(const std::vector<int> &state, const std::vector<bool> &wanted)
{
	for (size_t i = 0; i < state.size() && i < wanted.size(); i++)
		if (wanted[i] && state[i] != kGLWarmEnded) return false;
	return true;
}

std::vector<bool> ComputeGLWarmProgramsEnded(int programs, const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &state)
{
	std::vector<bool> out(programs > 0 ? (size_t)programs : 0, false);
	for (size_t c = 0; c < chunks.size() && c < state.size(); c++)
	{
		if (state[c] != kGLWarmEnded) continue;
		for (int i = chunks[c].first; i < chunks[c].second && i < programs; i++) out[(size_t)i] = true;
	}
	return out;
}

std::vector<bool> ComputeGLWarmAsksReady(int asks, const std::vector<int> &askOf, const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &state)
{
	std::vector<bool> ready(asks > 0 ? (size_t)asks : 0, true);
	const std::vector<bool> ended = ComputeGLWarmProgramsEnded((int)askOf.size(), chunks, state);
	for (size_t p = 0; p < askOf.size(); p++)
		if (askOf[p] >= 0 && askOf[p] < asks) ready[(size_t)askOf[p]] = ended[p];
	return ready;
}

// [Doruk-Aksoy] The switch a helper's command line starts with.
static const char kGLWarmSwitch[] = "-fua_glwarm";

std::vector<std::string> ComputeGLWarmHelperArgs(const std::string &batch, int begin, int end)
{
	return { kGLWarmSwitch, batch, std::to_string(begin), std::to_string(end) };
}

// [Doruk-Aksoy] A whole non-negative number, which atoi would read from junk.
static bool ReadCount(const std::string &text, int &out)
{
	if (text.empty() || text.size() > 9 || text.find_first_not_of("0123456789") != std::string::npos) return false;
	out = atoi(text.c_str());
	return true;
}

bool ComputeGLWarmArgs(const std::vector<std::string> &args, std::string &batch, int &begin, int &end)
{
	if (args.size() != 5 || args[1] != kGLWarmSwitch || args[2].empty()) return false;
	if (!ReadCount(args[3], begin) || !ReadCount(args[4], end) || end < begin) return false;
	batch = args[2];
	return true;
}

bool ComputeGLWarmInHelpers(bool driverGlsl, bool linksWhenAsked, bool helpersStart, bool precompileAsync)
{
	return driverGlsl && linksWhenAsked && helpersStart && precompileAsync;
}

}} // namespace zx::hwrender
