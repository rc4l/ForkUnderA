// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: cosmetic_compute.h
//
// Description: How a server spawn reaches clients on the cosmetic route: its
// class's row, whether a client makes it alone, so the server's copy takes
// neither a NetID nor an event, and the actions a cosmetic class may call.
// Pure: capture.cpp classifies the class, finds the spawner and its action,
// and asks.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_COSMETIC_COMPUTE_H__
#define __SNAP_COSMETIC_COMPUTE_H__

// [Kaori-Chani] The events note's table: a class's row, by its flags and its verdict.
enum
{
	SNAPCOS_ROW_NONE = 0,
	SNAPCOS_ROW_GONE,			// +CLIENTSIDEONLY, inert: no server copy past the flush
	SNAPCOS_ROW_KEPT,			// +CLIENTSIDEONLY, not inert: server copy kept
	SNAPCOS_ROW_INERT,			// +NONETID, inert
	SNAPCOS_ROW_PLAIN,			// +NONETID, not inert: a plain NetID-0 client copy
	SNAPCOS_ROW_BLOOD,			// a blood spawn whose class is in no row above
	SNAPCOS_ROWS
};

// [Doruk-Aksoy] Why the flush gives a routed copy a NetID (the TID rule's reasons), SNAPCOSR_NONE for none.
enum
{
	SNAPCOSR_NONE = 0,
	SNAPCOSR_TID,				// it holds a TID
	SNAPCOSR_SPECIAL,			// it holds a special
	SNAPCOSR_ARGS,				// it holds args
	SNAPCOSR_REFERENCED,		// a script took its reference (FUA_NEWREF, fua_LastSpawned)
	SNAPCOSR_INDEXED,			// a script gave it an actor index
	SNAPCOSR_COUNT
};

// [Kaori-Chani] A copy event's dress: off its class's material, and holding uniforms of its own.
enum
{
	SNAPCOSD_MATERIAL		= 0x01,
	SNAPCOSD_UNIFORMS		= 0x02,
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Only a flag routes a class: +CLIENTSIDEONLY or +NONETID, its row then by the
// verdict, while an unflagged class keeps its NetID however inert the classifier finds it.
int ComputeCosRow(bool bInert, bool bClientSide, bool bNoNetID, bool bAcsNamed);

// [Kaori-Chani] A client makes a spawn alone when a fixed row's action, whose spawns every client
// makes for itself, spawned it and a networked actor, whose client copy runs that action, ran it.
bool ComputeCosClientMakes(bool bFixedAction, bool bSpawnerNetworked);

// [Kaori-Chani] The actions a class may call and stay cosmetic, each changing only how its actor
// looks, sounds or moves itself, or picks its next state; count is how many.
const char* const* ComputeCosSafeNames(unsigned int& count);

// [Kaori-Chani] A copy's dress (SNAPCOSD_) from its material and its class's, each 0 for none,
// and whether it holds uniforms of its own.
int ComputeCosDress(int material, int classMaterial, bool bUniforms);

// [Doruk-Aksoy] The flush's reason (SNAPCOSR_) a routed copy takes a NetID for, none for an exempt one, the first that holds winning.
int ComputeCosTidRule(bool bExempt, bool bTid, bool bSpecial, bool bArgs, bool bReferenced, bool bIndexed);

// [Doruk-Aksoy] Whether the TID rule passes a copy by: a +CLIENTSIDEONLY ACS spawn, a child its spawner's client copy makes unless that spawner was refused, or a plain +NONETID copy.
bool ComputeCosTidExempt(bool bAcsClientSide, bool bByCopy, bool bOrphaned, bool bPlainRow);

// [Doruk-Aksoy] Whether a ref sent before its flush gives a routed copy its NetID then: not once flushed, never a blood spawn, nor one the TID rule exempts.
bool ComputeCosRefTakesNetID(bool bFlushed, bool bBlood, bool bExempt);

}} // namespace zx::netsnapshot

#endif // __SNAP_COSMETIC_COMPUTE_H__
