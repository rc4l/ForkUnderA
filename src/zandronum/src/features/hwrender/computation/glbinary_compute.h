// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] OpenGL program binaries kept on disk in the bytecode cache's records, so a program linked once, by the engine or a helper, is loaded rather than linked again.

#ifndef ZX_HWRENDER_GLBINARY_COMPUTE_H
#define ZX_HWRENDER_GLBINARY_COMPUTE_H

#include <cstddef>
#include <string>
#include <vector>

#include "features/hwrender/computation/shaderbytecode_compute.h"

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The driver a binary is good for, from its GL_VERSION and GL_RENDERER, which names the folder binaries are kept in.
std::string ComputeGLDriverTag(const std::string &version, const std::string &renderer);

// [Doruk-Aksoy] What a separable program's binary depends on: the stage, the exact text the driver is handed, and the driver.
BytecodeAsk ComputeGLBinaryAsk(int stage, const std::string &driverText, const std::string &driverTag);

// [Doruk-Aksoy] A binary and its format as one record's bytes: the format's four bytes, low first, then the binary.
std::vector<unsigned char> ComputeGLBinaryCode(unsigned format, const unsigned char *binary, size_t size);

// [Doruk-Aksoy] A record's bytes split back into the format and a binary; false for bytes too short to hold both.
bool ComputeSplitGLBinaryCode(const std::vector<unsigned char> &code, unsigned &format, std::vector<unsigned char> &binary);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_GLBINARY_COMPUTE_H
