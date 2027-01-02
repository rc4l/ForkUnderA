// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] A text with its colour codes as they are typed (\cv, \c[Red]), split so that each can be drawn in a colour of its own.
#ifndef ZX_CODEDTEXT_COMPUTE_H
#define ZX_CODEDTEXT_COMPUTE_H

#include <cstddef>
#include <string>
#include <vector>

namespace zx
{

// [rc4l] Part of a text: a colour code, or the letters up to the next one.
struct TextRun
{
	size_t first, count;
	bool code;
};

// [rc4l] The codes are the ones V_ColorizeString and V_ParseFontColor take, the last of them perhaps not finished yet.
std::vector<TextRun> ComputeCodedRuns(const std::string &text);

// [rc4l] The part of a run that is among the `count` characters shown from `first`, none when its own count is 0.
TextRun ComputeShownRun(const TextRun &run, size_t first, size_t count);

} // namespace zx

#endif // ZX_CODEDTEXT_COMPUTE_H
