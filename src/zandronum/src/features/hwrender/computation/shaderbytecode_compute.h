// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The on-disk cache of a translated shader's compiled bytecode, so a launch after the first skips the translation and FXC or DXC.

#ifndef ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H
#define ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H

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

// [Doruk-Aksoy] Where key's record is kept under the cache folder, in a folder of the API's own.
std::string ComputeBytecodeCachePath(const std::string &cacheDir, const std::string &api, const std::string &key);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SHADERBYTECODE_COMPUTE_H
