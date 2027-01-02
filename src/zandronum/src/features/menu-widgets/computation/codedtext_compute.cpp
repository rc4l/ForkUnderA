// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/codedtext_compute.h"

#include <algorithm>

namespace zx
{

namespace
{

const char kCode[] = "\\c";

size_t EndOfCode(const std::string &text, size_t at)
{
	at += 2;
	if (at >= text.size())
		return text.size();
	if (text[at] != '[')
		return at + 1;

	const size_t close = text.find(']', at);
	return (close == std::string::npos) ? text.size() : close + 1;
}

} // namespace

std::vector<TextRun> ComputeCodedRuns(const std::string &text)
{
	std::vector<TextRun> out;
	size_t at = 0;
	while (at < text.size())
	{
		const size_t next = std::min(text.find(kCode, at), text.size());
		const bool code = (next == at);
		const size_t end = code ? EndOfCode(text, at) : next;
		const TextRun run = { at, end - at, code };
		out.push_back(run);
		at = end;
	}
	return out;
}

TextRun ComputeShownRun(const TextRun &run, size_t first, size_t count)
{
	const size_t from = std::max(run.first, first), to = std::min(run.first + run.count, first + count);
	const TextRun out = { from, (to > from) ? to - from : 0, run.code };
	return out;
}

} // namespace zx
