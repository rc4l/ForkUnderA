// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: cosmetic_compute.h
//
// Description: How a server spawn reaches clients on the cosmetic route:
// whether a client makes it alone, so the server's copy takes neither a NetID
// nor an event. Pure: capture.cpp finds the spawner and its action and asks.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_COSMETIC_COMPUTE_H__
#define __SNAP_COSMETIC_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A client makes a spawn alone when a fixed row's action, whose spawns every client
// makes for itself, spawned it and a networked actor, whose client copy runs that action, ran it.
bool ComputeCosClientMakes(bool bFixedAction, bool bSpawnerNetworked);

}} // namespace zx::netsnapshot

#endif // __SNAP_COSMETIC_COMPUTE_H__
