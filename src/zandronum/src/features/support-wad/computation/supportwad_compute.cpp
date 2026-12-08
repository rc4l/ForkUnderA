// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/support-wad/computation/supportwad_compute.h"

namespace zx { namespace supportwad {

bool ComputeLoadSupportWad(bool enabled, bool hosting, bool connecting)
{
	return enabled && !hosting && !connecting;
}

bool ComputeJoinInPlace(bool setMatches, bool connecting, bool supportWadLoaded)
{
	return setMatches && !(connecting && supportWadLoaded);
}

std::vector<std::string> ComputeSupportWadCandidates(const std::string &name, const std::string &iwadPath,
	const std::vector<std::string> &folders)
{
	std::vector<std::string> out;
	if (name.empty()) return out;
	const std::string::size_type slash = iwadPath.find_last_of("/\\");
	out.push_back(slash == std::string::npos ? name : iwadPath.substr(0, slash + 1) + name);
	for (const std::string &folder : folders)
	{
		if (folder.empty()) continue;
		const char last = folder[folder.size() - 1];
		const std::string path = (last == '/' || last == '\\') ? folder + name : folder + "/" + name;
		bool seen = false;
		for (const std::string &p : out)
			if (p == path) { seen = true; break; }
		if (!seen) out.push_back(path);
	}
	return out;
}

}} // namespace zx::supportwad
