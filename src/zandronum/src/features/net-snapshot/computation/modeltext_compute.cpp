// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "modeltext_compute.h"

#include <cstddef>

namespace zx { namespace netsnapshot {

bool ComputeModelTextSends(bool bHasNetID, bool bRoutedCosmetic)
{
	return bHasNetID || (bRoutedCosmetic == false);
}

bool ComputeKeepModelText(std::map<unsigned int, std::string> &kept, unsigned int netID,
	const char *text)
{
	if (netID == 0)
		return false;
	// [Kaori-Chani] An empty text is the server's actor back to its class's models.
	if ((text == NULL) || (text[0] == '\0'))
		kept.erase(netID);
	else
		kept[netID] = text;
	return true;
}

const char *ComputeKeptModelText(const std::map<unsigned int, std::string> &kept,
	unsigned int netID)
{
	const std::map<unsigned int, std::string>::const_iterator it = kept.find(netID);
	return (it != kept.end()) ? it->second.c_str() : NULL;
}

}} // namespace zx::netsnapshot
