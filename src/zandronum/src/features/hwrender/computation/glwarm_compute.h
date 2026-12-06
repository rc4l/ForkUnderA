// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A launch's GLDEFS programs linked by helper processes of the engine's own exe, each binary kept on disk for the engine to load rather than link.

#ifndef ZX_HWRENDER_GLWARM_COMPUTE_H
#define ZX_HWRENDER_GLWARM_COMPUTE_H

#include <string>
#include <utility>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] One program's stage, the exact text the GL device hands the driver, and the record its binary is kept in (glbinary_compute.h).
struct GLWarmProgram
{
	bool vertex;
	std::string text;
	std::string path;
	std::string key;
};

// [Doruk-Aksoy] A chunk's state: waiting for a helper, being linked by one, or ended (linked or failed alike).
enum { kGLWarmQueued, kGLWarmRunning, kGLWarmEnded };

// [Doruk-Aksoy] The programs as one file's bytes, for the helpers to read.
std::string ComputeGLWarmBatch(const std::vector<GLWarmProgram> &programs);

// [Doruk-Aksoy] The programs read back from a batch's bytes; false for bytes that are not a whole batch.
bool ComputeReadGLWarmBatch(const std::string &bytes, std::vector<GLWarmProgram> &out);

// [Doruk-Aksoy] The programs' order in the batch, by `owner` (-1, the shared vertex stages, first), so each GLDEFS shader's programs sit together and its pipelines can start once its few chunks end.
std::vector<int> ComputeGLWarmOrder(const std::vector<int> &owner);

// [Doruk-Aksoy] Each helper's run as a range [begin, end) of `programs` in order, at most `perChunk` long, small so each helper's exit hands its links over early.
std::vector<std::pair<int, int>> ComputeGLWarmChunks(int programs, int perChunk);

// [Doruk-Aksoy] How many helpers run at once: a quarter of the hardware threads, at least one, at most kGLWarmMaxLanes, never more than there are chunks.
enum { kGLWarmMaxLanes = 6 };
int ComputeGLWarmLanes(int hardwareThreads, int chunks);

// [Doruk-Aksoy] The next queued chunk a free helper takes, a wanted one first, else the first queued; -1 when none is queued.
int ComputeNextGLWarmChunk(const std::vector<int> &state, const std::vector<bool> &wanted);

// [Doruk-Aksoy] Whether each chunk holds a program a wanted shader needs: one of `owner`'s (by program, -1 for the vertex stages every shader shares) that `wantedShader` marks.
std::vector<bool> ComputeGLWarmChunksWanted(const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &owner, const std::vector<bool> &wantedShader);

// [Doruk-Aksoy] Whether every wanted chunk has ended.
bool ComputeGLWarmWantedEnded(const std::vector<int> &state, const std::vector<bool> &wanted);

// [Doruk-Aksoy] Whether each of `programs` sits in a chunk that ended.
std::vector<bool> ComputeGLWarmProgramsEnded(int programs, const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &state);

// [Doruk-Aksoy] Whether each of `asks` is ready for the engine's own compile: one not in the batch (no `askOf` entry, by batch program, names it) or whose program's chunk ended.
std::vector<bool> ComputeGLWarmAsksReady(int asks, const std::vector<int> &askOf, const std::vector<std::pair<int, int>> &chunks, const std::vector<int> &state);

// [Doruk-Aksoy] The arguments after the exe that make it a helper linking `batch`'s programs [begin, end).
std::vector<std::string> ComputeGLWarmHelperArgs(const std::string &batch, int begin, int end);

// [Doruk-Aksoy] Whether `args` (the exe first) are a helper's, with its batch and range; false for any other launch.
bool ComputeGLWarmArgs(const std::vector<std::string> &args, std::string &batch, int &begin, int &end);

// [Doruk-Aksoy] Whether a launch's GLDEFS programs go to helpers: where the device compiles GLSL itself, its driver links a program only on the thread that asks for its status and one process at a time (NVIDIA's), the platform starts helpers and programs are made ahead asynchronously.
bool ComputeGLWarmInHelpers(bool driverGlsl, bool linksWhenAsked, bool helpersStart, bool precompileAsync);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_GLWARM_COMPUTE_H
