// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which server commands may change what the render copy holds, so a packet of sounds alone takes no fill of its own.

#ifndef ZX_COPYPACKET_COMPUTE_H
#define ZX_COPYPACKET_COMPUTE_H

namespace zx { namespace netclient {

// [Doruk-Aksoy] Whether a command may change the copy: all but those that only play, stop or tune a sound or answer a ping, next..end holding the bytes after its own, an extended command's first.
bool ComputeCommandChangesCopy(int command, const unsigned char *next, const unsigned char *end);

}} // namespace zx::netclient

#endif // ZX_COPYPACKET_COMPUTE_H
