// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Line_Horizon for the map-driven backend: each horizon sidedef becomes a window onto its planes -- see README.md.

#ifndef ZX_HORIZON_H
#define ZX_HORIZON_H

#include "features/levelmesh/staticmesh.h"
#include "features/levelmesh/wallcache.h"   // [Doruk-Aksoy] SkyHorizonWall
#include "features/levelmesh/computation/flatmesh_compute.h"


namespace zx { namespace horizon {

// [rc4l] One plane a window opens onto, shaded and mapped the way GLHorizonPortal draws it.
struct HorizonPlane
{
	bool  valid;
	float z;                             // the plane's texture height
	const void *material;                // FMaterial*, this frame's animation frame
	zx::levelmesh::PlaneUVAffine uv;     // the flat's mapping, evaluated per fragment
	zx::levelmesh::MeshPiece shade;      // CaptureShading's colour, soft light and fog
};

// [rc4l] One side of one horizon line.
struct HorizonWindow
{
	float x1, y1, x2, y2;     // map space, ordered so the front sector is on the right
	float floorZ, ceilingZ;   // what the eye's split is clamped to
	float bottom, top;        // the sky quad's reach -- see ComputeHorizonWindowSpan
	float zb[2], zt[2];       // [Doruk-Aksoy] each end's bottom and top, the halves cut to them
	HorizonPlane floor, ceiling;
	bool  skyAbove;           // the ceiling half is sky, drawn by the sky-surface pass
	bool  fromEye;            // [Doruk-Aksoy] an EE plane portal's, whose planes keep their distance from the eye (ComputeHorizonPlaneZ)
};

// [rc4l] Rebuild this frame's windows from the map; cheap, since a level has a handful.
void UpdateHorizons();

const HorizonWindow *HorizonWindows(int &count);

// [rc4l] The sky halves for an eye at height eyeZ as triangle-list quads in FFlatVertex's (x, height, y), each starting where its floor half stops (ComputeHorizonSkyBottom).
const zx::levelmesh::MeshVertex *HorizonSkyVertices(int &count, float eyeZ);


// [Doruk-Aksoy] A wall a walk filling sky list `list` saw an EE plane or horizon portal through, from an eye at eyeZ: the origin's sky halves into the list's sky with skyKey, its other halves kept for PortalWindows.
void AddPortalWall(int list, const zx::levelmesh::SkyHorizonWall &wall, int skyKey, float eyeZ);

// [Doruk-Aksoy] The windows of the EE portal walls sky list `list` holds, built this call from their origins' planes.
const HorizonWindow *PortalWindows(int list, int &count);

// [rc4l] Whether a line's sky is the horizon's to draw, built for every eye height, and so kept out of the sky list.
bool OwnsSky(int lineSpecial);

}} // namespace zx::horizon

#endif // ZX_HORIZON_H
