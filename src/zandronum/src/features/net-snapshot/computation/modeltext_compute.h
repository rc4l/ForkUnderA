// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A_ChangeModel's text for a level-3 client, whose mirrors have no legacy copy behind
// them to draw the models of: whether the server sends an actor's text, and the text a client
// keeps by net id until a mirror takes it. Pure: sv_commands.cpp asks what to send and
// ghostactor.cpp keeps what arrives.
//

#ifndef __SNAP_MODELTEXT_COMPUTE_H__
#define __SNAP_MODELTEXT_COMPUTE_H__

#include <map>
#include <string>

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether an actor's changed models go to the clients: at every level, but not for a
// routed cosmetic without a net id, whose client copy changes its own.
bool ComputeModelTextSends(bool bHasNetID, bool bRoutedCosmetic);

// [Kaori-Chani] Keeps a net id's latest model text, an empty one forgetting it; false for id 0.
bool ComputeKeepModelText(std::map<unsigned int, std::string> &kept, unsigned int netID,
	const char *text);

// [Kaori-Chani] The text kept for a net id, or NULL for none.
const char *ComputeKeptModelText(const std::map<unsigned int, std::string> &kept,
	unsigned int netID);

}} // namespace zx::netsnapshot

#endif
