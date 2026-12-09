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
static const uint32_t SNAP_MF_NOBLOCKMAP = 0x00000010;
static const uint32_t SNAP_MF_NOGRAVITY = 0x00000200;
static const uint32_t SNAP_MF_NOCLIP = 0x00001000;
static const uint32_t SNAP_MF_INCHASE = 0x00002000;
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

// [Kaori-Chani] A word's bits the module sets on a mirror itself, which the wire never carries.
uint32_t ComputeFlagForced(int word);

// [Kaori-Chani] A word's engine-internal bits, which no script or DECORATE path sets through
// SetThingFlags, so carrying them would send only the engine's own bookkeeping.
uint32_t ComputeFlagInternal(int word);

// [Kaori-Chani] A word's carried bits: all but the forced, the internal and MF_FRIENDLY, which
// misc carries.
uint32_t ComputeFlagCarried(int word);

// [Kaori-Chani] What FLAGS carries for an actor: each word's difference from its class's under the
// carried mask, at an enter as on every later capture.
void ComputeFlagCapture(const uint32_t actor[SNAP_FLAGWORDS], const uint32_t cls[SNAP_FLAGWORDS],
	SnapFlagWords& out);

// [Kaori-Chani] A mirror's word once it takes the wire's: the carried bits its class's with the
// carried difference applied, every other bit as the mirror holds it.
uint32_t ComputeFlagApply(int word, uint32_t mirror, uint32_t cls, uint32_t carriedXor);

// [Kaori-Chani] The word a mirror's wall, actor and plane stops read: its own carried bits, which a
// script's change reaches, and the class's for the rest, which the module forces on every mirror.
uint32_t ComputeStopWord(int word, uint32_t mirror, uint32_t cls);

// [Kaori-Chani] Adds one to each bit's count that differs between two captures' words, for the
// report's records per flag bit.
void ComputeFlagBitTally(const SnapFlagWords& was, const SnapFlagWords& now,
	uint64_t counts[SNAP_FLAGWORDS][32]);

// [Kaori-Chani] One bit's count, as the report lists it.
struct SnapFlagBitCount { int word; uint32_t bit; uint64_t recs; };

// [Kaori-Chani] The `max` bits most counted, most first and in word and bit order between equals,
// returning how many it wrote.
unsigned int ComputeFlagBitTop(const uint64_t counts[SNAP_FLAGWORDS][32], SnapFlagBitCount* out,
	unsigned int max);

// [Kaori-Chani] A word's name, as actor.h gives it.
const char* ComputeFlagWordName(int word);

// [Kaori-Chani] The forced bits the census counts, by index: SOLID, SHOOTABLE, NOBLOCKMAP,
// NOGRAVITY, NOCLIP, NOINTERACTION and RF_INVISIBLE, which together are ComputeFlagForced's.
#define SNAP_FORCED_BITS		7
// [Kaori-Chani] The classes each bit's census names; changes by any further class are others.
#define SNAP_FORCED_CLASSES		32

// [Kaori-Chani] One class's changes of a forced bit.
struct SnapForcedClassCount { uint32_t classId; uint64_t changes; };

// [Kaori-Chani] Each forced bit's changes over a window, and the classes that made them.
struct SnapForcedTally
{
	uint64_t changes[SNAP_FORCED_BITS];
	uint64_t others[SNAP_FORCED_BITS];
	unsigned int nClasses[SNAP_FORCED_BITS];
	SnapForcedClassCount classes[SNAP_FORCED_BITS][SNAP_FORCED_CLASSES];
};

// [Kaori-Chani] An actor's forced bits, one bit an index, from its 14 words.
uint32_t ComputeForcedPack(const uint32_t words[SNAP_FLAGWORDS]);

// [Kaori-Chani] The forced bits that changed between two captures, less SOLID and SHOOTABLE
// cleared on a corpse and set back as the corpse bit clears, which the mirror's corpse rule gets.
uint32_t ComputeForcedChanged(uint32_t was, uint32_t now, bool corpseWas, bool corpseNow);

// [Kaori-Chani] Adds a capture's changed forced bits to the tally, each against the class.
void ComputeForcedTally(uint32_t changed, uint32_t classId, SnapForcedTally& tally);

// [Kaori-Chani] A bit's `max` classes most counted, most first and in first-seen order between
// equals, returning how many it wrote.
unsigned int ComputeForcedTop(const SnapForcedTally& tally, int bit, SnapForcedClassCount* out,
	unsigned int max);

// [Kaori-Chani] A forced bit's name, as actor.h gives it.
const char* ComputeForcedBitName(int bit);

}} // namespace zx::netsnapshot

#endif
