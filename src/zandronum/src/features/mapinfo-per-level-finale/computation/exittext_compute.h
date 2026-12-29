// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] Which text screen a level's end plays, as UZDoom's FLevelLocals::CreateIntermission picks it.
#ifndef ZX_EXITTEXT_COMPUTE_H
#define ZX_EXITTEXT_COMPUTE_H

namespace zx { namespace finale {

// [rc4l] An exit-text key: the normal exit's, the secret exit's, or the one named for the next map.
enum class ExitKey { Normal, Secret, NextMap };

// [rc4l] Fills the keys a level's end looks up in order and returns how many; an ending looks up its exit's key alone.
int ComputeExitTextKeys(bool ending, bool secretExitUsed, bool normalExitUsed, ExitKey keys[2]);

// [rc4l] What is known about a level's end when its text screen is chosen.
struct FinaleFacts
{
	bool ending = false;
	bool singlePlayer = true;
	bool suppressed = false;	// [Doruk-Aksoy] CHANGELEVEL_NOFINALE, which an ending ignores
	bool mapEntryFound = false;
	bool mapEntryHasText = false;
	bool noClusterText = false;
	bool forceClusterText = false;
	bool sameCluster = false;
	bool nextClusterHasEnterText = false;
	bool thisClusterHasExitText = false;
};

// [rc4l] The text a level's end shows.
enum class FinaleSource { None, MapText, ClusterEnter, ClusterExit };

// [rc4l] A found exit-text entry wins (with no screen when it only clears), then the clusters' texts unless the map turns them off.
FinaleSource ComputeFinaleSource(const FinaleFacts &facts);

}} // namespace zx::finale

#endif // ZX_EXITTEXT_COMPUTE_H
