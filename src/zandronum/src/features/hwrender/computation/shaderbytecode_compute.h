// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The on-disk cache of a translated shader's compiled bytecode, so a launch after the first skips the translation and FXC or DXC.

#ifndef ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H
#define ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H

#include <cstddef>
#include <string>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] Everything the bytecode depends on: the stage, the backend's shader text, the shader model, the compiler, the optimization, and a tag naming the build that translated it.
struct BytecodeAsk
{
	int stage;
	std::string source;
	unsigned shaderModel;
	int compiler;
	int optimization;
	std::string tag;
};

// [Doruk-Aksoy] 32 hex digits over every field, length-prefixed.
std::string ComputeBytecodeCacheKey(const BytecodeAsk &ask);

// [Doruk-Aksoy] The file kept for key: a header naming the key and the byte count, then the bytecode.
std::string ComputeBytecodeRecord(const std::string &key, const std::vector<unsigned char> &code);

// [Doruk-Aksoy] The bytecode of a record written for key, false (and code emptied) for any other, cut-off or malformed file.
bool ComputeParseBytecodeRecord(const std::string &file, const std::string &key, std::vector<unsigned char> &code);

// [Doruk-Aksoy] The API's folder under the cache folder, which holds a folder a build.
std::string ComputeBytecodeApiFolder(const std::string &cacheDir, const std::string &api);

// [Doruk-Aksoy] A build's folder name, 16 hex digits of the tag naming it.
std::string ComputeBytecodeBuildFolder(const std::string &tag);

// [Doruk-Aksoy] Where key's record is kept: the API's folder, then the build's.
std::string ComputeBytecodeCachePath(const std::string &cacheDir, const std::string &api, const std::string &build, const std::string &key);

// [Doruk-Aksoy] A build folder found in the API's folder, and the days since it was last written.
struct BytecodeFolder
{
	std::string name;
	double ageDays;
};

// [Doruk-Aksoy] The build folders to remove: every one but the running build's untouched for more than maxAgeDays, in the order found.
std::vector<std::string> ComputeStaleBytecodeFolders(const std::vector<BytecodeFolder> &folders, const std::string &current, double maxAgeDays);

// [Doruk-Aksoy] What Vulkan's SPIR-V depends on: the stage, the GLSL text, the API version glslang targets, the optimization, and the build and Diligent that compiled it.
BytecodeAsk ComputeSpirvAsk(int stage, const std::string &text, int apiMajor, int apiMinor, bool optimized, const std::string &buildTag, unsigned diligentApi);

// [Doruk-Aksoy] Whether `size` bytes can be SPIR-V: some, in whole 32-bit words.
bool ComputeSpirvSizeFits(size_t size);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H
