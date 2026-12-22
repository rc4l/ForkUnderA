// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's set-up of a level as steps: bake it from the map, upload, retry a failed upload, give up after enough.

#ifndef ZX_LEVELSETUP_COMPUTE_H
#define ZX_LEVELSETUP_COMPUTE_H

namespace zx { namespace hwrender {

enum { kSetupArm = 0, kSetupBaked = 1, kSetupReady = 2, kSetupGaveUp = 3 };

// [rc4l] Uploads tried before giving up for the level.
const int kSetupMaxTries = 8;

struct LevelSetup
{
	int generation;   // [rc4l] the level the set-up is for
	int state;        // [rc4l] kSetup*
	int tries;        // [rc4l] uploads that failed
};

// [Doruk-Aksoy] Whether the game holds a level the backend draws: one being played, or a TITLEMAP running as the title.
bool ComputeLevelShown(bool playing, bool title);

// [rc4l] No level set up yet.
LevelSetup ComputeLevelSetupStart();

// [rc4l] A new level (its generation changed) starts the set-up over.
void ComputeLevelSetupForLevel(LevelSetup &s, int generation);

// [rc4l] The level is baked: upload it next.
void ComputeLevelSetupBaked(LevelSetup &s);

// [rc4l] The upload's outcome: ready, armed again for another try, or given up after kSetupMaxTries.
void ComputeLevelSetupUploaded(LevelSetup &s, bool ok);

// [Doruk-Aksoy] Whether the set-up is done for the level of this generation, not one before it whose scene is still resident.
bool ComputeLevelSetupCurrent(const LevelSetup &s, int generation);

// [rc4l] Whether the level is given up with nothing else to draw it: GL beside the backend can, but alone the world would stay black with the game running.
bool ComputeLevelSetupFatal(const LevelSetup &s, bool backendOnly);

}} // namespace zx::hwrender

#endif // ZX_LEVELSETUP_COMPUTE_H
