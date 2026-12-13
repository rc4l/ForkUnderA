// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/utility/filereadermusicinterface.h, over this engine's FileReader.
/*
** Copyright 2019 Christoph Oelckers
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <cstdint>
#include <zmusic.h>

#include "files.h"

// [Doruk-Aksoy] Wraps a reader for ZMusic, which then owns it and deletes it on close.
inline ZMusicCustomReader *GetMusicReader(FileReader *fr)
{
	auto zcr = new ZMusicCustomReader;

	zcr->handle = fr;
	zcr->gets = [](ZMusicCustomReader *zr, char *buff, int n) { return reinterpret_cast<FileReader *>(zr->handle)->Gets(buff, n); };
	zcr->read = [](ZMusicCustomReader *zr, void *buff, int32_t size) -> long { return reinterpret_cast<FileReader *>(zr->handle)->Read(buff, size); };
	zcr->seek = [](ZMusicCustomReader *zr, long offset, int whence) -> long { return reinterpret_cast<FileReader *>(zr->handle)->Seek(offset, whence); };
	zcr->tell = [](ZMusicCustomReader *zr) -> long { return reinterpret_cast<FileReader *>(zr->handle)->Tell(); };
	zcr->close = [](ZMusicCustomReader *zr)
	{
		delete reinterpret_cast<FileReader *>(zr->handle);
		delete zr;
	};
	return zcr;
}
