// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The sector skybox table a level-3 client takes from the server, whose SkyPickers it
// never runs: what a sector sends, and the planes a client keeps by net id until their viewpoint
// is there. Pure: capture.cpp asks what to send and ghostactor.cpp keeps what arrives.
//

#ifndef __SNAP_SKYBOX_COMPUTE_H__
#define __SNAP_SKYBOX_COMPUTE_H__

#include <vector>

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A plane's skybox as the wire names it: the viewpoint's net id, or 0 for none, for a
// stack point, which each client sets up itself, and for a viewpoint without a net id.
unsigned short ComputeSkyboxWireID(bool present, bool stackPoint, unsigned int netID);

// [Kaori-Chani] Whether a sector goes in the table: a plane names a viewpoint or a bit is set.
bool ComputeSectorSkyboxSends(unsigned short ceiling, unsigned short floor, bool noCeiling,
	bool noFloor);

// [Kaori-Chani] One sector plane a client keeps pointed at a viewpoint by net id.
struct SkyboxPlaneKept
{
	int sector;
	bool ceiling;
	unsigned short netID;
};

// [Kaori-Chani] Keeps a plane's viewpoint in place of what that plane kept before; 0 keeps none.
void ComputeKeepSkyboxPlane(std::vector<SkyboxPlaneKept> &kept, int sector, bool ceiling,
	unsigned short netID);

// [Kaori-Chani] The planes kept for one net id, which take its viewpoint when it is there.
std::vector<SkyboxPlaneKept> ComputeSkyboxPlanesOf(const std::vector<SkyboxPlaneKept> &kept,
	unsigned short netID);

}} // namespace zx::netsnapshot

#endif // __SNAP_SKYBOX_COMPUTE_H__
