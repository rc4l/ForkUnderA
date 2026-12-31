// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: viewpoints.h
//
// Description: Where an eye sees from on this map, its portals, mirrors, stacks and skyboxes read
// for viewpoints_compute, by the server for each client and by the client for itself.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_VIEWPOINTS_H__
#define __SNAP_VIEWPOINTS_H__

#include "features/net-snapshot/computation/viewpoints_compute.h"

class AActor;

// [Kaori-Chani] An eye's view points, the eye first; none without an eye.
struct SnapViewSet
{
	unsigned int count;
	zx::netsnapshot::SnapView view[SNAP_VIEWS_MAX];
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The map is going, and what its lines and planes show with it.
void ViewMapChanged();

// [Kaori-Chani] Every view point `pEye` has now, itself alone on a map with nothing to see through.
void GatherViews(const AActor* pEye, const SnapViewLimits& limits, SnapViewSet& out);
// [MGOOOOOO] And those of an eye told by its place, which no actor here stands at.
void GatherViews(const SnapView& eye, const SnapViewLimits& limits, SnapViewSet& out);

}} // namespace zx::netsnapshot

#endif // __SNAP_VIEWPOINTS_H__
