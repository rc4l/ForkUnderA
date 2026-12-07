// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/glbinary_compute.h"

namespace zx { namespace hwrender {

std::string ComputeGLDriverTag(const std::string &version, const std::string &renderer)
{
	return "gl:" + version + "|" + renderer;
}

BytecodeAsk ComputeGLBinaryAsk(int stage, const std::string &driverText, const std::string &driverTag)
{
	return { stage, driverText, 0, 0, 0, driverTag };
}

std::vector<unsigned char> ComputeGLBinaryCode(unsigned format, const unsigned char *binary, size_t size)
{
	std::vector<unsigned char> code;
	for (int i = 0; i < 4; i++) code.push_back((unsigned char)((format >> (8 * i)) & 0xFF));
	if (binary != NULL) code.insert(code.end(), binary, binary + size);
	return code;
}

bool ComputeSplitGLBinaryCode(const std::vector<unsigned char> &code, unsigned &format, std::vector<unsigned char> &binary)
{
	binary.clear();
	if (code.size() < 5) return false;
	format = 0;
	for (int i = 0; i < 4; i++) format |= (unsigned)code[(size_t)i] << (8 * i);
	binary.assign(code.begin() + 4, code.end());
	return true;
}

}} // namespace zx::hwrender
