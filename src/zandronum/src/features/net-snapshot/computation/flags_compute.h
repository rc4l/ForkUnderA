// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: flags_compute.h
//
// Description: The FLAGS group's rules: the 14 flag words it carries, the bits
// it leaves out (the module's own, MF_FRIENDLY and the engine-internal list),
// how a capture takes an actor's words and how a mirror takes them back. Pure:
// capture.cpp and ghostactor.cpp read and write the words.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_FLAGS_COMPUTE_H__
#define __SNAP_FLAGS_COMPUTE_H__

#include <cstdint>
#include "features/net-snapshot/format.h"	// SNAP_FLAGWORDS, SnapFlagWords

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The words FLAGS carries, in legacy's FlagSet order less STFlags, asserted against
// network.h where capture.cpp reads them.
enum SnapFlagWord
{
	SNAPFW_FLAGS, SNAPFW_FLAGS2, SNAPFW_FLAGS3, SNAPFW_FLAGS4, SNAPFW_FLAGS5, SNAPFW_FLAGS6,
	SNAPFW_FLAGS7, SNAPFW_FLAGS8, SNAPFW_FLAGS9, SNAPFW_MVFLAGS, SNAPFW_FUAFLAGS,
	SNAPFW_RENDERFLAGS, SNAPFW_BOUNCEFLAGS, SNAPFW_RENDERFLAGS2,
	SNAPFW_COUNT
};
typedef char snap_assert_flag_words[(SNAPFW_COUNT == SNAP_FLAGWORDS) ? 1 : -1];

// [Kaori-Chani] The bits the rules below name, restated from actor.h, which includes the engine,
// and asserted against it in capture.cpp.
static const uint32_t SNAP_MF_SOLID = 0x00000002;
static const uint32_t SNAP_MF_SHOOTABLE = 0x00000004;
static const uint32_t SNAP_MF_NOSECTOR = 0x00000008;
static const uint32_t SNAP_MF_NOBLOCKMAP = 0x00000010;
static const uint32_t SNAP_MF_NOGRAVITY = 0x00000200;
static const uint32_t SNAP_MF_NOCLIP = 0x00001000;
static const uint32_t SNAP_MF_INCHASE = 0x00002000;
static const uint32_t SNAP_MF_MISSILE = 0x00010000;
static const uint32_t SNAP_MF_CORPSE = 0x00100000;
static const uint32_t SNAP_MF_FRIENDLY = 0x08000000;
static const uint32_t SNAP_MF2_ONMOBJ = 0x00000800;
static const uint32_t SNAP_MF4_SCROLLMOVE = 0x00080000;
static const uint32_t SNAP_MF4_VFRICTION = 0x00800000;
static const uint32_t SNAP_MF5_AVOIDINGDROPOFF = 0x00000020;
static const uint32_t SNAP_MF5_NOINTERACTION = 0x00200000;
static const uint32_t SNAP_MF6_ARMED = 0x00002000;
static const uint32_t SNAP_MF6_INTRYMOVE = 0x10000000;
static const uint32_t SNAP_MF7_HANDLENODELAY = 0x00000008;
static const uint32_t SNAP_RF_INVISIBLE = 0x00008000;
static const uint32_t SNAP_RF_FULLBRIGHT = 0x00000010;

// [Kaori-Chani] A word's bits the module sets on a mirror itself, which its taken words keep.
uint32_t ComputeFlagForced(int word);

// [Kaori-Chani] A word's engine-internal bits, which no script or DECORATE path sets through
// SetThingFlags, so carrying them would send only the engine's own bookkeeping.
uint32_t ComputeFlagInternal(int word);

// [Kaori-Chani] A word's carried bits: all but the internal, MF_FRIENDLY, which misc carries, and
// the forced but NOINTERACTION, which the server's stops and smoke read.
uint32_t ComputeFlagCarried(int word);

// [Kaori-Chani] What FLAGS carries for an actor: each word's difference from its class's under the
// carried mask, at an enter as on every later capture.
void ComputeFlagCapture(const uint32_t actor[SNAP_FLAGWORDS], const uint32_t cls[SNAP_FLAGWORDS],
	SnapFlagWords& out);

// [Kaori-Chani] A mirror's word once it takes the wire's: the carried bits its class's with the
// carried difference applied, every other bit, a forced one too, as the mirror holds it.
uint32_t ComputeFlagApply(int word, uint32_t mirror, uint32_t cls, uint32_t carriedXor);

// [Kaori-Chani] The server's actor's word as a client knows it: the class's with the carried
// difference applied.
// [MGOOOOOO] One that died has lost MF_SHOOTABLE too, which death takes and no record carries.
uint32_t ComputeFlagServerWord(int word, uint32_t cls, uint32_t carriedXor);

// [Kaori-Chani] The word a mirror's wall, actor and plane stops read: its own carried bits, which a
// script's change reaches, and the server's word for the rest, a forced bit's change included.
uint32_t ComputeStopWord(int word, uint32_t mirror, uint32_t cls, uint32_t carriedXor);

// [MGOOOOOO] A word's bits a mirror takes from its hidden legacy copy below level 3, where no record carries the words and the flag commands and a client's scripts reach that copy: the carried ones and MF_FRIENDLY, but for the sector link its hiding cuts and the missile mark a fast projectile's copy drops as it lands on its own.
uint32_t ComputeFlagFollowed(int word);

}} // namespace zx::netsnapshot

#endif
