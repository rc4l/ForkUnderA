// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] When a client tells its server again which player it watches, since a client packet lost is never resent.

#ifndef ZX_DISPLAYPLAYER_COMPUTE_H
#define ZX_DISPLAYPLAYER_COMPUTE_H

namespace zx { namespace netclient {

// [rc4l] A changed view goes in its packet and the next three, then every 35th packet, and a view the spy code never announced the same way.
class DisplayPlayerRepeat
{
public:
	static const unsigned Copies = 4;
	static const unsigned Refresh = 35;

	// [rc4l] A packet now carries `player`.
	void Sent(int player);
	// [rc4l] Whether this packet should carry `viewing` too.
	bool Due(int viewing);

private:
	int sent = -1;
	unsigned copies = 0;
	unsigned since = 0;
};

}} // namespace zx::netclient

#endif
