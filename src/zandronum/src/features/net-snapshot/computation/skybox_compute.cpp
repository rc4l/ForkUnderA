// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "skybox_compute.h"

namespace zx { namespace netsnapshot {

unsigned short ComputeSkyboxWireID(bool present, bool stackPoint, unsigned int netID)
{
	if (!present || stackPoint || (netID == 0) || (netID > 0xFFFF))
		return 0;
	return (unsigned short)netID;
}

bool ComputeSectorSkyboxSends(unsigned short ceiling, unsigned short floor, bool noCeiling,
	bool noFloor)
{
	return (ceiling != 0) || (floor != 0) || noCeiling || noFloor;
}

void ComputeKeepSkyboxPlane(std::vector<SkyboxPlaneKept> &kept, int sector, bool ceiling,
	unsigned short netID)
{
	// [Kaori-Chani] A 0 leaves the plane to the client, as a stack point's portal is.
	if (netID == 0)
		return;
	for (SkyboxPlaneKept &plane : kept)
	{
		if ((plane.sector == sector) && (plane.ceiling == ceiling))
		{
			plane.netID = netID;
			return;
		}
	}
	kept.push_back(SkyboxPlaneKept{ sector, ceiling, netID });
}

std::vector<SkyboxPlaneKept> ComputeSkyboxPlanesOf(const std::vector<SkyboxPlaneKept> &kept,
	unsigned short netID)
{
	std::vector<SkyboxPlaneKept> planes;
	for (const SkyboxPlaneKept &plane : kept)
	{
		if (plane.netID == netID)
			planes.push_back(plane);
	}
	return planes;
}

}} // namespace zx::netsnapshot
