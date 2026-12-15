// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/shaderbytecode_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace zx { namespace hwrender {

namespace {

const char kMagic[] = "FUABC1\n";

// [Doruk-Aksoy] FNV-1a over one field, its length first so neighbouring fields cannot trade characters.
uint64_t Mix(uint64_t h, const std::string &field)
{
	const std::string len = std::to_string(field.size()) + ":";
	for (const std::string *s : { &len, &field })
		for (unsigned char c : *s) h = (h ^ c) * 1099511628211ull;
	return h;
}

uint64_t Hash(const BytecodeAsk &ask, uint64_t seed)
{
	uint64_t h = seed;
	for (const std::string &f : { std::to_string(ask.stage), ask.source, std::to_string(ask.shaderModel), std::to_string(ask.compiler), std::to_string(ask.optimization), ask.tag })
		h = Mix(h, f);
	return h;
}

} // namespace

std::string ComputeBytecodeCacheKey(const BytecodeAsk &ask)
{
	char out[33];
	snprintf(out, sizeof(out), "%016llx%016llx", (unsigned long long)Hash(ask, 14695981039346656037ull), (unsigned long long)Hash(ask, 0x9e3779b97f4a7c15ull));
	return out;
}

std::string ComputeBytecodeRecord(const std::string &key, const std::vector<unsigned char> &code)
{
	std::string out = kMagic + key + "\n" + std::to_string(code.size()) + "\n";
	out.append(code.begin(), code.end());
	return out;
}

bool ComputeParseBytecodeRecord(const std::string &file, const std::string &key, std::vector<unsigned char> &code)
{
	code.clear();
	const std::string head = kMagic + key + "\n";
	if (file.compare(0, head.size(), head) != 0) return false;
	const size_t sizeEnd = file.find('\n', head.size());
	if (sizeEnd == std::string::npos || sizeEnd == head.size()) return false;
	size_t size = 0;
	for (size_t i = head.size(); i < sizeEnd; i++)
	{
		if (file[i] < '0' || file[i] > '9') return false;
		size = size * 10 + (size_t)(file[i] - '0');
	}
	// [Doruk-Aksoy] An empty bytecode is no shader, and a byte count other than what follows is a cut-off or grown file.
	if (size == 0 || file.size() - (sizeEnd + 1) != size) return false;
	code.assign(file.begin() + (std::ptrdiff_t)(sizeEnd + 1), file.end());
	return true;
}

std::string ComputeBytecodeApiFolder(const std::string &cacheDir, const std::string &api)
{
	return cacheDir + "/fua-shaders/" + api;
}

std::string ComputeBytecodeBuildFolder(const std::string &tag)
{
	char out[17];
	snprintf(out, sizeof(out), "%016llx", (unsigned long long)Mix(14695981039346656037ull, tag));
	return out;
}

std::string ComputeBytecodeCachePath(const std::string &cacheDir, const std::string &api, const std::string &build, const std::string &key)
{
	return ComputeBytecodeApiFolder(cacheDir, api) + "/" + build + "/" + key + ".bin";
}

std::vector<std::string> ComputeStaleBytecodeFolders(const std::vector<BytecodeFolder> &folders, const std::string &current, double maxAgeDays)
{
	std::vector<std::string> out;
	for (const BytecodeFolder &f : folders)
		if (f.name != current && f.ageDays > maxAgeDays) out.push_back(f.name);
	return out;
}

BytecodeAsk ComputeSpirvAsk(int stage, const std::string &text, int apiMajor, int apiMinor, bool optimized, const std::string &buildTag, unsigned diligentApi)
{
	return { stage, text, (unsigned)(apiMajor * 100 + apiMinor), 0, optimized ? 1 : 0, buildTag + "|diligent " + std::to_string(diligentApi) };
}

bool ComputeSpirvSizeFits(size_t size)
{
	return size > 0 && size % 4 == 0;
}

}} // namespace zx::hwrender
