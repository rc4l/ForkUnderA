// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: format.h
//
// Description: The snapshot wire format: quantizers, entity and event
// records, mover records and the .zsnap framing (design doc section 3,
// appendix B). The server's encoder (capture.cpp) and the client's
// decoder (entities.cpp) both use these definitions; never duplicate one
// on either side, since separate encoder and decoder copies drift apart.
// fua_snap_selftest checks the round trips.
//
//-----------------------------------------------------------------------------

#ifndef ZX_NETSNAPSHOT_FORMAT_H
#define ZX_NETSNAPSHOT_FORMAT_H

#include "basictypes.h"		// fixed_t, WORD, DWORD, ...
#include "tables.h"			// angle_t
#include <string.h>			// memcpy, memset, for the property and uniform codecs
#include <math.h>			// [Kaori-Chani] floor, for the props' degrees

//*****************************************************************************
//	QUANTIZERS

// [Kaori-Chani] The quantizers below carry 16.16 through 64-bit arithmetic, so they hold for
// ForkUnderA's 48.16 fixed_t as they did for a 32-bit one.

// Id field widths, ahead of the ceilings sized from them; SNAP_IDGAP_MAXBYTES
// bounds the reader as well as the writer (ENTITY ID ENCODING).
#define SNAP_IDGAP_MAXBYTES		3
#define SNAP_REC_IDBYTES_RAW	2

//*****************************************************************************
//	THE MAP'S POSITION FRAME
//
// Positions cross relative to the map's origin in whole units, at a width per
// axis the server picks once per map and SnapJoin carries.

// [Kaori-Chani] A mover record's sector index: two bytes up to 65,535 sectors and four above,
// taken per map and carried in SnapJoin, so a map within the narrow width stays byte-identical.
#define SNAPMV_INDEX_NARROW	2
#define SNAPMV_INDEX_WIDE	4

#define SNAP_FRAME_NARROW		2		// bytes an axis: 16-bit whole units
#define SNAP_FRAME_WIDE			3		// bytes an axis spanning past 65,535 units
#define SNAP_FRAME_WIDEST		SNAP_FRAME_WIDE		// what sizes a buffer
#define SNAP_FRAME_MARGIN_XY	2048	// units added around the extent across
#define SNAP_FRAME_MARGIN_Z		1024	// ... and in z

// [Kaori-Chani] An occupant's generation, one byte after the net id it qualifies (v46).
#define SNAP_GEN_BYTES	1

struct SnapFrame
{
	int				origin[3];		// whole units, so a field's rounding commutes with it
	BYTE			width[3];		// bytes an axis: SNAP_FRAME_NARROW or SNAP_FRAME_WIDE
	// [Kaori-Chani] A mover record's sector index, SNAPMV_INDEX_NARROW or _WIDE: taken per
	// map as the widths above are, and carried the same way, in SnapJoin and the files.
	BYTE			indexBytes;
	// [Kaori-Chani] The bytes a generation takes after a net id, SNAP_GEN_BYTES from v46 and none
	// before, taken from the stream's version (FrameTakeVersion).
	BYTE			genBytes;
	unsigned int*	pClamped;		// bumped per value clamped into the frame; NULL counts nothing
};

namespace zx { namespace netsnapshot {

// Whether a width read from a file or a command has an encoding in this build.
inline bool FrameWidthKnown(unsigned int width)
{
	return (width == SNAP_FRAME_NARROW) || (width == SNAP_FRAME_WIDE);
}

inline SnapFrame FrameNarrow()
{
	SnapFrame f;
	for (unsigned int k = 0; k < 3; ++k)
	{
		f.origin[k] = 0;
		f.width[k] = SNAP_FRAME_NARROW;
	}
	f.indexBytes = SNAPMV_INDEX_NARROW;
	f.genBytes = SNAP_GEN_BYTES;
	f.pClamped = NULL;
	return f;
}

// Every axis wide at origin 0, for a budget that must hold in any frame.
inline SnapFrame FrameWidest()
{
	SnapFrame f = FrameNarrow();
	for (unsigned int k = 0; k < 3; ++k)
		f.width[k] = SNAP_FRAME_WIDEST;
	return f;
}

// Bytes axis k adds to a field over its narrow form: 0, or 1 when wide.
inline unsigned int FrameExtra(const SnapFrame& f, unsigned int k)
{
	return (unsigned int)f.width[k] - SNAP_FRAME_NARROW;
}

// The frame's whole-unit bounds on axis k: a signed value of its width.
inline long long FrameLo(const SnapFrame& f, unsigned int k)
{
	return (long long)f.origin[k] - (1LL << (8 * f.width[k] - 1));
}
inline long long FrameHi(const SnapFrame& f, unsigned int k)
{
	return (long long)f.origin[k] + (1LL << (8 * f.width[k] - 1)) - 1;
}

// Whole units clamped into the frame, never wrapped, and counted when clamped.
inline SDWORD FrameClamp(const SnapFrame& f, unsigned int k, long long u)
{
	const long long lo = FrameLo(f, k), hi = FrameHi(f, k);
	if ((u >= lo) && (u <= hi))
		return (SDWORD)u;
	if (f.pClamped != NULL)
		++*f.pClamped;
	return (SDWORD)((u < lo) ? lo : hi);
}

// The frame for a map's extent (whole units) within the engine's range
// [unitsMin, unitsMax]; `pOverflow` is set where an axis outgrows a wide frame.
inline SnapFrame FrameFromExtent(const long long lo[3], const long long hi[3],
	long long unitsMin, long long unitsMax, bool* pOverflow)
{
	SnapFrame f = FrameNarrow();
	if (pOverflow != NULL)
		*pOverflow = false;
	for (unsigned int k = 0; k < 3; ++k)
	{
		if (lo[k] > hi[k])
			continue;					// nothing on this axis: the narrow frame
		const long long margin = (k == 2) ? SNAP_FRAME_MARGIN_Z : SNAP_FRAME_MARGIN_XY;
		long long l = lo[k] - margin, h = hi[k] + margin;
		l = (l < unitsMin) ? unitsMin : l;
		h = (h > unitsMax) ? unitsMax : h;
		if ((l >= -32768) && (h <= 32767))
			continue;
		const long long span = h - l;
		// [Kaori-Chani] The origin is a 32-bit int in SnapFrame and on the wire, so a map centred
		// past its range clamps here rather than truncating and misplacing every position on it.
		const long long centre = l + ((span + 1) >> 1);
		const long long originMin = -2147483647LL - 1, originMax = 2147483647LL;
		f.origin[k] = (int)((centre < originMin) ? originMin : (centre > originMax) ? originMax : centre);
		if (span > 0xFFFF)
			f.width[k] = SNAP_FRAME_WIDE;
		if ((span > 0xFFFFFF) && (pOverflow != NULL))
			*pOverflow = true;
	}
	return f;
}

// Position: a unit a step, clamped into the frame and rounded to nearest, so a
// mirror scatters about the true position rather than off to one side.
inline SDWORD QuantPosIn(const SnapFrame& f, unsigned int k, fixed_t v)
{
	// [Kaori-Chani] Rounded from the floor and the fraction, since adding half a unit to
	// a 48.16 value near its limit overflows where a 32-bit one could not.
	const long long raw = (long long)v;
	return FrameClamp(f, k, (raw >> 16) + (((raw & 0xFFFF) >= 0x8000) ? 1 : 0));
}

// The same, floored, for the fields that have always floored (`x >> FRACBITS`).
inline SDWORD FloorPosIn(const SnapFrame& f, unsigned int k, fixed_t v)
{
	return FrameClamp(f, k, (long long)v >> 16);
}

// Rounded into the narrow frame at origin 0: the frameless quantizer.
inline SDWORD QuantPos(fixed_t v)
{
	return QuantPosIn(FrameNarrow(), 0, v);
}
// [Kaori-Chani] Whole units to 16.16 as a 64-bit multiply, since a 48.16 position reaches past
// 32,767 units and shifting a negative value left is undefined.
inline fixed_t DequantPos(SDWORD q) { return (fixed_t)((long long)q * 65536); }

// Quantized position to whole map units for the server's distance tests, the
// identity kept so a precision change is one edit.
inline int PosToUnits(SDWORD q) { return (int)q; }

// Angle: 12 bits (steps of ~0.088 degrees).
inline WORD QuantAngle(angle_t a) { return (WORD)(a >> 20); }
inline angle_t DequantAngle(WORD q) { return ((angle_t)q) << 20; }

// Pitch: 10 bits.
inline WORD QuantPitch(fixed_t p) { return (WORD)(((angle_t)p) >> 22); }
// [Kaori-Chani] A pitch carries signed bits, so the field sign-extends into 48.16 rather than
// zero-extending and aiming a shot into the floor.
inline fixed_t DequantPitch(WORD q) { return fixed_t::FromSignedBits(((angle_t)q) << 22); }

// The pitch the client will hold, the top 8 of its 10 bits, which every held or
// compared pitch goes through, or ANG would be dirty every frame.
inline WORD WirePitch(WORD q) { return (WORD)(q & ~(WORD)3); }

// Velocity: 1/4 unit per step, clamped to a signed 14-bit range and rounded to
// nearest in 64 bits, so zero has a symmetric band.
inline SWORD QuantVel(fixed_t v)
{
	// [Kaori-Chani] Rounded from the floor and the fraction, as QuantPosIn is.
	const SQWORD raw = (SQWORD)v;
	SDWORD q = (SDWORD)((raw >> 14) + (((raw & 0x3FFF) >= 0x2000) ? 1 : 0));
	if (q > 8191) q = 8191;
	if (q < -8192) q = -8192;
	return (SWORD)q;
}
// [Kaori-Chani] A velocity step to 16.16 as a 64-bit multiply, for the same reason as DequantPos.
inline fixed_t DequantVel(SWORD q) { return (fixed_t)((long long)q * 16384); }

// [Kaori-Chani] A velocity's remainder below its QuantVel step in 16.16 units, which the rounding
// keeps within -8192 to 8191 unless the step clamped, when it is clamped too.
inline SWORD QuantVelFrac(fixed_t v)
{
	const long long d = (long long)v - (long long)QuantVel(v) * 16384;
	return (SWORD)((d > 32767) ? 32767 : ((d < -32768) ? -32768 : d));
}

// [Kaori-Chani] The velocity a step and its remainder give, exact for any unclamped step.
inline fixed_t VelFromWire(SWORD q, SWORD frac)
{
	return (fixed_t)((long long)q * 16384 + frac);
}

// Sprite+frame: sprite index (11 bits, clamped) | frame (5 bits).
inline WORD PackSpriteFrame(WORD sprite, BYTE frame)
{
	if (sprite > 2047) sprite = 2047;
	return (WORD)((sprite << 5) | (frame & 31));
}
inline WORD SpriteFromPack(WORD sf) { return (WORD)(sf >> 5); }
inline BYTE FrameFromPack(WORD sf) { return (BYTE)(sf & 31); }

}} // namespace zx::netsnapshot

//*****************************************************************************
//	RENDER STATE PACKING
//
// Layout: translation index (16) | legacy style index (5) | alpha (6) |
//         translation TYPE (5).

#define SNAP_RS_TRANS_MASK		0xFFFFu
#define SNAP_RS_STYLE_SHIFT		16
#define SNAP_RS_STYLE_MASK		0x1Fu
#define SNAP_RS_ALPHA_SHIFT		21
#define SNAP_RS_ALPHA_MASK		0x3Fu
#define SNAP_RS_TRANSTYPE_SHIFT	27
#define SNAP_RS_TRANSTYPE_MASK	0x1Fu
// Must equal the engine's TRANSLATION_SHIFT; asserted at the capture site.
#define SNAP_RS_TRANS_SHIFT		16

#define SNAP_FRACUNIT			65536

// qstate sentinel: state not owned by the actor's own class.
#define SNAP_STATE_UNKNOWN		0xFFFF
// [MGOOOOOO] A told sprite's state for a player's kept look: any state that keeps the picture it finds.
#define SNAP_STATE_KEPT			SNAP_STATE_UNKNOWN
// [MGOOOOOO] And for another actor's that is not worn over its class's spawn sprite, as SNAP_STATE_KEPT's is: a depth no state has.
#define SNAP_STATE_KEPT_BARE	0xFFFE

// qstate = owner depth (top 3 bits) | offset into that class's OwnedStates, the
// depth saying how far up the inheritance chain the owner is.
#define SNAP_STATE_DEPTH_SHIFT	13
#define SNAP_STATE_OFFSET_MASK	0x1FFF
// 6, not 7: depth 7 at the maximum offset would pack to the 0xFFFF sentinel.
// [MGOOOOOO] Depth 6's offsets run on into the parents' frames past its own (ComputeStateCodeForChain).
#define SNAP_STATE_MAX_DEPTH	6


namespace zx { namespace netsnapshot {

// Alpha in 1/63rds, so opaque round-trips exactly (alpha >> 10 would leave
// every actor slightly translucent).
inline BYTE QuantAlpha(fixed_t alpha)
{
	if (alpha <= 0)
		return 0;
	if (alpha >= SNAP_FRACUNIT)
		return 63;
	return (BYTE)((((long long)alpha * 63) + (SNAP_FRACUNIT / 2)) / SNAP_FRACUNIT);
}

inline fixed_t DequantAlpha(BYTE a6)
{
	if (a6 >= 63)
		return SNAP_FRACUNIT;
	return (fixed_t)((((long long)a6 * SNAP_FRACUNIT) + 31) / 63);
}

inline DWORD PackRenderState(DWORD translation, BYTE styleIndex, fixed_t alpha)
{
	return (translation & SNAP_RS_TRANS_MASK)
		| (((translation >> SNAP_RS_TRANS_SHIFT) & SNAP_RS_TRANSTYPE_MASK)
			<< SNAP_RS_TRANSTYPE_SHIFT)
		| (((DWORD)styleIndex & SNAP_RS_STYLE_MASK) << SNAP_RS_STYLE_SHIFT)
		| (((DWORD)QuantAlpha(alpha) & SNAP_RS_ALPHA_MASK) << SNAP_RS_ALPHA_SHIFT);
}

inline DWORD TranslationFromState(DWORD rs)
{
	return (((rs >> SNAP_RS_TRANSTYPE_SHIFT) & SNAP_RS_TRANSTYPE_MASK)
			<< SNAP_RS_TRANS_SHIFT)
		| (rs & SNAP_RS_TRANS_MASK);
}
inline BYTE StyleIndexFromState(DWORD rs) { return (BYTE)((rs >> SNAP_RS_STYLE_SHIFT) & SNAP_RS_STYLE_MASK); }
inline fixed_t AlphaFromState(DWORD rs) { return DequantAlpha((BYTE)((rs >> SNAP_RS_ALPHA_SHIFT) & SNAP_RS_ALPHA_MASK)); }

}} // namespace zx::netsnapshot

//*****************************************************************************
//	ACTOR EFFECTS
//
// AActor::effects in a byte, as a fountain sets its own in PostBeginPlay, which
// mirrors skip; capture.cpp asserts the bits against p_effect.h's.
#define SNAP_FX_ROCKET			0x00000001
#define SNAP_FX_GRENADE			0x00000002
#define SNAP_FX_RESPAWNINVUL	0x00000020
#define SNAP_FX_VISIBILITYPULSE	0x00000040
#define SNAP_FX_VISIBILITYFLICKER 0x00000080
#define SNAP_FX_FOUNTAINMASK	0x00070000
#define SNAP_FX_FOUNTAINSHIFT	16

namespace zx { namespace netsnapshot {

inline BYTE PackEffects(DWORD effects)
{
	BYTE b = 0;
	if (effects & SNAP_FX_ROCKET)			b |= 1 << 0;
	if (effects & SNAP_FX_GRENADE)			b |= 1 << 1;
	if (effects & SNAP_FX_RESPAWNINVUL)		b |= 1 << 2;
	if (effects & SNAP_FX_VISIBILITYPULSE)	b |= 1 << 3;
	if (effects & SNAP_FX_VISIBILITYFLICKER) b |= 1 << 4;
	b |= (BYTE)(((effects & SNAP_FX_FOUNTAINMASK) >> SNAP_FX_FOUNTAINSHIFT) << 5);
	
	return b;
}

inline DWORD UnpackEffects(BYTE b)
{
	DWORD effects = 0;
	if (b & (1 << 0))	effects |= SNAP_FX_ROCKET;
	if (b & (1 << 1))	effects |= SNAP_FX_GRENADE;
	if (b & (1 << 2))	effects |= SNAP_FX_RESPAWNINVUL;
	if (b & (1 << 3))	effects |= SNAP_FX_VISIBILITYPULSE;
	if (b & (1 << 4))	effects |= SNAP_FX_VISIBILITYFLICKER;
	effects |= ((DWORD)(b >> 5) << SNAP_FX_FOUNTAINSHIFT) & SNAP_FX_FOUNTAINMASK;

	return effects;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	ENTITY RECORD LAYOUT

// Per-group change bits for the delta mask.
enum
{
	SNAPGRP_POS = 1 << 0,	// qx, qy						(4 bytes)
	SNAPGRP_ANG = 1 << 1,	// qangle, qpitch				(3 bytes)
	SNAPGRP_POSZ = 1 << 2,	// qz							(2 bytes)
	SNAPGRP_VELMISC = 1 << 4,	// qvx, qvy, qvz, misc (16), effects	(9 bytes)
	// misc is the SNAPMISC_ and SNAP_MISC_ bits below, every one of the low byte's in use.
	SNAPGRP_APPEAR = 1 << 3,	// tics, state							(2 or 4 bytes)

	// Translation, alpha and style, kept from spawn to death by most actors, so
	// apart from APPEAR, on a mask bit so lengths follow from the mask.
	SNAPGRP_RENDER = 1 << 7,

	// [Kaori-Chani] Health less the class base, the second byte's bit 1, sent only where the legacy
	// SetThingHealth is suppressed (2 or 4 bytes, format.md).
	SNAPGRP_HEALTH = 1 << 9,

	// [Kaori-Chani] The actor's TID, the second byte's bit 2, only where the legacy SetThingTID is
	// suppressed, in HEALTH's 2-or-4-byte form after it (format.md).
	SNAPGRP_TID = 1 << 10,

	// [Kaori-Chani] The flag words off the class's, the second byte's bit 3, only where the legacy
	// SetThingFlags is suppressed: a 16-bit word mask, then each set word's 4 bytes (format.md).
	SNAPGRP_FLAGS = 1 << 11,

	// [Kaori-Chani] Radius and height less the class's, the second byte's bit 5, for every
	// non-player at every level: two signed 12.4 words after FLAGS.
	SNAPGRP_SIZE = 1 << 13,

	// [Kaori-Chani] The floorclip, the second byte's bit 4, for every actor at every level: one
	// signed 12.4 word after SIZE.
	SNAPGRP_FLOORCLIP = 1 << 12,

	// [Kaori-Chani] A monster's target, the second byte's bit 7, for every monster at every level:
	// its net id in two bytes after FLOORCLIP, 0 for none.
	SNAPGRP_TARGET = 1 << 15,

	// [Kaori-Chani] A pulse's or stealth fade's anchor, the third byte's bit 1, which the mirror
	// steps itself: 9 bytes after TARGET (fade_compute.h, format.md).
	SNAPGRP_FADE = 1 << 17,

	// [Doruk-Aksoy] features/actor-refs: the actor's index, the third byte's bit 4, a group after FADE
	// in HEALTH's two forms, set on an enter only for an indexed actor (v50).
	SNAPGRP_FUAINDEX = 1 << 20,

	// [Doruk-Aksoy] features/actor-sync: the actor's synced data keys, the third byte's bit 5, after
	// every other group, on an enter only with one set (v51).
	SNAPGRP_SYNCKEYS = 1 << 21,

	SNAPGRP_ALL = SNAPGRP_POS | SNAPGRP_POSZ | SNAPGRP_ANG | SNAPGRP_VELMISC
		| SNAPGRP_APPEAR | SNAPGRP_RENDER | SNAPGRP_HEALTH | SNAPGRP_TID | SNAPGRP_FLAGS
		| SNAPGRP_SIZE | SNAPGRP_FLOORCLIP | SNAPGRP_TARGET | SNAPGRP_FADE | SNAPGRP_FUAINDEX
		| SNAPGRP_SYNCKEYS,
	SNAPGRP_GROUPMASK = SNAPGRP_ALL,

	// [Kaori-Chani] From v36 a second mask byte follows, its bits the record mask's 8 to 15; before
	// v36 this bit was SNAPGRP_ENTER itself (ReadRecordMask).
	SNAPGRP_EXT = 1 << 5,

	// An event rather than state, tested FIRST, since the type's bits overlap
	// the group flags.
	SNAPGRP_EVENT = 1 << 6,
	SNAPEV_TYPEMASK = 0x1F,		// low 5 bits carry the type when EVENT is set

	// A classId follows: enter is declared rather than inferred from presence,
	// so a disagreement about presence is reported where it happens.
	SNAPGRP_ENTER = 1 << 8,

	// [Kaori-Chani] From v41 the second byte's bit 6 announces a third, the mask's bits 16 to 23.
	// [Kaori-Chani] Before v41 that bit was SNAPGRP_EXACTVEL (ReadRecordMask).
	SNAPGRP_EXT2 = 1 << 14,

	// [Kaori-Chani] An enter's velocity remainders follow its shooter, the third byte's bit 0, set
	// only with ENTER and VELMISC and, like ENTER, not a group (SnapVelFrac).
	SNAPGRP_EXACTVEL = 1 << 16,

	// [Kaori-Chani] An enter's spawn age, the third byte's bit 2, one byte after its remainders,
	// set only with ENTER for an actor spawned before the snapshot carrying it (v42).
	SNAPGRP_SPAWNAGE = 1 << 18,

	// [Kaori-Chani] A dying actor's chain head, the third byte's bit 3: its qstate and age after an
	// enter's bytes, set only with APPEAR naming a later state of the chain (v45).
	SNAPGRP_HEAD = 1 << 19,

	// [Kaori-Chani] A missile run through its shooter's lag, the third byte's bit 6: 7 bytes after
	// the spawn age, set only with EXACTVEL (v52).
	SNAPGRP_FLIGHT = 1 << 22,

	// [Doruk-Aksoy] features/subtic: APPEAR's state's phase and carry, the third byte's bit 7, two bytes after the head, set only with APPEAR for an actor whose timing the server holds (v54).
	SNAPGRP_SUBTIC = 1 << 23,

	// [Kaori-Chani] The second byte's bits this reader knows, any other leaving the record's length
	// unknown.
	SNAPGRP_EXTKNOWN = SNAPGRP_ENTER | SNAPGRP_HEALTH | SNAPGRP_TID | SNAPGRP_FLAGS
		| SNAPGRP_SIZE | SNAPGRP_FLOORCLIP | SNAPGRP_EXT2 | SNAPGRP_TARGET,

	// [Kaori-Chani] And the third byte's.
	SNAPGRP_EXT2KNOWN = SNAPGRP_EXACTVEL | SNAPGRP_FADE | SNAPGRP_SPAWNAGE | SNAPGRP_HEAD
		| SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS | SNAPGRP_FLIGHT | SNAPGRP_SUBTIC,

};

// How many state groups exist, which per-group reports size from; the assertion
// below fails the build when a group is added without it.
#define SNAP_GROUP_COUNT		15

#define SNAP_BITCOUNT8(m)	( ((m) & 1) + (((m) >> 1) & 1) + (((m) >> 2) & 1) \
	+ (((m) >> 3) & 1) + (((m) >> 4) & 1) + (((m) >> 5) & 1) \
	+ (((m) >> 6) & 1) + (((m) >> 7) & 1) )
#define SNAP_BITCOUNT16(m)	( SNAP_BITCOUNT8((m) & 0xFF) + SNAP_BITCOUNT8(((m) >> 8) & 0xFF) )
#define SNAP_BITCOUNT24(m)	( SNAP_BITCOUNT16((m) & 0xFFFF) + SNAP_BITCOUNT8(((m) >> 16) & 0xFF) )

typedef char snap_assert_group_count[
	(SNAP_BITCOUNT24(SNAPGRP_ALL) == SNAP_GROUP_COUNT) ? 1 : -1];
// [Kaori-Chani] The mask's three bytes hold every bit, the record mask's DWORD no fourth.
typedef char snap_assert_mask_bytes[(((SNAPGRP_ALL | SNAPGRP_ENTER | SNAPGRP_EXT2KNOWN)
	& ~0xFFFFFF) == 0) ? 1 : -1];

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Group `g`'s bit in the order every per-group tally and its names keep.
inline DWORD GroupBit(unsigned int g)
{
	static const DWORD bits[SNAP_GROUP_COUNT] =
	{
		SNAPGRP_POS, SNAPGRP_POSZ, SNAPGRP_ANG, SNAPGRP_VELMISC,
		SNAPGRP_APPEAR, SNAPGRP_RENDER, SNAPGRP_HEALTH, SNAPGRP_TID, SNAPGRP_FLAGS,
		SNAPGRP_SIZE, SNAPGRP_FLOORCLIP, SNAPGRP_TARGET, SNAPGRP_FADE, SNAPGRP_FUAINDEX,
		SNAPGRP_SYNCKEYS
	};
	return bits[g];
}

}} // namespace zx::netsnapshot

// Event types, in the low 5 bits of an EVENT mask.
enum
{
	// A branch off the animation chain: its game tic, state, phase and
	// position, since the brancher's last position is often stale.
	SNAPEV_BRANCH = 0,

	// A player's view sprites: state carried on the event escape, delta'd and
	// re-sent while unacked like a record.
	SNAPEV_PSPRITE = 1,

	// The local player's authoritative block for cl_pred.cpp's replay, sent
	// whole and unquantized to the one client the delta is built for.
	SNAPEV_LOCAL = 2,

	// [Kaori-Chani] A branch event observed after its state's entry, the tics since then after its
	// tic, so an on-time one stays SNAPEV_BRANCH and a byte shorter (v43).
	SNAPEV_BRANCHAGED = 3,

	// [Kaori-Chani] A branch event seen past its chain's head: BRANCHAGED's bytes, then the head's
	// qstate and age, as a record's SNAPGRP_HEAD (v45).
	SNAPEV_BRANCHHEAD = 4,

	// [Kaori-Chani] A psprite record with an attack button down: SNAPEV_PSPRITE's bytes, then the
	// buttons and the weapon's entries, so one with neither down stays a byte shorter (v49).
	SNAPEV_PSPRITEHELD = 5,

	// [Kaori-Chani] And one of a player whose weapon has taken a jump the server told, whatever is
	// held: PSPRITEHELD's bytes, then the last jump's number (v49).
	SNAPEV_PSPRITEJUMPED = 6,

	// [Kaori-Chani] A branch event of an actor whose death or flight's end the server saw, which
	// ends the flight a client draws: BRANCHHEAD's bytes, its head age 0 for no head (v52).
	SNAPEV_BRANCHDIED = 7,

	// [Doruk-Aksoy] A death's branch whose head is where the Death began: BRANCHDIED's bytes, then the turns it took to its last branch (v53).
	SNAPEV_BRANCHWAY = 8,

	// Types 0-15 have a fixed length, an unknown one stopping the parse, and
	// 16-31 carry a length byte, so a reader skips one it does not know.
	SNAPEV_SELFDESC = 0x10,

	// A sector or polyobject mover (MOVER RECORDS, below).
	SNAPEV_MOVER = SNAPEV_SELFDESC | 0,

	// An entity's properties a script changed from its class defaults, which no group
	// carries: scale, roll and material (ENTITY PROPERTIES, below).
	SNAPEV_PROPS = SNAPEV_SELFDESC | 1,

	// [Doruk-Aksoy] A zero-tic detour no record shows: the tic and the state a SetState from outside
	// the actor's tick entered, whose chain the mirror walks for its spawners (NoteDetour).
	SNAPEV_DETOUR = SNAPEV_SELFDESC | 2,
	// [Kaori-Chani] A move the server made in a tic, its tic after the length byte, which a mirror
	// draws as a jump rather than smoothing across (TeleportedThisTic).
	SNAPEV_TELEPORT = SNAPEV_SELFDESC | 3,
	// [Kaori-Chani] The level's, its id 0 as a mover's: which of the 32 tics to its own a time
	// freezer held, sent again until acknowledged (v48, computation/freeze_compute.h).
	SNAPEV_FREEZE = SNAPEV_SELFDESC | 4,

	SNAPEV_MAX = 31
};

// A self-describing length is 1-254 in its one byte: EventBytes returns 0 for an
// unknown type, so a zero length would collide with that sentinel.
#define SNAP_EVLEN_MAX		254
// [Kaori-Chani] From v39 a length byte of 255 says two length bytes follow, which no older stream
// wrote, so a body may pass 254 bytes.
#define SNAP_EVLEN_WIDE		255
#define SNAP_EVLEN_WIDE_MAX	65535
typedef char snap_assert_selfdesc_range[
	((SNAPEV_SELFDESC == 0x10) && (SNAPEV_MAX == 0x1F)
	&& (SNAPEV_BRANCH < SNAPEV_SELFDESC) && (SNAPEV_PSPRITE < SNAPEV_SELFDESC)
	&& (SNAPEV_LOCAL < SNAPEV_SELFDESC) && (SNAPEV_BRANCHAGED < SNAPEV_SELFDESC)
	&& (SNAPEV_BRANCHHEAD < SNAPEV_SELFDESC) && (SNAPEV_BRANCHDIED < SNAPEV_SELFDESC)
	&& (SNAPEV_BRANCHWAY < SNAPEV_SELFDESC) && (SNAPEV_PSPRITEHELD < SNAPEV_SELFDESC)
	&& (SNAPEV_PSPRITEJUMPED < SNAPEV_SELFDESC)) ? 1 : -1];

// An event's header is its variable-width id plus the mask byte, so only the
// ceiling is a constant.
#define SNAP_EVENT_MASK_BYTES	1
#define SNAP_EVENT_HEADER_MAX	( SNAP_IDGAP_MAXBYTES + SNAP_EVENT_MASK_BYTES )

// Payload bytes per type in the narrow frame, for the reader and the emitter's
// buffers alike, a wide axis adding a byte per position (EventBytes).
#define SNAP_EVBYTES_BRANCH	11	// tic 2 + qstate 2 + qtics 1 + qx/qy/qz 6
#define SNAP_EVBYTES_BRANCHAGED	12	// [Kaori-Chani] And the age, after the tic (v43).
#define SNAP_EVBYTES_BRANCHHEAD	15	// [Kaori-Chani] And the head's qstate and age, last (v45).
#define SNAP_EVBYTES_BRANCHDIED	15	// [Kaori-Chani] The same bytes, whatever they hold (v52).
#define SNAP_EVBYTES_BRANCHWAY	17	// [Doruk-Aksoy] And the way's turns, last (v53).
#define SNAP_EVBYTES_PSPRITE	8	// weapon class 2 + 2 x (qstate 2 + qtics 1)
#define SNAP_EVBYTES_PSPRITEHELD	9	// [Kaori-Chani] And the buttons and entries, last (v49).
#define SNAP_EVBYTES_PSPRITEJUMPED	10	// [Kaori-Chani] And the last jump's number (v49).
#define SNAP_EVBYTES_DETOUR	5	// [Doruk-Aksoy] length 1 + tic 2 + qstate 2
#define SNAP_EVBYTES_TELEPORT	3	// [Kaori-Chani] length 1 + tic 2
#define SNAP_EVBYTES_FREEZE	7	// [Kaori-Chani] length 1 + tic 2 + the tics' bits 4
#define SNAP_EVBYTES_LOCAL	31	// flags 1 + clientTic 4 + x/y/z 12 + vel 12 + jumpTics 2
#define SNAP_EVBYTES_WIDE_EXTRA	3	// both positioned types: one byte an axis

// The mover envelope, here since SNAP_EVBYTES_MOVER sizes every event buffer,
// and BODY_MAX bounds any class's body (a polyobject's door and move is 66).
#define SNAPMV_BODY_MAX		128		// widest per-class body; asserted below
#define SNAPMV_HEADER_BYTES	5		// class 1 + flags 1 + index 2 + generation 1
#define SNAPMV_HEADER_MAX	( SNAPMV_HEADER_BYTES + SNAPMV_INDEX_WIDE - SNAPMV_INDEX_NARROW )

// The length byte is part of what the record occupies, so it is counted here.
#define SNAP_EVBYTES_MOVER	( 1 + SNAPMV_HEADER_MAX + SNAPMV_BODY_MAX )

// An entity's properties: the length byte, the flags, scale, roll, a material name with
// its own length byte, the uniform mask with four floats a set slot, and the args mask
// with four bytes a set arg.
// [Kaori-Chani] Then stencil and gravity, and a second flags byte with exact alpha, the sprite,
// the sprite offset, the view angles, the sprite angles, and a non-player's team and friend player.
// [Kaori-Chani] Then a third flags byte with a species name and its length byte, and a shooter id,
// the length being wide (three bytes) once the body passes 254.
// [Kaori-Chani] Then a count of attached lights, each an id and a definition by name, a direct
// light's look (type, colour, two radii and flags) standing in for the definition's name.
// [Kaori-Chani] Then the ThruBits groups in four bytes, and a name tag with its length byte first.
// [Kaori-Chani] Then the visible rotation's four angles in two bytes each.
// [Kaori-Chani] Then a fourth flags byte, and the members a block or script set, a mask first.
// [Kaori-Chani] Then a spawner's user variables, a count, then each word's index and bytes.
// [Kaori-Chani] Then a scripted marine's sprite override.
#define SNAP_PROPS_MATNAME_MAX	63
#define SNAP_PROPS_SPECIES_MAX	63
#define SNAP_PROPS_LIGHTS_MAX	4
#define SNAP_PROPS_LIGHTNAME_MAX	31
#define SNAP_PROPS_LIGHTLOOK	15
#define SNAP_PROPS_TAG_MAX	63
#define SNAP_PROPS_VISIBLE_ANGLES	4
#define SNAP_PROPS_MEMBER_COUNT	8
#define SNAP_PROPS_USERVARS_MAX	8
#define SNAP_EVBYTES_PROPS	( 3 + 1 + 4 + 2 + 1 + SNAP_PROPS_MATNAME_MAX \
	+ 1 + 8 * 4 * 4 + 1 + 5 * 4 + 3 + 2 + 1 + 2 + 5 + 8 + 6 + 4 + 1 + 1 \
	+ 1 + 1 + SNAP_PROPS_SPECIES_MAX + 2 + SNAP_GEN_BYTES \
	+ 1 + SNAP_PROPS_LIGHTS_MAX * (2 + 2 * SNAP_PROPS_LIGHTNAME_MAX) \
	+ 4 + 1 + SNAP_PROPS_TAG_MAX + 2 * SNAP_PROPS_VISIBLE_ANGLES \
	+ 1 + 1 + 4 * SNAP_PROPS_MEMBER_COUNT + 2 + 2 + 2 )
// [Kaori-Chani] A look no longer than a definition's name, so the widest light names one.
typedef char snap_assert_props_light_look[
	(SNAP_PROPS_LIGHTLOOK <= SNAP_PROPS_LIGHTNAME_MAX) ? 1 : -1];
// [Kaori-Chani] A wide length counts the rest of the body, so the body past it fits two bytes.
typedef char snap_assert_props_length_wide[
	(SNAP_EVBYTES_PROPS - 3 <= SNAP_EVLEN_WIDE_MAX) ? 1 : -1];
// [Kaori-Chani] The user-variable words a set carries past its envelope at most, so the widest set
// stays inside the 8192 bytes a client takes in one payload (apply.cpp).
#define SNAP_PROPS_USERWORDS_MAX	1200
typedef char snap_assert_props_userwords[(SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_PROPS
	+ 6 * SNAP_PROPS_USERWORDS_MAX <= 8192) ? 1 : -1];
// [Doruk-Aksoy] features/subtic: and with an actor's own speeds and minimums at their widest, two masks and 4 a phase each, and the weapon count, so only held weapons ever wait on the room (TimingWeaponRoom).
typedef char snap_assert_props_timing[(SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_PROPS
	+ 6 * SNAP_PROPS_USERWORDS_MAX + 2 * (8 + 4 * 31) + 1 <= 8192) ? 1 : -1];

// The largest payload any type carries, which sizes every event buffer; a
// larger new type goes here as well as in EventBytes.
#define SNAP_EVBYTES_MAX	( (SNAP_EVBYTES_PROPS > SNAP_EVBYTES_MOVER) \
	? SNAP_EVBYTES_PROPS : SNAP_EVBYTES_MOVER )
#define SNAP_MAX_EVENT_BYTES	(SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_MAX)

// A larger type left out of SNAP_EVBYTES_MAX would undersize every event
// buffer.
typedef char snap_assert_evbytes_max[
	((SNAP_EVBYTES_BRANCHHEAD + SNAP_EVBYTES_WIDE_EXTRA <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_BRANCHDIED == SNAP_EVBYTES_BRANCHHEAD)
	&& (SNAP_EVBYTES_BRANCHWAY + SNAP_EVBYTES_WIDE_EXTRA <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_PSPRITEHELD <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_PSPRITEJUMPED <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_LOCAL + SNAP_EVBYTES_WIDE_EXTRA <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_MOVER <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_PROPS <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_DETOUR <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_TELEPORT <= SNAP_EVBYTES_MAX)
	&& (SNAP_EVBYTES_FREEZE <= SNAP_EVBYTES_MAX)) ? 1 : -1];

namespace zx { namespace netsnapshot {

// Whether a type carries its own length byte; readers test this, not the range.
inline bool EventSelfDescribing(BYTE type)
{
	return ((type & SNAPEV_TYPEMASK) & SNAPEV_SELFDESC) != 0;
}

// Whether this build reads a self-describing type rather than skipping it, so a
// new type is a line here and nowhere else.
inline bool EventSelfDescKnown(BYTE type)
{
	switch (type & SNAPEV_TYPEMASK)
	{
	case SNAPEV_MOVER:	return true;
	case SNAPEV_PROPS:	return true;
	case SNAPEV_DETOUR:	return true;
	case SNAPEV_TELEPORT:	return true;
	case SNAPEV_FREEZE:	return true;
	default:			return false;
	}
}

// [Kaori-Chani] The bytes a self-describing record's length takes at `p`, one or three for a wide
// one, 0 where `avail` cuts it.
inline unsigned int EventLengthLead(const BYTE* p, unsigned int avail)
{
	if (avail < 1)
		return 0;
	if (p[0] != SNAP_EVLEN_WIDE)
		return 1;
	return (avail < 3) ? 0 : 3;
}

// [Kaori-Chani] The body length a lead of EventLengthLead's gives, a wide one's little-endian.
inline unsigned int EventLengthOf(const BYTE* p, unsigned int lead)
{
	return (lead == 3) ? ((unsigned int)p[1] | ((unsigned int)p[2] << 8)) : (unsigned int)p[0];
}

// [Doruk-Aksoy] Whether an event's type is a death's branch, its way told (v53) or not.
inline bool EventIsDeath(BYTE type)
{
	return ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHDIED)
		|| ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHWAY);
}

// [Kaori-Chani] Whether an event's type is a branch: on time, aged, past its head (v45), or a
// death's (v52).
inline bool EventIsBranch(BYTE type)
{
	return ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCH)
		|| ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHAGED)
		|| ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHHEAD)
		|| EventIsDeath(type);
}

// [Kaori-Chani] Whether an event's type is a psprite record, with a button down, a jump or neither.
inline bool EventIsPSprite(BYTE type)
{
	return ((type & SNAPEV_TYPEMASK) == SNAPEV_PSPRITE)
		|| ((type & SNAPEV_TYPEMASK) == SNAPEV_PSPRITEHELD)
		|| ((type & SNAPEV_TYPEMASK) == SNAPEV_PSPRITEJUMPED);
}

// Payload bytes for a fixed-length type in frame `f`, or 0 (never a length) for
// one this build does not know; test EventSelfDescribing first.
inline unsigned int EventBytes(const SnapFrame& f, BYTE type)
{
	const unsigned int extra = FrameExtra(f, 0) + FrameExtra(f, 1)
		+ FrameExtra(f, 2);
	switch (type & SNAPEV_TYPEMASK)
	{
	case SNAPEV_BRANCH:	return SNAP_EVBYTES_BRANCH + extra;
	case SNAPEV_BRANCHAGED:	return SNAP_EVBYTES_BRANCHAGED + extra;
	case SNAPEV_BRANCHHEAD:	return SNAP_EVBYTES_BRANCHHEAD + extra;
	case SNAPEV_BRANCHDIED:	return SNAP_EVBYTES_BRANCHDIED + extra;
	case SNAPEV_BRANCHWAY:	return SNAP_EVBYTES_BRANCHWAY + extra;
	case SNAPEV_PSPRITE:	return SNAP_EVBYTES_PSPRITE;
	case SNAPEV_PSPRITEHELD:	return SNAP_EVBYTES_PSPRITEHELD;
	case SNAPEV_PSPRITEJUMPED:	return SNAP_EVBYTES_PSPRITEJUMPED;
	case SNAPEV_LOCAL:	return SNAP_EVBYTES_LOCAL + extra;
	default:			return 0;
	}
}

}} // namespace zx::netsnapshot

// How far past the mask byte (`p`, with `avail` left) an event record reaches,
// and whether the parse can carry on (SNAPEVLEN_*, format.md).
enum { SNAPEVLEN_OK = 0, SNAPEVLEN_UNKNOWN, SNAPEVLEN_BAD };

namespace zx { namespace netsnapshot {

inline int EventRecordBytes(const SnapFrame& f, BYTE type, const BYTE* p,
	unsigned int avail, unsigned int& n, bool& bSkip)
{
	bSkip = false;
	if (EventSelfDescribing(type))
	{
		const unsigned int lead = EventLengthLead(p, avail);
		if (lead == 0)
			return SNAPEVLEN_BAD;
		const unsigned int len = EventLengthOf(p, lead);
		if ((len == 0) || ((lead + len) > avail))
			return SNAPEVLEN_BAD;
		n = lead + len;
		bSkip = (EventSelfDescKnown(type) == false);
		return SNAPEVLEN_OK;
	}
	const unsigned int fixed = EventBytes(f, type);
	if (fixed == 0)
		return SNAPEVLEN_UNKNOWN;
	if (fixed > avail)
		return SNAPEVLEN_BAD;
	n = fixed;
	return SNAPEVLEN_OK;
}

}} // namespace zx::netsnapshot

// Group widths, in write order: POS, POSZ, ANG, VELMISC, APPEAR, RENDER, HEALTH, TID, with
// POS and POSZ at their narrow-frame widths, a wide axis adding a byte.
#define SNAP_GRPB_POS		4
#define SNAP_GRPB_POSZ		2
#define SNAP_GRPB_ANG		3
#define SNAP_GRPB_VELMISC	9
// APPEAR, the one variable group, is narrow (2 bytes) or wide (4) by the top
// bit of its first byte (format.md).
#define SNAP_GRPB_APPEAR_NARROW	2
#define SNAP_GRPB_APPEAR_WIDE	4
#define SNAP_APPEAR_WIDE_FLAG	0x80
// [Kaori-Chani] From v42 the wide form's first byte's low bits are the tics its state is older
// than the snapshot carrying it, 0 on time, as a late record goes wide to carry them.
#define SNAP_APPEAR_AGE_MASK	0x7F

// The widest APPEAR, which only GroupBytes, the sizing function, takes.
#define SNAP_GRPB_APPEAR	SNAP_GRPB_APPEAR_WIDE
#define SNAP_GRPB_RENDER	4
// [Kaori-Chani] HEALTH, last and the second variable group, is narrow (2 bytes) or wide (4) by the
// low bit of its first byte, the value a signed number in the bits above it (format.md).
#define SNAP_GRPB_HEALTH_NARROW	2
#define SNAP_GRPB_HEALTH_WIDE	4
#define SNAP_HEALTH_WIDE_FLAG	0x01
#define SNAP_GRPB_HEALTH	SNAP_GRPB_HEALTH_WIDE
// [Kaori-Chani] The largest value each form holds, the smallest one below its negation.
#define SNAP_HEALTH_NARROW_MAX	16383
#define SNAP_HEALTH_WIDE_MAX	1073741823
// [Kaori-Chani] TID, after HEALTH, in the same form (VarBytes and its kin carry both).
#define SNAP_GRPB_TID_NARROW	2
#define SNAP_GRPB_TID_WIDE	4
#define SNAP_TID_WIDE_FLAG	0x01
#define SNAP_GRPB_TID	SNAP_GRPB_TID_WIDE
typedef char snap_assert_tid_form[((SNAP_GRPB_TID_NARROW == SNAP_GRPB_HEALTH_NARROW)
	&& (SNAP_GRPB_TID_WIDE == SNAP_GRPB_HEALTH_WIDE)
	&& (SNAP_TID_WIDE_FLAG == SNAP_HEALTH_WIDE_FLAG)) ? 1 : -1];
// [Kaori-Chani] FLAGS, after TID: legacy's flag words less STFlags (flags_compute.h orders
// them), as a 2-byte mask and 4 bytes for each word it sets.
#define SNAP_FLAGWORDS			14
#define SNAP_GRPB_FLAGS_MASK	2
#define SNAP_GRPB_FLAGS_WORD	4
#define SNAP_GRPB_FLAGS	(SNAP_GRPB_FLAGS_MASK + SNAP_FLAGWORDS * SNAP_GRPB_FLAGS_WORD)
#define SNAP_FLAGWORDS_ALL		((WORD)((1u << SNAP_FLAGWORDS) - 1))
// [Kaori-Chani] SIZE, after FLAGS: radius then height, each a signed 16-bit count of sixteenths.
#define SNAP_GRPB_SIZE			4
#define SNAP_SIZE_MAX			32767
// [Kaori-Chani] FLOORCLIP, after SIZE: the floorclip as a signed 16-bit count of sixteenths.
#define SNAP_GRPB_FLOORCLIP		2
// [Kaori-Chani] TARGET, after FLOORCLIP: a monster's target's net id, 0 for none, its generation
// after it from v46 (the frame's genBytes).
#define SNAP_GRPB_TARGET		2
// [Kaori-Chani] FADE, after TARGET: the kind and the direction plus one in a byte, then the
// anchor's server gametic and its exact 16.16 alpha, each in 4 bytes.
#define SNAP_GRPB_FADE			9
// [Kaori-Chani] The kinds past none (fade_compute.h's SnapFadeKind) and the alpha's ceiling.
#define SNAP_FADE_KIND_MAX		2
#define SNAP_FADE_ALPHA_MAX		0x10000
// [Doruk-Aksoy] FUAINDEX, after FADE: the index in HEALTH's two forms, 2 bytes to 16383, 4 above.
#define SNAP_GRPB_FUAINDEX		4
typedef char snap_assert_fuaindex_form[(SNAP_GRPB_FUAINDEX == SNAP_GRPB_HEALTH_WIDE) ? 1 : -1];
// [Doruk-Aksoy] Indices run below 2^20, the 24 bits the state keeps holding more.
#define SNAP_FUAINDEX_LIMIT		(1 << 20)
// [Doruk-Aksoy] SYNCKEYS, last: a byte of the keys that are set, one of those that aren't zero, by
// their places in the class's declarations, then 4 bytes for each that isn't.
#define SNAP_SYNCKEYS			8
#define SNAP_GRPB_SYNCKEYS_MASKS	2
#define SNAP_GRPB_SYNCKEYS_VALUE	4
#define SNAP_GRPB_SYNCKEYS	(SNAP_GRPB_SYNCKEYS_MASKS + SNAP_SYNCKEYS * SNAP_GRPB_SYNCKEYS_VALUE)

// [Kaori-Chani] Each word an actor's differs from its class's by, under the carried mask, which the
// state holds only as a mask and digest, the words kept beside it per id.
struct SnapFlagWords
{
	DWORD	w[SNAP_FLAGWORDS];
};

// [Doruk-Aksoy] An actor's synced values by their keys' places, 0 for one unset, whose masks alone
// the state holds.
struct SnapSyncValues
{
	SDWORD	v[SNAP_SYNCKEYS];
};

namespace zx { namespace netsnapshot {

// Bytes before APPEAR, which a reader needs before it can see APPEAR: a
// function of the mask and the map's frame, whatever APPEAR costs.
inline unsigned int GroupBytesBeforeAppear(const SnapFrame& f, DWORD mask)
{
	unsigned int n = 0;
	mask &= SNAPGRP_GROUPMASK;
	if (mask & SNAPGRP_POS)
		n += SNAP_GRPB_POS + FrameExtra(f, 0) + FrameExtra(f, 1);
	if (mask & SNAPGRP_POSZ)
		n += SNAP_GRPB_POSZ + FrameExtra(f, 2);
	if (mask & SNAPGRP_ANG)		n += SNAP_GRPB_ANG;
	if (mask & SNAPGRP_VELMISC)	n += SNAP_GRPB_VELMISC;
	return n;
}

// The widest a mask can be in frame `f`, the only length that sizes a buffer.
inline unsigned int GroupBytes(const SnapFrame& f, DWORD mask)
{
	unsigned int n = GroupBytesBeforeAppear(f, mask);
	mask &= SNAPGRP_GROUPMASK;
	if (mask & SNAPGRP_APPEAR)	n += SNAP_GRPB_APPEAR;
	if (mask & SNAPGRP_RENDER)	n += SNAP_GRPB_RENDER;
	if (mask & SNAPGRP_HEALTH)	n += SNAP_GRPB_HEALTH;
	if (mask & SNAPGRP_TID)	n += SNAP_GRPB_TID;
	if (mask & SNAPGRP_FLAGS)	n += SNAP_GRPB_FLAGS;
	if (mask & SNAPGRP_SIZE)	n += SNAP_GRPB_SIZE;
	if (mask & SNAPGRP_FLOORCLIP)	n += SNAP_GRPB_FLOORCLIP;
	if (mask & SNAPGRP_TARGET)	n += SNAP_GRPB_TARGET + f.genBytes;
	if (mask & SNAPGRP_FADE)	n += SNAP_GRPB_FADE;
	if (mask & SNAPGRP_FUAINDEX)	n += SNAP_GRPB_FUAINDEX;
	if (mask & SNAPGRP_SYNCKEYS)	n += SNAP_GRPB_SYNCKEYS;
	return n;
}

}} // namespace zx::netsnapshot

// One entity's quantized state, captured from the live actor on the server and
// decoded into the ghost on the client.
struct SnapEntityState
{
	WORD	id;				// NetID
	WORD	classId;		// getActorNetworkIndex() - same id space the legacy spawn commands use
	WORD	spriteframe;	// not on the wire, so 0 on the client; for debug output
	WORD	qangle;
	WORD	qpitch;
	// [Doruk-Aksoy] features/actor-sync: which synced keys are set, and which of those aren't zero.
	BYTE	syncSet;
	BYTE	syncNonzero;
	// Whole map units, absolute, clamped into the map's frame at capture
	// (QuantPosIn); the origin applies only on the wire.
	SDWORD	qx, qy, qz;
	SWORD	qvx, qvy, qvz;
	// [Doruk-Aksoy] The turns a lasting Death took from its head, read only with SNAP_HEAD_WAY in headAge, in padding (v53).
	WORD	wayTurns;
	DWORD	renderstate;	// RENDER STATE PACKING, above

	// Tics remaining in the current state (255: unknown or infinite), the phase
	// a resync needs so the mirror does not run late for good.
	BYTE	qtics;
	// [Doruk-Aksoy] features/subtic: APPEAR's state's phase plus one, 0 where the record carries none, in what was padding; neither hashed nor a change (v54).
	BYTE	subPhase;

	// The current state packed as above, or SNAP_STATE_UNKNOWN, sent since a
	// sprite frame is ambiguous exactly at a branch.
	WORD	qstate;
	WORD	misc;

	// AActor::effects packed, riding with misc since both are rarely dirty.
	BYTE	effects;
	// [Doruk-Aksoy] features/subtic: and its carry in 1/256 tic, in padding too (v54).
	BYTE	subCarry;

	// [Kaori-Chani] Health less the class base (QuantHealth), 0 for an actor whose record carries
	// none, a player's above all.
	SDWORD	health;

	// [Kaori-Chani] The TID (QuantTid), 0 for an actor whose record carries none, a player's above
	// all.
	SDWORD	tid;

	// [Kaori-Chani] Which flag words are off the class's, and a digest of them, both 0 for an actor
	// whose record carries none (SummarizeFlagWords).
	WORD	flagMask;
	// [Doruk-Aksoy] The synced values' generation on the server, 0 with none set, which stands for them
	// in a comparison; 1 on a client, which holds the values, and never hashed (v51).
	WORD	syncGen;
	DWORD	flagDigest;

	// [Kaori-Chani] Radius and height less the class's in sixteenths (QuantSize), 0 for an actor at
	// its class's size, a player's above all.
	SWORD	sizeR;
	SWORD	sizeH;

	// [Kaori-Chani] The floorclip in sixteenths (QuantFloorClip), 0 for an actor standing clear.
	SWORD	floorclip;

	// [Kaori-Chani] A monster's target's net id, 0 for none and for every other actor.
	WORD	target;
	// [Kaori-Chani] The occupant's generation, which an enter carries, and its target's, a change
	// with the target; 0 where a stream carries none, and neither hashed (v46).
	BYTE	generation;
	BYTE	targetGen;

	// [Kaori-Chani] A pulse's or stealth fade's anchor (fade_compute.h's SnapFade), all 0 for none.
	BYTE		fadeKind;
	signed char	fadeDir;
	SDWORD		fadeTic;
	SDWORD		fadeAlpha;

	// [Kaori-Chani] The tics APPEAR's state is older than the snapshot carrying it, and an enter's
	// actor than its spawn, 0 on time, neither hashed nor a change (v42).
	BYTE		appearAge;
	BYTE		spawnAge;
	// [Kaori-Chani] A dying actor's chain head, the state its branch entered, and the tics since,
	// from v47 plus one (HeadAgeTics), for a state past it, 0 none, not hashed nor a change (v45).
	// [Kaori-Chani] On an actor's end, the turns its Death took and 1 instead (ended.md).
	// [MGOOOOOO] With SNAP_HEAD_WAY, wayTurns says how far on its actor ended (ComputeEndSpan).
	WORD		headQState;
	BYTE		headAge;
	// [Doruk-Aksoy] features/actor-refs: the actor's index (FuaIndexOf), in the tail padding: its top
	// 8 of 24 bits, then its low 16, 0 for none (v50).
	BYTE		fuaIndexHigh;
	WORD		fuaIndexLow;
};

// [Doruk-Aksoy] Neither the index, the synced keys nor the sub-tic timing add a byte to the state, which every per-id table holds.
typedef char snap_assert_state_size[(sizeof(SnapEntityState) == 88) ? 1 : -1];

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] A state's actor index, 0 for none.
inline int FuaIndexOf(const SnapEntityState& e)
{
	return ((int)e.fuaIndexHigh << 16) | (int)e.fuaIndexLow;
}

// [Doruk-Aksoy] Stores an index into a state, one outside 0 to SNAP_FUAINDEX_LIMIT - 1 as none.
inline void SetFuaIndex(SnapEntityState& e, SDWORD n)
{
	const SDWORD v = ((n > 0) && (n < SNAP_FUAINDEX_LIMIT)) ? n : 0;
	e.fuaIndexHigh = (BYTE)(v >> 16);
	e.fuaIndexLow = (WORD)(v & 0xFFFF);
}

}} // namespace zx::netsnapshot

// A 4-bit checksum of the entity's full post-decode state in misc bits 8-11,
// which it excludes, so a field the record did not send is checked too.
#define SNAP_MISC_CHECKSUM ((WORD)0x0F00)
#define SNAP_MISC_CHECKSUM_SHIFT	8
#define SNAP_MISC_CHECKED ((WORD)~SNAP_MISC_CHECKSUM)

namespace zx { namespace netsnapshot {

inline BYTE StateChecksum(const SnapEntityState & e)
{
	DWORD h = 0;
	h ^= (DWORD)(WORD)e.qx;			h = (h << 3) | (h >> 29);
	h ^= (DWORD)(WORD)e.qy;			h = (h << 3) | (h >> 29);
	h ^= (DWORD)(WORD)e.qz;			h = (h << 3) | (h >> 29);

	// A position past 16 bits mixes in its high half; a narrow one's high half
	// is its sign extension and is skipped, so narrow checksums are unchanged.
	const SDWORD qpos[3] = { e.qx, e.qy, e.qz };
	for (unsigned int k = 0; k < 3; ++k)
	{
		if (qpos[k] != (SDWORD)(SWORD)qpos[k])
		{
			h ^= (DWORD)qpos[k] >> 16;	h = (h << 3) | (h >> 29);
		}
	}
	h ^= (DWORD)e.qangle;			h = (h << 3) | (h >> 29);
	// Pitch as the client receives it: the low 2 bits are dropped in transit,
	// so hashing them makes every entity with real pitch diverge forever.
	h ^= (DWORD)WirePitch(e.qpitch);	h = (h << 3) | (h >> 29);
	h ^= (DWORD)(WORD)e.qvx;		h = (h << 3) | (h >> 29);
	h ^= (DWORD)(WORD)e.qvy;		h = (h << 3) | (h >> 29);
	h ^= (DWORD)(WORD)e.qvz;		h = (h << 3) | (h >> 29);

	// qtics is not hashed, since it may go stale while absent.
	h ^= (DWORD)e.qstate;			h = (h << 3) | (h >> 29);
	h ^= (DWORD)e.renderstate;		h = (h << 3) | (h >> 29);
	h ^= (DWORD)e.effects;			h = (h << 3) | (h >> 29);
	// [Kaori-Chani] Health only off the class base, so a state that carries none sums as it did.
	if (e.health != 0)
	{
		h ^= (DWORD)e.health;		h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] TID only when set, so a state that carries none sums as it did.
	if (e.tid != 0)
	{
		h ^= (DWORD)e.tid;		h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] The flag words' digest only when one is off the class's, as the TID.
	if (e.flagMask != 0)
	{
		h ^= e.flagDigest;		h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] The size only off the class's, as the TID.
	if ((e.sizeR != 0) || (e.sizeH != 0))
	{
		h ^= (DWORD)(WORD)e.sizeR | ((DWORD)(WORD)e.sizeH << 16);	h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] The floorclip only when set, as the TID.
	if (e.floorclip != 0)
	{
		h ^= (DWORD)(WORD)e.floorclip;	h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] A fade's anchor only when held, as the TID.
	if (e.fadeKind != 0)
	{
		h ^= (DWORD)e.fadeKind | ((DWORD)(BYTE)e.fadeDir << 8);	h = (h << 3) | (h >> 29);
		h ^= (DWORD)e.fadeTic;		h = (h << 3) | (h >> 29);
		h ^= (DWORD)e.fadeAlpha;	h = (h << 3) | (h >> 29);
	}
	// [Kaori-Chani] The target only when set, as the TID.
	if (e.target != 0)
	{
		h ^= (DWORD)e.target;	h = (h << 3) | (h >> 29);
	}
	// [Doruk-Aksoy] The actor index only when set, as the TID.
	if (FuaIndexOf(e) != 0)
	{
		h ^= (DWORD)FuaIndexOf(e);	h = (h << 3) | (h >> 29);
	}
	// [Doruk-Aksoy] The synced keys' masks only with one set, as the TID.
	if (e.syncSet != 0)
	{
		h ^= (DWORD)e.syncSet | ((DWORD)e.syncNonzero << 8);	h = (h << 3) | (h >> 29);
	}
	h ^= (DWORD)(e.misc & SNAP_MISC_CHECKED);

	// Fold to 4 bits so every byte of the hash contributes.
	h ^= (h >> 16);
	h ^= (h >> 8);
	h ^= (h >> 4);
	return (BYTE)(h & 0x0F);
}

}} // namespace zx::netsnapshot

#define SNAP_MAXID			65536

// The appearance-suppression control group: one id in SNAP_APPEAR_EXEMPT_STRIDE
// is never suppressed, so its records measure the suppressed ones (9.2).
#define SNAP_APPEAR_EXEMPT_STRIDE	32

namespace zx { namespace netsnapshot {

inline bool AppearExempt(WORD id)
{
	return (id % SNAP_APPEAR_EXEMPT_STRIDE) == 0;
}

// Where a state flown unaided is after `tics`, from its quantized values, one
// implementation so the client's sampler and the server's suppression agree.
// accelZ is in units per tic per tic.
inline void ExtrapBallistic(const SnapEntityState& s, double tics,
	double& x, double& y, double& z, double accelZ = 0.0)
{
	x = (double)DequantPos(s.qx) + (double)DequantVel(s.qvx) * tics;
	y = (double)DequantPos(s.qy) + (double)DequantVel(s.qvy) * tics;
	z = (double)DequantPos(s.qz) + (double)DequantVel(s.qvz) * tics
		+ 0.5 * accelZ * tics * tics;
}

// The gravity class on both ends: P_ZMovement's step (z += velz, then velz -=
// g, the reverse under ZACOMPATF_OLD_ZDOOM_ZMOVEMENT) from velz `vz0` at the
// record's tic, g positive down in fixed units per tic per tic.
inline void ExtrapLaw(const SnapEntityState& s, double vz0, double tics,
	double g, bool bOldZ, double& x, double& y, double& z)
{
	x = (double)DequantPos(s.qx) + (double)DequantVel(s.qvx) * tics;
	y = (double)DequantPos(s.qy) + (double)DequantVel(s.qvy) * tics;
	z = (double)DequantPos(s.qz) + vz0 * tics
		- 0.5 * g * tics * (bOldZ ? (tics + 1.0) : (tics - 1.0));
}

}} // namespace zx::netsnapshot

// How long (400 ms) the server may withhold a ballistic missile's position,
// which must stay below the client's cap, fua_csnap_missile_extrap.
#define SNAP_BALLISTIC_MAX_TICS	14
// [Kaori-Chani] The tics a client carries one at the least: four such waits, each sent the tic
// after, and five more for the link's spread and the frame's. Two lost in a row take three, and a
// cut that starts the beat over up to one more, as it can end just after a send it lost.
#define SNAP_BALLISTIC_CARRY_TICS	(4 * (SNAP_BALLISTIC_MAX_TICS + 1) + 5)

// Datagrams a missing one may trail the newest before it counts as lost, one
// window for the server's fold and repair and the client's checksum.
#define SNAP_REORDER_WINDOW		8

// [Kaori-Chani] The datagram header's payload size, whose two top bits mark its frame's first and
// last datagram, so a client knows which tics a missing one may be of (v52).
#define SNAP_SIZE_MASK			0x3FFF
#define SNAP_SIZE_FIRST			0x4000
#define SNAP_SIZE_LAST			0x8000

// misc bit 0, a corpse, which a mirror cannot derive since it never runs the
// A_NoBlocking that clears MF_SOLID.
#define SNAPMISC_CORPSE		(1 << 0)

// The rest of misc's low byte, named so no bit is handed out twice.
#define SNAPMISC_INVISIBLE	((WORD)(1 << 1))
#define SNAPMISC_FLOORCLIP	((WORD)(1 << 2))
#define SNAPMISC_WATERSHIFT	3					// two bits, 3-4
#define SNAPMISC_WATERMASK	((WORD)(3 << SNAPMISC_WATERSHIFT))

// misc bits 5 and 6, set in the capture pass: velocity has held (ballistic), or
// the same population turning (steering).
#define SNAP_MISC_BALLISTIC	((WORD)(1 << 5))
#define SNAP_MISC_STEERING	((WORD)(1 << 6))

// [Kaori-Chani] misc bit 7, the last spare: MF_FRIENDLY, set only where the legacy flag commands
// are suppressed, its one carrier, as 3b's flags group leaves it out.
#define SNAPMISC_FRIENDLY	((WORD)(1 << 7))

namespace zx { namespace netsnapshot {

// Whether either missile bit is set; the two bits are a three-way class, read
// only through these predicates.
inline bool MissileFlagged(WORD misc)
{
	return (misc & (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING)) != 0;
}

// Whether the client may extrapolate it at all: true for both ballistic forms.
inline bool IsBallistic(WORD misc)
{
	return (misc & SNAP_MISC_BALLISTIC) != 0;
}

// Ballistic, and with a constant Z acceleration the client must add.
inline bool IsGravBallistic(WORD misc)
{
	return (misc & (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING))
		== (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
}

// Whether the server may withhold its position: straight flight only, since a
// gravity path on the client is an approximation.
inline bool IsSuppressible(WORD misc)
{
	return (misc & (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING)) == SNAP_MISC_BALLISTIC;
}

// Turning, or not yet proven: stepped.
inline bool IsSteering(WORD misc)
{
	return (misc & (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING)) == SNAP_MISC_STEERING;
}

}} // namespace zx::netsnapshot

// misc bits 12-15: a player's crouch from standing (0) to the floor (15), sent
// as the value, since clients integrating the direction diverged.
#define SNAPMISC_CROUCH_SHIFT	12
#define SNAPMISC_CROUCH_MASK	((WORD)(0xF << SNAPMISC_CROUCH_SHIFT))
// [Kaori-Chani] misc bit 12 on a non-player: a burrow run now, as only a player has a crouch, or
// with neither missile bit, which a missile in flight always has one of, its actor's end.
#define SNAPMISC_BURROWING	((WORD)(1 << SNAPMISC_CROUCH_SHIFT))
// [Kaori-Chani] misc bits 13-14 on a non-player: the death entry its explosion took (SNAPDEATH_*).
#define SNAPMISC_DEATHENTRY_SHIFT	13
#define SNAPMISC_DEATHENTRY_MASK	((WORD)(3 << SNAPMISC_DEATHENTRY_SHIFT))
// [Kaori-Chani] misc bit 15 on a non-player: something rides it, a sticky host's StuckCount, which
// a client's own count misses for a stick that came before its mirror (v42).
#define SNAPMISC_RIDDEN		((WORD)(1 << 15))

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a non-player's record says its server destroyed it, and one's misc made to
// say so, its death entry gone where it has no Death to run (ended.md).
inline bool RecordEnds(bool bPlayer, WORD misc)
{
	return (bPlayer == false) && ((misc & SNAPMISC_BURROWING) != 0)
		&& (MissileFlagged(misc) == false);
}
inline WORD EndMisc(WORD misc, bool bDeath)
{
	misc &= (WORD)~(SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	if (bDeath == false)
		misc &= (WORD)~SNAPMISC_DEATHENTRY_MASK;
	return (WORD)(misc | SNAPMISC_BURROWING);
}

// crouchfactor to and from the 4-bit value, FRACUNIT passed in since this
// header includes no engine header.
inline WORD QuantCrouch(int crouchfactor, int fracUnit)
{
	const int half = fracUnit / 2;
	if (crouchfactor >= fracUnit)
		return 0;
	if (crouchfactor <= half)
		return 0xF;
	// Round to nearest across 15 intervals, so a value one step off the floor
	// cannot read as the floor.
	const int span = fracUnit - half;
	const int q = ((fracUnit - crouchfactor) * 15 + (span / 2)) / span;
	return (WORD)((q < 0) ? 0 : ((q > 0xF) ? 0xF : q));
}

inline int CrouchFromWire(WORD q, int fracUnit)
{
	const int half = fracUnit / 2;
	if (q == 0)
		return fracUnit;
	if (q >= 0xF)
		return half;
	return fracUnit - (((int)q * (fracUnit - half)) / 15);
}

// The one definition of what changed, against the previous capture or
// `believed`, covering exactly the fields StateChecksum hashes.
inline DWORD DiffMask(const SnapEntityState& a, const SnapEntityState& b)
{
	DWORD mask = 0;
	if (a.qx != b.qx || a.qy != b.qy)							mask |= SNAPGRP_POS;
	// Z apart: it is unchanged on most position records.
	if (a.qz != b.qz)											mask |= SNAPGRP_POSZ;
	// Pitch at wire precision: the reference holds it truncated by the codec
	// round trip, so comparing all ten bits dirties ANG forever.
	if (a.qangle != b.qangle
		|| WirePitch(a.qpitch) != WirePitch(b.qpitch))	mask |= SNAPGRP_ANG;
	if (a.qvx != b.qvx || a.qvy != b.qvy || a.qvz != b.qvz)		mask |= SNAPGRP_VELMISC;
	if (a.qstate != b.qstate)									mask |= SNAPGRP_APPEAR;
	// Its own group, so an animation record does not carry four unchanged bytes.
	if (a.renderstate != b.renderstate)							mask |= SNAPGRP_RENDER;
	if (a.misc != b.misc || a.effects != b.effects)				mask |= SNAPGRP_VELMISC;
	if (a.health != b.health)									mask |= SNAPGRP_HEALTH;
	if (a.tid != b.tid)											mask |= SNAPGRP_TID;
	if (a.flagMask != b.flagMask || a.flagDigest != b.flagDigest)	mask |= SNAPGRP_FLAGS;
	if (a.sizeR != b.sizeR || a.sizeH != b.sizeH)				mask |= SNAPGRP_SIZE;
	if (a.floorclip != b.floorclip)								mask |= SNAPGRP_FLOORCLIP;
	if ((a.target != b.target) || (a.targetGen != b.targetGen))	mask |= SNAPGRP_TARGET;
	if ((a.fadeKind != b.fadeKind) || (a.fadeDir != b.fadeDir) || (a.fadeTic != b.fadeTic)
		|| (a.fadeAlpha != b.fadeAlpha))						mask |= SNAPGRP_FADE;
	if (FuaIndexOf(a) != FuaIndexOf(b))							mask |= SNAPGRP_FUAINDEX;
	if (a.syncGen != b.syncGen)									mask |= SNAPGRP_SYNCKEYS;
	return mask;
}

// [MGOOOOOO] What a missile's new velocity takes along: its place, even one it has stood at, as a client flies it on from the tic that was told on, but for the gravity class, whose law tells both.
inline DWORD LaunchOwes(const SnapEntityState& has, const SnapEntityState& cur)
{
	const bool bTurned = (has.qvx != cur.qvx) || (has.qvy != cur.qvy) || (has.qvz != cur.qvz);
	return (bTurned && MissileFlagged(cur.misc) && (IsGravBallistic(cur.misc) == false)) ? (DWORD)SNAPGRP_POS : 0;
}

// [MGOOOOOO] What an actor's last record owes one who holds `has`: its state too, whose way goes with it, even where that was in it already, until told of the end.
inline DWORD EndOwes(const SnapEntityState& has, const SnapEntityState& end)
{
	return DiffMask(has, end) | (RecordEnds(false, has.misc) ? 0 : (DWORD)SNAPGRP_APPEAR);
}

// [Kaori-Chani] An enter's mask: every group, HEALTH only off the class base, TID, FLOORCLIP,
// TARGET, FADE, FUAINDEX and SYNCKEYS only when set, and FLAGS and SIZE only off the class's.
inline DWORD EnterMask(const SnapEntityState& e)
{
	DWORD mask = (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER);
	if (e.health == 0)
		mask &= ~(DWORD)SNAPGRP_HEALTH;
	if (e.tid == 0)
		mask &= ~(DWORD)SNAPGRP_TID;
	if (e.flagMask == 0)
		mask &= ~(DWORD)SNAPGRP_FLAGS;
	if ((e.sizeR == 0) && (e.sizeH == 0))
		mask &= ~(DWORD)SNAPGRP_SIZE;
	if (e.floorclip == 0)
		mask &= ~(DWORD)SNAPGRP_FLOORCLIP;
	if (e.target == 0)
		mask &= ~(DWORD)SNAPGRP_TARGET;
	if (e.fadeKind == 0)
		mask &= ~(DWORD)SNAPGRP_FADE;
	if (FuaIndexOf(e) == 0)
		mask &= ~(DWORD)SNAPGRP_FUAINDEX;
	if (e.syncSet == 0)
		mask &= ~(DWORD)SNAPGRP_SYNCKEYS;
	return mask;
}

// [Kaori-Chani] Where an enter's groups land, on the client and in the server's sent and believed
// views alike: zero but its id and class, so a group it leaves out is never a previous occupant's.
inline void StartEnter(SnapEntityState& held, WORD id, WORD classId)
{
	memset(&held, 0, sizeof(held));
	held.id = id;
	held.classId = classId;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	RECORD CODEC
//
// One implementation of the record layout for every producer and consumer:
// the server's capture pass, the client's decoder and the offline drivers.

// The worst narrow-frame record: id 3, mask 3 (an enter's third byte), classId 2 and its
// generation 1, target 3, the velocity remainders 6, the spawn age 1, the flight 7, the head 5
// with a Death's way, the sub-tic timing 2, and 148 for the groups (POS 4, POSZ 2, ANG 3,
// VELMISC 9, APPEAR 4, RENDER 4, HEALTH 4, TID 4, FLAGS 58, SIZE 4, FLOORCLIP 2, TARGET 3, FADE 9, FUAINDEX 4, SYNCKEYS 34).
#define SNAP_MAX_RECORD_BYTES_NARROW	181
typedef char snap_assert_max_record[
	(SNAP_MAX_RECORD_BYTES_NARROW == (SNAP_IDGAP_MAXBYTES + 3 + 3 + 3 + 6 + 1 + 7 + 5 + 2 + 148)) ? 1
	: -1];
typedef char snap_assert_max_flags[((SNAP_GRPB_FLAGS == 58) && (SNAP_GRPB_SIZE == 4)
	&& (SNAP_GRPB_FLOORCLIP == 2) && (SNAP_GRPB_TARGET == 2) && (SNAP_GRPB_FADE == 9)
	&& (SNAP_GRPB_FUAINDEX == 4) && (SNAP_GRPB_SYNCKEYS == 34)) ? 1 : -1];

// What sizes a record buffer: the narrow worst case with every axis wide, so
// it bounds every record in every frame.
#define SNAP_MAX_RECORD_BYTES	( SNAP_MAX_RECORD_BYTES_NARROW \
	+ 3 * (SNAP_FRAME_WIDEST - SNAP_FRAME_NARROW) )

namespace zx { namespace netsnapshot {

// The worst case in frame `f`, for a budget test: the buffer constant would
// stop a narrow map's budget short.
inline unsigned int RecordBytesMax(const SnapFrame& f)
{
	return SNAP_MAX_RECORD_BYTES_NARROW + FrameExtra(f, 0) + FrameExtra(f, 1)
		+ FrameExtra(f, 2);
}

}} // namespace zx::netsnapshot

// An enter's classId with this bit is followed by the shooter's 2-byte NetID,
// read from the record, never the class, and every reader masks it off.
#define SNAP_CLASS_TARGET	0x8000
#define SNAP_CLASS_MASK		0x7FFF

namespace zx { namespace netsnapshot {
// [Kaori-Chani] An enter's classId and shooter, each followed by its generation from v46 (the
// frame's genBytes).
inline unsigned int EnterHeadBytes(const SnapFrame& f, bool bTarget)
{
	return 2u + f.genBytes + (bTarget ? (2u + f.genBytes) : 0u);
}
}} // namespace zx::netsnapshot

// [Kaori-Chani] A missile's velocity remainders below VELMISC's steps (QuantVelFrac), x, y and z,
// which an enter at level 3 carries after its shooter so the mirror holds the exact velocity.
namespace zx { namespace netsnapshot {
struct SnapVelFrac
{
	SWORD	v[3];
	// [Kaori-Chani] A missile run through its shooter's lag: how far back its muzzle is, in half
	// units (ComputeFlightQuant), and the tics it flew from there, 0 for none.
	// [MGOOOOOO] With the cut of its first stay in the two highest bits (ComputeFlightPack).
	SWORD	from[3];
	BYTE	tics;
};
}} // namespace zx::netsnapshot
#define SNAP_ENTER_VELFRAC_BYTES	6
// [Kaori-Chani] An enter's spawn age, after its remainders where it has them (v42).
#define SNAP_ENTER_SPAWNAGE_BYTES	1
// [Kaori-Chani] An enter's flight, after its spawn age: three words and the tics (v52).
#define SNAP_ENTER_FLIGHT_BYTES	7
// [Kaori-Chani] A record's chain head, qstate 2 and age 1, after an enter's bytes (v45).
#define SNAP_RECORD_HEAD_BYTES	3
// [Doruk-Aksoy] The head age's top bit, for a head where a Death began, and the turns after it to its last branch (v53).
#define SNAP_HEAD_WAY	0x80
#define SNAP_RECORD_WAY_BYTES	2
namespace zx { namespace netsnapshot {
inline bool HeadTellsWay(BYTE headAge) { return (headAge & SNAP_HEAD_WAY) != 0; }
}} // namespace zx::netsnapshot
// [Doruk-Aksoy] features/subtic: a record's phase 1 and carry 1, after the head (v54).
#define SNAP_RECORD_SUBTIC_BYTES	2

// The widest thing one emit descriptor holds: the per-client emitter keeps
// entity records and events in one list, and an event can be the longer.
#define SNAP_MAX_EMIT_BYTES	( (SNAP_MAX_RECORD_BYTES > SNAP_MAX_EVENT_BYTES) \
	? SNAP_MAX_RECORD_BYTES : SNAP_MAX_EVENT_BYTES )
typedef char snap_assert_emit_bytes[
	((SNAP_MAX_EMIT_BYTES >= SNAP_MAX_RECORD_BYTES)
	&& (SNAP_MAX_EMIT_BYTES >= SNAP_MAX_EVENT_BYTES)) ? 1 : -1];

namespace zx { namespace netsnapshot {

// --- little-endian primitives ---
inline WORD Read16(const BYTE* p) { return (WORD)(p[0] | (p[1] << 8)); }
inline DWORD Read32(const BYTE* p)
{
	return (DWORD)(p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24));
}
// [Kaori-Chani] An absolute 32-bit 16.16 field off the wire holds a signed value in its bits, so it
// sign-extends into a 48.16 fixed_t rather than zero-extending a negative into a huge positive.
inline fixed_t ReadFixed32(const BYTE* p) { return fixed_t::FromSignedBits(Read32(p)); }
inline void Put16(BYTE* p, WORD v) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); }

inline void Put32(BYTE* p, DWORD v) { Put16(p, (WORD)v); Put16(p + 2, (WORD)(v >> 16)); }

// A signed value in `bytes` little-endian bytes (2 to 5), and back.
inline void PutSigned(BYTE* p, long long v, unsigned int bytes)
{
	for (unsigned int i = 0; i < bytes; ++i)
		p[i] = (BYTE)(v >> (8 * i));
}
inline long long ReadSigned(const BYTE* p, unsigned int bytes)
{
	unsigned long long u = 0;
	for (unsigned int i = 0; i < bytes; ++i)
		u |= (unsigned long long)p[i] << (8 * i);
	const unsigned int shift = 64 - 8 * bytes;
	return (long long)(u << shift) >> shift;
}

// A quantized position on axis k, already in the frame, written relative to the
// origin, signed in the axis's width.
inline unsigned int PosBytes(const SnapFrame& f, unsigned int k)
{
	return f.width[k];
}
// The sum and difference wrap through DWORD, since a hostile origin can sit
// anywhere in an int and overflow is undefined.
inline SDWORD PosRel(const SnapFrame& f, unsigned int k, SDWORD q)
{
	return (SDWORD)((DWORD)q - (DWORD)f.origin[k]);
}
inline SDWORD PosAbs(const SnapFrame& f, unsigned int k, SDWORD rel)
{
	return (SDWORD)((DWORD)rel + (DWORD)f.origin[k]);
}
inline unsigned int PutPosIn(BYTE* p, const SnapFrame& f, unsigned int k, SDWORD q)
{
	PutSigned(p, PosRel(f, k, q), PosBytes(f, k));
	return PosBytes(f, k);
}
inline SDWORD ReadPosIn(const BYTE* p, const SnapFrame& f, unsigned int k)
{
	return PosAbs(f, k, (SDWORD)ReadSigned(p, PosBytes(f, k)));
}

// A full-precision position on axis k, 16.16 relative to the frame's origin:
// the axis's width in whole units and two bytes of fraction, clamped into the
// frame and counted when clamped.
inline unsigned int FixedBytes(const SnapFrame& f, unsigned int k)
{
	return f.width[k] + 2;
}
// The origin as 16.16, multiplied rather than shifted, since a negative value
// shifted left is undefined.
inline long long OriginFixed(const SnapFrame& f, unsigned int k)
{
	return (long long)f.origin[k] * 65536;
}
inline unsigned int PutFixedIn(BYTE* p, const SnapFrame& f, unsigned int k, fixed_t v)
{
	const long long rel = (long long)v - OriginFixed(f, k);
	const long long hi = (1LL << (8 * FixedBytes(f, k) - 1)) - 1, lo = -hi - 1;
	if (((rel < lo) || (rel > hi)) && (f.pClamped != NULL))
		++*f.pClamped;
	PutSigned(p, (rel < lo) ? lo : (rel > hi) ? hi : rel, FixedBytes(f, k));
	return FixedBytes(f, k);
}
inline fixed_t ReadFixedIn(const BYTE* p, const SnapFrame& f, unsigned int k)
{
	return (fixed_t)(ReadSigned(p, FixedBytes(f, k)) + OriginFixed(f, k));
}

//*****************************************************************************
//	ENTITY ID ENCODING
//
// A record's id is a varint of its gap mod 2^16 from the previous record's, the
// first in a payload raw, so each datagram decodes alone.

// Bytes a gap costs, a function of the gap alone.
inline unsigned int IdGapBytes(unsigned int gap)
{
	if (gap < 0x80)		return 1;
	if (gap < 0x4000)	return 2;
	return 3;
}

inline unsigned int PutIdGap(BYTE* p, unsigned int gap)
{
	unsigned int n = 0;
	while (gap >= 0x80)
	{
		p[n++] = (BYTE)(gap | 0x80);
		gap >>= 7;
	}
	p[n++] = (BYTE)gap;
	return n;
}

// Bytes consumed, or 0 for a gap cut short by `avail` or longer than the three
// bytes a 16-bit gap needs.
inline unsigned int ReadIdGap(const BYTE* p, unsigned int avail,
	unsigned int& gap)
{
	unsigned int v = 0, shift = 0, n = 0;
	while ((n < avail) && (n < SNAP_IDGAP_MAXBYTES))
	{
		const BYTE b = p[n++];
		v |= ((unsigned int)(b & 0x7F)) << shift;
		if ((b & 0x80) == 0)
		{
			gap = v & 0xFFFF;
			return n;
		}
		shift += 7;
	}
	gap = 0;
	return 0;
}

}} // namespace zx::netsnapshot

// The previous record's id while one payload is written or read, advanced by
// each writer and reader itself.
struct SnapIdCursor
{
	WORD	prev;
	bool	first;
};

namespace zx { namespace netsnapshot {

inline void IdCursorReset(SnapIdCursor& c)
{
	c.prev = 0;
	c.first = true;
}

inline unsigned int RecordIdBytes(WORD id, const SnapIdCursor& c)
{
	return c.first ? SNAP_REC_IDBYTES_RAW
		: IdGapBytes((unsigned int)(WORD)(id - c.prev));
}

inline unsigned int WriteRecordId(BYTE* p, WORD id, SnapIdCursor& c)
{
	unsigned int n;
	if (c.first)
	{
		Put16(p, id);
		n = SNAP_REC_IDBYTES_RAW;
	}
	else
	{
		n = PutIdGap(p, (unsigned int)(WORD)(id - c.prev));
	}
	c.prev = id;
	c.first = false;
	return n;
}

// Bytes consumed, or 0 on a truncated or malformed id, which leaves the cursor
// as it was.
inline unsigned int ReadRecordId(const BYTE* p, unsigned int avail,
	WORD& id, SnapIdCursor& c)
{
	unsigned int n;
	if (c.first)
	{
		if (avail < SNAP_REC_IDBYTES_RAW)
			return 0;
		id = Read16(p);
		n = SNAP_REC_IDBYTES_RAW;
	}
	else
	{
		unsigned int gap = 0;
		n = ReadIdGap(p, avail, gap);
		if (n == 0)
			return 0;
		id = (WORD)(c.prev + gap);
	}
	c.prev = id;
	c.first = false;
	return n;
}

// Whether a state fits the narrow APPEAR form, both sentinels (qstate 0xFFFF,
// qtics 255) going wide.
// [Kaori-Chani] And a late one, whose age only the wide form's first byte holds.
inline bool AppearIsNarrow(const SnapEntityState& e)
{
	return ((e.qstate >> SNAP_STATE_DEPTH_SHIFT) == 0)
		&& ((e.qstate & SNAP_STATE_OFFSET_MASK) < 256)
		&& (e.qtics < 128) && (e.appearAge == 0);
}

inline unsigned int AppearBytes(const SnapEntityState& e)
{
	return AppearIsNarrow(e) ? SNAP_GRPB_APPEAR_NARROW
		: SNAP_GRPB_APPEAR_WIDE;
}

// [Kaori-Chani] Health as the wire carries it: its difference from the class base both sides
// compute, clamped into the wide form, which a difference past a billion alone would leave.
inline SDWORD QuantHealth(int health, int base)
{
	const long long d = (long long)health - (long long)base;
	if (d > SNAP_HEALTH_WIDE_MAX)
		return SNAP_HEALTH_WIDE_MAX;
	if (d < -(long long)SNAP_HEALTH_WIDE_MAX - 1)
		return -SNAP_HEALTH_WIDE_MAX - 1;
	return (SDWORD)d;
}

// [Kaori-Chani] A TID as the wire carries it, clamped into the wide form like health, which a TID
// past a billion alone would leave.
inline SDWORD QuantTid(int tid)
{
	if (tid > SNAP_HEALTH_WIDE_MAX)
		return SNAP_HEALTH_WIDE_MAX;
	if (tid < -SNAP_HEALTH_WIDE_MAX - 1)
		return -SNAP_HEALTH_WIDE_MAX - 1;
	return (SDWORD)tid;
}

// [Kaori-Chani] A radius or height as SIZE carries it: its difference from the class's in
// sixteenths, rounded to nearest and clamped, so an actor at its class's size sends 0.
inline SWORD QuantSize(fixed_t v, fixed_t cls)
{
	// [Kaori-Chani] Rounded from the floor and the fraction, as QuantPosIn is.
	const long long d = (long long)v - (long long)cls;
	const long long q = (d >> 12) + (((d & 0xFFF) >= 0x800) ? 1 : 0);
	if (q > SNAP_SIZE_MAX)
		return (SWORD)SNAP_SIZE_MAX;
	if (q < -SNAP_SIZE_MAX - 1)
		return (SWORD)(-SNAP_SIZE_MAX - 1);
	return (SWORD)q;
}

// [Kaori-Chani] The radius or height SIZE gives, the class's plus the difference, never below 0.
inline fixed_t SizeFromWire(fixed_t cls, SWORD q)
{
	const long long v = (long long)cls + (long long)q * 4096;
	return (fixed_t)((v < 0) ? 0 : v);
}

// [Kaori-Chani] A floorclip as FLOORCLIP carries it, in sixteenths rounded and clamped as SIZE's.
inline SWORD QuantFloorClip(fixed_t clip)
{
	return QuantSize(clip, 0);
}

// [Kaori-Chani] The floorclip FLOORCLIP gives, negative as well, since nothing bounds one below.
inline fixed_t FloorClipFromWire(SWORD q)
{
	return (fixed_t)((long long)q * 4096);
}

// [Kaori-Chani] Whether a value in HEALTH's and TID's shared form fits its narrow width.
inline bool VarIsNarrow(SDWORD q)
{
	return (q >= -SNAP_HEALTH_NARROW_MAX - 1) && (q <= SNAP_HEALTH_NARROW_MAX);
}

// [Kaori-Chani] The bytes a value takes in the shared form.
inline unsigned int VarBytes(SDWORD q)
{
	return VarIsNarrow(q) ? SNAP_GRPB_HEALTH_NARROW : SNAP_GRPB_HEALTH_WIDE;
}

// [Kaori-Chani] The bytes a value in the shared form takes, from its first byte.
inline unsigned int VarBytesAt(BYTE first)
{
	return ((first & SNAP_HEALTH_WIDE_FLAG) != 0) ? SNAP_GRPB_HEALTH_WIDE : SNAP_GRPB_HEALTH_NARROW;
}

// [Kaori-Chani] Writes a value in the shared form, returning its bytes.
inline unsigned int PutVar(BYTE* p, SDWORD q)
{
	if (VarIsNarrow(q))
	{
		Put16(p, (WORD)((DWORD)q << 1));
		return SNAP_GRPB_HEALTH_NARROW;
	}
	Put32(p, ((DWORD)q << 1) | SNAP_HEALTH_WIDE_FLAG);
	return SNAP_GRPB_HEALTH_WIDE;
}

// [Kaori-Chani] Reads a value in the shared form, the caller having checked its bytes.
inline SDWORD ReadVar(const BYTE* p)
{
	return ((p[0] & SNAP_HEALTH_WIDE_FLAG) == 0) ? ((SDWORD)(SWORD)Read16(p) >> 1)
		: ((SDWORD)Read32(p) >> 1);
}

// [Kaori-Chani] The bytes a FLAGS group with this word mask takes, every bit of it counted, so a
// reader skips a word a newer writer adds.
inline unsigned int FlagGroupBytes(WORD flagMask)
{
	return SNAP_GRPB_FLAGS_MASK + SNAP_BITCOUNT16(flagMask) * SNAP_GRPB_FLAGS_WORD;
}

// [Kaori-Chani] A state's mask and digest of its flag words, both 0 when none is set, so a state
// that carries no flags sums and compares as one zeroed.
inline void SummarizeFlagWords(const SnapFlagWords& fw, WORD& mask, DWORD& digest)
{
	mask = 0;
	DWORD h = 0x811C9DC5u;
	for (unsigned int k = 0; k < SNAP_FLAGWORDS; ++k)
	{
		if (fw.w[k] == 0)
			continue;
		mask |= (WORD)(1u << k);
		h = (h ^ k) * 0x01000193u;
		h = (h ^ fw.w[k]) * 0x01000193u;
	}
	digest = (mask != 0) ? (h ^ (h >> 16)) : 0;
}

// [Doruk-Aksoy] The bytes a SYNCKEYS group takes with these keys not zero.
inline unsigned int SyncKeyBytes(BYTE nonzero)
{
	return SNAP_GRPB_SYNCKEYS_MASKS + SNAP_BITCOUNT8(nonzero) * SNAP_GRPB_SYNCKEYS_VALUE;
}

// What the writer will emit for this state, which is what a census adds up.
inline unsigned int GroupBytesFor(const SnapFrame& f, DWORD mask,
	const SnapEntityState& e)
{
	unsigned int n = GroupBytesBeforeAppear(f, mask);
	if (mask & SNAPGRP_APPEAR)
		n += AppearBytes(e);
	if (mask & SNAPGRP_RENDER)
		n += SNAP_GRPB_RENDER;
	if (mask & SNAPGRP_HEALTH)
		n += VarBytes(e.health);
	if (mask & SNAPGRP_TID)
		n += VarBytes(e.tid);
	if (mask & SNAPGRP_FLAGS)
		n += FlagGroupBytes((WORD)(e.flagMask & SNAP_FLAGWORDS_ALL));
	if (mask & SNAPGRP_SIZE)
		n += SNAP_GRPB_SIZE;
	if (mask & SNAPGRP_FLOORCLIP)
		n += SNAP_GRPB_FLOORCLIP;
	if (mask & SNAPGRP_TARGET)
		n += SNAP_GRPB_TARGET + f.genBytes;
	if (mask & SNAPGRP_FADE)
		n += SNAP_GRPB_FADE;
	if (mask & SNAPGRP_FUAINDEX)
		n += VarBytes(FuaIndexOf(e));
	if (mask & SNAPGRP_SYNCKEYS)
		n += SyncKeyBytes((BYTE)(e.syncNonzero & e.syncSet));
	return n;
}

// What a reader must consume, from the bytes in hand, or false for a record
// truncated within `avail`.
inline bool GroupBytesRead(const SnapFrame& f, DWORD mask, const BYTE* p,
	unsigned int avail, unsigned int& n)
{
	const unsigned int pre = GroupBytesBeforeAppear(f, mask);
	unsigned int total = pre;
	if (mask & SNAPGRP_APPEAR)
	{
		if ((pre + 1) > avail)
			return false;			// cannot even see APPEAR's first byte
		total += ((p[pre] & SNAP_APPEAR_WIDE_FLAG) != 0)
			? SNAP_GRPB_APPEAR_WIDE : SNAP_GRPB_APPEAR_NARROW;
	}
	if (mask & SNAPGRP_RENDER)
		total += SNAP_GRPB_RENDER;
	if (mask & SNAPGRP_HEALTH)
	{
		if ((total + 1) > avail)
			return false;			// cannot even see HEALTH's first byte
		total += VarBytesAt(p[total]);
	}
	if (mask & SNAPGRP_TID)
	{
		if ((total + 1) > avail)
			return false;			// [Kaori-Chani] nor TID's
		total += VarBytesAt(p[total]);
	}
	if (mask & SNAPGRP_FLAGS)
	{
		if ((total + SNAP_GRPB_FLAGS_MASK) > avail)
			return false;			// [Kaori-Chani] nor FLAGS' word mask
		total += FlagGroupBytes(Read16(p + total));
	}
	if (mask & SNAPGRP_SIZE)
		total += SNAP_GRPB_SIZE;
	if (mask & SNAPGRP_FLOORCLIP)
		total += SNAP_GRPB_FLOORCLIP;
	if (mask & SNAPGRP_TARGET)
		total += SNAP_GRPB_TARGET + f.genBytes;
	if (mask & SNAPGRP_FADE)
		total += SNAP_GRPB_FADE;
	if (mask & SNAPGRP_FUAINDEX)
	{
		if ((total + 1) > avail)
			return false;			// [Doruk-Aksoy] nor the index's
		total += VarBytesAt(p[total]);
	}
	if (mask & SNAPGRP_SYNCKEYS)
	{
		if ((total + SNAP_GRPB_SYNCKEYS_MASKS) > avail)
			return false;			// [Doruk-Aksoy] nor SYNCKEYS' masks
		total += SyncKeyBytes(p[total + 1]);
	}
	if (total > avail)
		return false;
	n = total;
	return true;
}

// Writes the groups in mask into a buffer of GroupBytes( f, mask ),
// returning the bytes written; `pHeld`, the state the receiver will hold, feeds
// only the checksum (NULL: `e` itself).
// [Kaori-Chani] `pFlags` holds the words `e`'s flag mask and digest sum, which FLAGS writes; with
// none it writes zeros, which the receiver's checksum then fails.
// [Doruk-Aksoy] `pSync` holds the values `e`'s synced masks name, zeros with none.
inline unsigned int WriteGroups(BYTE* p, const SnapFrame& f,
	const SnapEntityState& e, DWORD mask, const SnapEntityState* pHeld = NULL,
	const SnapFlagWords* pFlags = NULL, const SnapSyncValues* pSync = NULL)
{
	unsigned int n = 0;
	if (mask & SNAPGRP_POS)
	{
		n += PutPosIn(p + n, f, 0, e.qx);
		n += PutPosIn(p + n, f, 1, e.qy);
	}
	if (mask & SNAPGRP_POSZ)
		n += PutPosIn(p + n, f, 2, e.qz);
	if (mask & SNAPGRP_ANG)
	{
		Put16(p + n, e.qangle); n += 2;
		p[n++] = (BYTE)(e.qpitch >> 2);	// top 8 of 10 pitch bits
	}
	if (mask & SNAPGRP_VELMISC)
	{
		Put16(p + n, (WORD)e.qvx); n += 2;
		Put16(p + n, (WORD)e.qvy); n += 2;
		Put16(p + n, (WORD)e.qvz); n += 2;
		
		// The checksum covers what the receiver will hold, which differs from
		// `e` when a group is withheld.
		const SnapEntityState& forSum = (pHeld != NULL) ? *pHeld : e;
		const WORD miscOut = (WORD)((e.misc & SNAP_MISC_CHECKED)
				| ((WORD)StateChecksum(forSum) << SNAP_MISC_CHECKSUM_SHIFT));
		Put16(p + n, miscOut); n += 2;
		p[n++] = e.effects;
	}
	if (mask & SNAPGRP_APPEAR)
	{
		if (AppearIsNarrow(e))
		{
			p[n++] = (BYTE)(e.qtics & 0x7F);	// top bit clear: narrow
			p[n++] = (BYTE)(e.qstate & 0xFF);	// offset; depth is 0 by the test
		}
		else
		{
			p[n++] = (BYTE)(SNAP_APPEAR_WIDE_FLAG | (e.appearAge & SNAP_APPEAR_AGE_MASK));
			p[n++] = e.qtics;
			Put16(p + n, e.qstate); n += 2;
		}
	}
	if (mask & SNAPGRP_RENDER)
	{
		Put32(p + n, e.renderstate); n += 4;
	}
	if (mask & SNAPGRP_HEALTH)
		n += PutVar(p + n, e.health);
	if (mask & SNAPGRP_TID)
		n += PutVar(p + n, e.tid);
	if (mask & SNAPGRP_FLAGS)
	{
		Put16(p + n, (WORD)(e.flagMask & SNAP_FLAGWORDS_ALL)); n += SNAP_GRPB_FLAGS_MASK;
		for (unsigned int k = 0; k < SNAP_FLAGWORDS; ++k)
		{
			if ((e.flagMask & (1u << k)) == 0)
				continue;
			Put32(p + n, (pFlags != NULL) ? pFlags->w[k] : 0); n += SNAP_GRPB_FLAGS_WORD;
		}
	}
	if (mask & SNAPGRP_SIZE)
	{
		Put16(p + n, (WORD)e.sizeR); n += 2;
		Put16(p + n, (WORD)e.sizeH); n += 2;
	}
	if (mask & SNAPGRP_FLOORCLIP)
	{
		Put16(p + n, (WORD)e.floorclip); n += 2;
	}
	if (mask & SNAPGRP_TARGET)
	{
		Put16(p + n, e.target); n += 2;
		if (f.genBytes != 0)
			p[n++] = e.targetGen;
	}
	// [Kaori-Chani] The kind in the low nibble and the direction plus one in the high.
	if (mask & SNAPGRP_FADE)
	{
		p[n++] = (BYTE)((e.fadeKind & 0x0F) | ((e.fadeDir + 1) << 4));
		Put32(p + n, (DWORD)e.fadeTic); n += 4;
		Put32(p + n, (DWORD)e.fadeAlpha); n += 4;
	}
	if (mask & SNAPGRP_FUAINDEX)
		n += PutVar(p + n, FuaIndexOf(e));
	if (mask & SNAPGRP_SYNCKEYS)
	{
		const BYTE nonzero = (BYTE)(e.syncNonzero & e.syncSet);
		p[n++] = e.syncSet;
		p[n++] = nonzero;
		for (unsigned int k = 0; k < SNAP_SYNCKEYS; ++k)
		{
			if ((nonzero & (1u << k)) == 0)
				continue;
			Put32(p + n, (pSync != NULL) ? (DWORD)pSync->v[k] : 0); n += SNAP_GRPB_SYNCKEYS_VALUE;
		}
	}
	return n;
}

// [Kaori-Chani] Reads FADE's 9 bytes onto st, an anchor no writer makes reading as none, so a
// mirror never steps a kind it does not know.
inline void ReadFadeGroup(const BYTE* p, SnapEntityState& st)
{
	const BYTE kd = p[0];
	const SDWORD alpha = (SDWORD)Read32(p + 5);
	const bool bKnown = ((kd & 0x0F) <= SNAP_FADE_KIND_MAX) && ((kd >> 4) <= 2)
		&& (alpha >= 0) && (alpha <= SNAP_FADE_ALPHA_MAX);
	st.fadeKind = bKnown ? (BYTE)(kd & 0x0F) : (BYTE)0;
	st.fadeDir = (st.fadeKind != 0) ? (signed char)((kd >> 4) - 1) : (signed char)0;
	st.fadeTic = (st.fadeKind != 0) ? (SDWORD)Read32(p + 1) : 0;
	st.fadeAlpha = (st.fadeKind != 0) ? alpha : 0;
}

// [Doruk-Aksoy] Reads SYNCKEYS onto st, its values to `pSync` where given, one not set reading as 0.
inline void ReadSyncKeysGroup(const BYTE* p, SnapEntityState& st, SnapSyncValues* pSync)
{
	const BYTE wire = p[1];
	st.syncSet = p[0];
	st.syncNonzero = (BYTE)(wire & st.syncSet);
	st.syncGen = (st.syncSet != 0) ? 1 : 0;
	p += SNAP_GRPB_SYNCKEYS_MASKS;
	SnapSyncValues sv;
	memset(&sv, 0, sizeof(sv));
	for (unsigned int k = 0; k < SNAP_SYNCKEYS; ++k)
	{
		if ((wire & (1u << k)) == 0)
			continue;
		if (st.syncSet & (1u << k))
			sv.v[k] = (SDWORD)Read32(p);
		p += SNAP_GRPB_SYNCKEYS_VALUE;
	}
	if (pSync != NULL)
		*pSync = sv;
}

// Reads the groups in mask onto st, the caller having checked the bounds with
// GroupBytesRead, never GroupBytes.
// [Kaori-Chani] FLAGS' words go to `pFlags` where given, the state taking their mask and digest.
inline void ReadGroups(const BYTE* p, const SnapFrame& f, SnapEntityState& st,
	DWORD mask, SnapFlagWords* pFlags = NULL, SnapSyncValues* pSync = NULL)
{
	if (mask & SNAPGRP_POS)
	{
		st.qx = ReadPosIn(p, f, 0); p += PosBytes(f, 0);
		st.qy = ReadPosIn(p, f, 1); p += PosBytes(f, 1);
	}
	if (mask & SNAPGRP_POSZ)
	{
		st.qz = ReadPosIn(p, f, 2); p += PosBytes(f, 2);
	}
	if (mask & SNAPGRP_ANG)
	{
		st.qangle = Read16(p); p += 2;
		st.qpitch = (WORD)(p[0] << 2); p += 1;
	}
	if (mask & SNAPGRP_VELMISC)
	{
		st.qvx = (SWORD)Read16(p); p += 2;
		st.qvy = (SWORD)Read16(p); p += 2;
		st.qvz = (SWORD)Read16(p); p += 2;
		st.misc = Read16(p); p += 2;
		st.effects = p[0]; p += 1;
	}
	if (mask & SNAPGRP_APPEAR)
	{
		if ((p[0] & SNAP_APPEAR_WIDE_FLAG) == 0)
		{
			st.qtics = (BYTE)(p[0] & 0x7F);
			st.qstate = (WORD)p[1];			// depth 0, offset in the low byte
			st.appearAge = 0;
			p += SNAP_GRPB_APPEAR_NARROW;
		}
		else
		{
			st.appearAge = (BYTE)(p[0] & SNAP_APPEAR_AGE_MASK);
			st.qtics = p[1];
			st.qstate = Read16(p + 2);
			p += SNAP_GRPB_APPEAR_WIDE;
		}
	}
	if (mask & SNAPGRP_RENDER)
	{
		st.renderstate = Read32(p); p += 4;
	}
	if (mask & SNAPGRP_HEALTH)
	{
		st.health = ReadVar(p);
		p += VarBytesAt(p[0]);
	}
	if (mask & SNAPGRP_TID)
	{
		st.tid = ReadVar(p);
		p += VarBytesAt(p[0]);
	}
	if (mask & SNAPGRP_FLAGS)
	{
		// [Kaori-Chani] A word past those this reader knows is skipped, as FlagGroupBytes counts.
		const WORD wire = Read16(p); p += SNAP_GRPB_FLAGS_MASK;
		SnapFlagWords fw;
		memset(&fw, 0, sizeof(fw));
		for (unsigned int k = 0; k < 16; ++k)
		{
			if ((wire & (1u << k)) == 0)
				continue;
			if (k < SNAP_FLAGWORDS)
				fw.w[k] = Read32(p);
			p += SNAP_GRPB_FLAGS_WORD;
		}
		SummarizeFlagWords(fw, st.flagMask, st.flagDigest);
		if (pFlags != NULL)
			*pFlags = fw;
	}
	if (mask & SNAPGRP_SIZE)
	{
		st.sizeR = (SWORD)Read16(p); p += 2;
		st.sizeH = (SWORD)Read16(p); p += 2;
	}
	if (mask & SNAPGRP_FLOORCLIP)
	{
		st.floorclip = (SWORD)Read16(p); p += 2;
	}
	if (mask & SNAPGRP_TARGET)
	{
		st.target = Read16(p); p += 2;
		st.targetGen = (f.genBytes != 0) ? *p++ : (BYTE)0;
	}
	if (mask & SNAPGRP_FADE)
	{
		ReadFadeGroup(p, st);
		p += SNAP_GRPB_FADE;
	}
	// [Doruk-Aksoy] An index out of range reads as none.
	if (mask & SNAPGRP_FUAINDEX)
	{
		SetFuaIndex(st, ReadVar(p));
		p += VarBytesAt(p[0]);
	}
	if (mask & SNAPGRP_SYNCKEYS)
		ReadSyncKeysGroup(p, st, pSync);
}

// [Doruk-Aksoy] What a state holds of its synced keys, their values being held apart.
inline void CopySyncKeys(SnapEntityState& dst, const SnapEntityState& src)
{
	dst.syncSet = src.syncSet;
	dst.syncNonzero = src.syncNonzero;
	dst.syncGen = src.syncGen;
}

// Overlays the groups in `mask` from src onto dst through the codec rather than
// a fourth field list, leaving dst's pitch as the client will hold it.
// [Kaori-Chani] FLAGS' mask and digest are copied, its words being held apart.
// [Doruk-Aksoy] And SYNCKEYS' masks and generation, its values being held apart too.
inline void MergeGroups(SnapEntityState& dst, const SnapFrame& f,
	const SnapEntityState& src, DWORD mask)
{
	BYTE buf[SNAP_MAX_RECORD_BYTES];
	const DWORD viaCodec = mask & ~(DWORD)(SNAPGRP_FLAGS | SNAPGRP_SYNCKEYS);
	const unsigned int n = WriteGroups(buf, f, src, viaCodec);
	(void)n;
	ReadGroups(buf, f, dst, viaCodec);
	if (mask & SNAPGRP_FLAGS)
	{
		dst.flagMask = src.flagMask;
		dst.flagDigest = src.flagDigest;
	}
	if (mask & SNAPGRP_SYNCKEYS)
		CopySyncKeys(dst, src);

	// The round trip stamps a checksum into misc, which a captured state never
	// holds, so it is cleared when VELMISC was merged.
	if (mask & SNAPGRP_VELMISC)
		dst.misc = (WORD)(dst.misc & SNAP_MISC_CHECKED);
}


// Writes one event's body, mask and payload (the caller writes the id), and
// returns its bytes; `tic` is the game tic the branch was observed on, so a
// late event cannot wind back an entity a newer record moved.
// [Kaori-Chani] A branch whose state's appearAge is past 0 goes as SNAPEV_BRANCHAGED (v43), and
// one with a head as SNAPEV_BRANCHHEAD, its age byte whatever it holds (v45). A death's stays
// SNAPEV_BRANCHDIED (v52).
// [Doruk-Aksoy] And one whose head tells a Death's way as SNAPEV_BRANCHWAY (v53).
inline unsigned int WriteEventBody(BYTE* p, const SnapFrame& f, BYTE type,
	const SnapEntityState& e, unsigned int tic)
{
	const bool way = EventIsBranch(type) && HeadTellsWay(e.headAge);
	const bool died = way || EventIsDeath(type);
	const bool headed = EventIsBranch(type) && (died || (e.headAge != 0));
	const bool aged = EventIsBranch(type) && ((e.appearAge != 0) || headed);
	p[0] = (BYTE)(SNAPGRP_EVENT | (way ? SNAPEV_BRANCHWAY : died ? SNAPEV_BRANCHDIED : (headed ? SNAPEV_BRANCHHEAD
		: (aged ? SNAPEV_BRANCHAGED : (type & SNAPEV_TYPEMASK)))));
	unsigned int n = SNAP_EVENT_MASK_BYTES;
	if (EventIsBranch(type))
	{
		Put16(p + n, (WORD)tic);	n += 2;
		if (aged)
			p[n++] = e.appearAge;
		Put16(p + n, e.qstate);	n += 2;
		p[n++] = e.qtics;
		n += PutPosIn(p + n, f, 0, e.qx);
		n += PutPosIn(p + n, f, 1, e.qy);
		n += PutPosIn(p + n, f, 2, e.qz);
		if (headed)
		{
			Put16(p + n, (e.headAge != 0) ? e.headQState : (WORD)SNAP_STATE_UNKNOWN);	n += 2;
			p[n++] = e.headAge;
		}
		if (way)
		{
			Put16(p + n, e.wayTurns);	n += 2;
		}
	}
	else if ((type & SNAPEV_TYPEMASK) == SNAPEV_DETOUR)
	{
		// [Doruk-Aksoy] Self-describing: the length byte counts the tic and the state after it.
		p[n++] = (BYTE)(SNAP_EVBYTES_DETOUR - 1);
		Put16(p + n, (WORD)tic);	n += 2;
		Put16(p + n, e.qstate);	n += 2;
	}
	else if ((type & SNAPEV_TYPEMASK) == SNAPEV_TELEPORT)
	{
		// [Kaori-Chani] Self-describing: the length byte counts the tic after it.
		p[n++] = (BYTE)(SNAP_EVBYTES_TELEPORT - 1);
		Put16(p + n, (WORD)tic);	n += 2;
	}
	return n;
}

// [Doruk-Aksoy] A detour's body, the length byte behind the caller: its tic and entered state, false when short.
inline bool ReadDetour(const BYTE* p, unsigned int len, WORD& tic, WORD& qstate)
{
	if (len < SNAP_EVBYTES_DETOUR - 1)
		return false;
	tic = Read16(p);
	qstate = Read16(p + 2);
	return true;
}

// [Kaori-Chani] A teleport's body, the length byte behind the caller: its tic, false when short.
inline bool ReadTeleport(const BYTE* p, unsigned int len, WORD& tic)
{
	if (len < SNAP_EVBYTES_TELEPORT - 1)
		return false;
	tic = Read16(p);
	return true;
}

// [Kaori-Chani] A freeze's body, mask to bits (the caller writes the id, 0): the server tic it was
// taken after, and a bit for each tic from that one back that a freezer held.
inline unsigned int WriteFreezeBody(BYTE* p, unsigned int tic, DWORD bits)
{
	p[0] = (BYTE)(SNAPGRP_EVENT | SNAPEV_FREEZE);
	p[SNAP_EVENT_MASK_BYTES] = (BYTE)(SNAP_EVBYTES_FREEZE - 1);
	Put16(p + SNAP_EVENT_MASK_BYTES + 1, (WORD)tic);
	Put32(p + SNAP_EVENT_MASK_BYTES + 3, bits);
	return SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_FREEZE;
}

// [Kaori-Chani] A freeze's body, the length byte behind the caller, false when short.
inline bool ReadFreeze(const BYTE* p, unsigned int len, WORD& tic, DWORD& bits)
{
	if (len < SNAP_EVBYTES_FREEZE - 1)
		return false;
	tic = Read16(p);
	bits = Read32(p + 2);
	return true;
}

}} // namespace zx::netsnapshot

// [Kaori-Chani] A psprite record's buttons, the module's own bits rather than the engine's.
#define SNAP_PSPR_ATTACK	1
#define SNAP_PSPR_ALTATTACK	2
// [Kaori-Chani] The entry count's range in the six bits above them.
#define SNAP_PSPR_ENTRIES	64

// Two psprite layers as they cross the wire, `qtics` as in APPEAR.
struct SnapPSpriteState
{
	WORD	weaponClass;		// getActorNetworkIndex(), 0 = no weapon
	WORD	qstate[2];			// ps_weapon, ps_flash; SNAP_STATE_UNKNOWN if unset
	BYTE	qtics[2];
	BYTE	buttons;			// [Kaori-Chani] SNAP_PSPR_* held, 0 from a stream before v49
	BYTE	entries;			// [Kaori-Chani] PSpriteEntered's count, its low six bits as sent
	BYTE	jumps;				// [Kaori-Chani] the last told jump's number (WeaponJumpTold)
	BYTE	counted;			// [Kaori-Chani] as read: whether the record told `entries`
};

namespace zx { namespace netsnapshot {

// Body only; see WriteEventBody.
inline unsigned int WritePSpriteBody(BYTE* p,
	const SnapPSpriteState& s)
{
	const BYTE held = (BYTE)(s.buttons & (SNAP_PSPR_ATTACK | SNAP_PSPR_ALTATTACK));
	const BYTE type = (s.jumps != 0) ? SNAPEV_PSPRITEJUMPED
		: ((held != 0) ? SNAPEV_PSPRITEHELD : SNAPEV_PSPRITE);
	p[0] = (BYTE)(SNAPGRP_EVENT | type);
	unsigned int n = SNAP_EVENT_MASK_BYTES;
	Put16(p + n, s.weaponClass);	n += 2;
	for (unsigned int L = 0; L < 2; ++L)
	{
		Put16(p + n, s.qstate[L]);	n += 2;
		p[n++] = s.qtics[L];
	}
	if (type != SNAPEV_PSPRITE)
		p[n++] = (BYTE)(held | ((s.entries % SNAP_PSPR_ENTRIES) << 2));
	if (type == SNAPEV_PSPRITEJUMPED)
		p[n++] = s.jumps;
	return n;
}

// [Kaori-Chani] Whether a record is due, a state's tics riding along: the weapon, either layer's
// state or a button differs, a layer jumped, or the weapon's state was entered again.
inline bool PSpriteMoved(const SnapPSpriteState& a, const SnapPSpriteState& b)
{
	return (a.weaponClass != b.weaponClass) || (a.qstate[0] != b.qstate[0])
		|| (a.qstate[1] != b.qstate[1]) || (a.buttons != b.buttons) || (a.entries != b.entries)
		|| (a.jumps != b.jumps);
}

// Payload only; the caller has already consumed id and mask.
// [Kaori-Chani] The type says whether the buttons and entries follow, and a jump's number.
inline void ReadPSprite(BYTE type, const BYTE* p, SnapPSpriteState& s)
{
	s.weaponClass = Read16(p);	p += 2;
	for (unsigned int L = 0; L < 2; ++L)
	{
		s.qstate[L] = Read16(p);	p += 2;
		s.qtics[L] = p[0];				p += 1;
	}
	const bool bJumped = (type & SNAPEV_TYPEMASK) == SNAPEV_PSPRITEJUMPED;
	s.counted = (bJumped || ((type & SNAPEV_TYPEMASK) == SNAPEV_PSPRITEHELD)) ? 1 : 0;
	s.buttons = s.counted ? (BYTE)(p[0] & (SNAP_PSPR_ATTACK | SNAP_PSPR_ALTATTACK)) : (BYTE)0;
	s.entries = s.counted ? (BYTE)(p[0] >> 2) : (BYTE)0;
	s.jumps = bJumped ? p[1] : (BYTE)0;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	ENTITY PROPERTIES
//
// What a script changed on an entity away from its class defaults, which no group
// carries: a mirror spawned from the class would draw the class's own for ever.
//
// Rare and sticky, so a self-describing event re-sent until acked rather than
// per-frame state, and an older reader skips it by its length.

#define SNAP_PROPS_SCALE	0x01	// scaleX, scaleY, 1/256 in two bytes each
#define SNAP_PROPS_ROLL		0x02	// roll, the top 16 bits as its own command sends
#define SNAP_PROPS_MATERIAL	0x04	// a name, its own length first; 0 for none
#define SNAP_PROPS_UNIFORMS	0x08	// a set mask, then four floats a set slot
#define SNAP_PROPS_ARGS		0x10	// [Kaori-Chani] a set mask, then four bytes a set arg
#define SNAP_PROPS_STENCIL	0x20	// [Kaori-Chani] the stencil colour, red, green and blue
#define SNAP_PROPS_GRAVITY	0x40	// [Kaori-Chani] gravity in signed 8.8
// [Kaori-Chani] A second flags byte after the first byte's fields, set by the writer alone.
#define SNAP_PROPS_MORE		0x80

// [Kaori-Chani] The second flags byte's: alpha below 1 in its 16.16 low word, exact.
#define SNAP_PROPS2_ALPHA	0x01
#define SNAP_PROPS2_SPRITE	0x02	// [Kaori-Chani] sprite, frame and the qstate it was set in
#define SNAP_PROPS2_OFFSET	0x04	// [Kaori-Chani] the sprite offset, two floats
#define SNAP_PROPS2_VIEW	0x08	// [Kaori-Chani] view yaw, pitch and roll, QuantDegrees's
#define SNAP_PROPS2_SPRITEANGLES	0x10	// [Kaori-Chani] sprite angle and rotation, the same
#define SNAP_PROPS2_TEAM	0x20	// [Kaori-Chani] a non-player's DesignatedTeam, a byte
#define SNAP_PROPS2_FRIEND	0x40	// [Kaori-Chani] a non-player's FriendPlayer, a byte
// [Kaori-Chani] The second byte's flags this build writes.
#define SNAP_PROPS2_KNOWN	0x7F
// [Kaori-Chani] A third flags byte after the second byte's fields, set by the writer alone.
#define SNAP_PROPS2_MORE	0x80

#define SNAP_PROPS3_SPECIES	0x01	// [Kaori-Chani] a species off the class's, its length first
#define SNAP_PROPS3_SHOOTER	0x02	// [Kaori-Chani] a shooter off its enter's, a net id
// [Kaori-Chani] The shooter's generation after its id, set by the writer alone with SHOOTER (v46).
#define SNAP_PROPS3_SHOOTERGEN	0x40
#define SNAP_PROPS3_LIGHTS	0x04	// [Kaori-Chani] the attached lights, their count first
#define SNAP_PROPS3_THRUBITS	0x08	// [Kaori-Chani] ThruBits off the class's, four bytes
#define SNAP_PROPS3_TAG	0x10	// [Kaori-Chani] a name tag off the class's, 0 long for none
#define SNAP_PROPS3_VISIBLE	0x20	// [Kaori-Chani] the visible rotation off the class's
// [Kaori-Chani] The third byte's flags a caller sets, SHOOTERGEN being the writer's.
#define SNAP_PROPS3_KNOWN	0x3F
// [Kaori-Chani] A fourth flags byte after the third byte's fields, set by the writer alone.
#define SNAP_PROPS3_MORE	0x80

// [Kaori-Chani] The fourth byte's: the members a block or script set, as legacy sent them.
#define SNAP_PROPS4_MEMBERS	0x01
// [Kaori-Chani] And an older writer's user variables, 8 words at most, which this build reads.
#define SNAP_PROPS4_USERVARS	0x02
// [Kaori-Chani] And a scripted marine's sprite override, which its Tick draws over its own.
#define SNAP_PROPS4_MARINE	0x04
// [Kaori-Chani] And the user variables a mirror reads, each word off the class's, after the rest.
#define SNAP_PROPS4_USERWORDS	0x08
// [Doruk-Aksoy] features/subtic: the actor's own speeds, a mask of the phases set, then each set phase's 16.16 factor (v54).
#define SNAP_PROPS4_SPEEDS	0x10
// [Doruk-Aksoy] And its own minimums, the same shape, each in 16.16 tics, a cleared one absent (v54).
#define SNAP_PROPS4_MINTICS	0x20
// [Doruk-Aksoy] And a pawn's held weapons' own speeds and minimums, a count, then each weapon's class, which of the two, and those (v54).
#define SNAP_PROPS4_WEAPONS	0x40
// [Doruk-Aksoy] The three, whose bytes travel apart from the set, after the user-variable words, as those do.
#define SNAP_PROPS4_TIMING	(SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS | SNAP_PROPS4_WEAPONS)
// [MGOOOOOO] And, last and in the byte's last bit, the net id of the actor whose own view leaves this one out (MASTERNOSEE).
#define SNAP_PROPS4_HIDDENFROM	0x80
// [Kaori-Chani] The fourth byte's flags this build writes.
#define SNAP_PROPS4_KNOWN	0xFD

// [Kaori-Chani] The members' mask bits in their order on the wire, each four signed bytes: a
// fixed_t as its raw, special and reactiontime as they are.
#define SNAP_PROPSM_SPEED		0x01
#define SNAP_PROPSM_FRICTION	0x02
#define SNAP_PROPSM_STEPHEIGHT	0x04
#define SNAP_PROPSM_DROPHEIGHT	0x08
#define SNAP_PROPSM_SPECIAL		0x10
#define SNAP_PROPSM_REACTION	0x20
#define SNAP_PROPSM_BOUNCE		0x40
#define SNAP_PROPSM_WALLBOUNCE	0x80

// Uniform slots an actor can hold values of its own in; capture.cpp asserts this against
// the materials feature's own kActorUniformVec4s, which is where it comes from.
#define SNAP_PROPS_UNIFORM_SLOTS	8

// [Kaori-Chani] An actor's args, AActor::args; a mask bit past them is a bad body.
#define SNAP_PROPS_ARG_COUNT	5

// [Kaori-Chani] One attached light: its id and a GLDEFS definition by name, or for none (defLen 0)
// A_AttachLight's type, colour (0xAARRGGBB), two radii and flags.
struct SnapPropsLight
{
	BYTE	idLen, defLen;
	char	id[SNAP_PROPS_LIGHTNAME_MAX + 1], def[SNAP_PROPS_LIGHTNAME_MAX + 1];
	BYTE	type;
	DWORD	color;
	int		radius1, radius2;
	WORD	flags;
};

// An entity's properties as they travel. `flags` says which are carried: one
// left out is the class default, which is what a mirror already has.
struct SnapProps
{
	BYTE	flags;
	WORD	scaleX, scaleY;		// 1/256, as a cosmetic copy's scale packs
	WORD	roll;				// angle_t >> 16
	BYTE	matLen;				// 0 with SNAP_PROPS_MATERIAL set means "no material"
	char	material[SNAP_PROPS_MATNAME_MAX + 1];
	// A uniform is four floats and no kind: the kind a script set folds into the
	// values, and whether the shader reads them as ints is the declaration's own.
	BYTE	uniSet;
	float	uni[SNAP_PROPS_UNIFORM_SLOTS][4];
	BYTE	argSet;				// [Kaori-Chani] the args off their class default
	int		args[SNAP_PROPS_ARG_COUNT];
	DWORD	stencil;			// [Kaori-Chani] 0xRRGGBB, as fillcolor less its palette index
	SWORD	gravity;			// [Kaori-Chani] 8.8, QuantGravity's
	BYTE	flags2;				// [Kaori-Chani] SNAP_PROPS2_*; never SNAP_PROPS_MORE in flags
	WORD	alpha;				// [Kaori-Chani] ExactAlphaOf's, never 0 under SNAP_PROPS2_ALPHA
	WORD	sprite;				// [Kaori-Chani] a sprite copied over its state's, and its frame,
	BYTE	frame;				// drawn only while the entity is in that qstate
	WORD	spriteState;		// [MGOOOOOO] or, at SNAP_STATE_KEPT and _BARE, in any that keeps its picture
	float	offsetX, offsetY;	// [Kaori-Chani] A_SpriteOffset's
	SWORD	viewYaw, viewPitch, viewRoll;	// [Kaori-Chani] QuantDegrees's of the view angles
	SWORD	spriteAngle, spriteRotation;	// [Kaori-Chani] and of #578's sprite angles
	BYTE	team, friendPlayer;	// [Kaori-Chani] a non-player's DesignatedTeam and FriendPlayer
	BYTE	flags3;				// [Kaori-Chani] SNAP_PROPS3_*; never SNAP_PROPS2_MORE in flags2
	BYTE	speciesLen;			// [Kaori-Chani] the species name, at most SNAP_PROPS_SPECIES_MAX
	char	species[SNAP_PROPS_SPECIES_MAX + 1];
	WORD	shooter;			// [Kaori-Chani] the shooter's net id, never 0 under the flag
	BYTE	shooterGen;			// [Kaori-Chani] and its generation, 0 where a set carries none
	BYTE	lightCount;			// [Kaori-Chani] at most SNAP_PROPS_LIGHTS_MAX, in its order
	SnapPropsLight	lights[SNAP_PROPS_LIGHTS_MAX];
	DWORD	thruBits;			// [Kaori-Chani] the ThruBits groups
	BYTE	tagLen;				// [Kaori-Chani] the name tag, at most SNAP_PROPS_TAG_MAX
	char	tag[SNAP_PROPS_TAG_MAX + 1];
	// [Kaori-Chani] QuantDegrees's of the start and end angle, then the start and end pitch.
	SWORD	visible[SNAP_PROPS_VISIBLE_ANGLES];
	BYTE	flags4;				// [Kaori-Chani] SNAP_PROPS4_*; never SNAP_PROPS3_MORE in flags3
	BYTE	memberSet;			// [Kaori-Chani] SNAP_PROPSM_*, the members told
	int		members[SNAP_PROPS_MEMBER_COUNT];	// [Kaori-Chani] by mask bit, a told one's value
	WORD	uvCount;			// [Kaori-Chani] the user-variable words told, which travel apart
	DWORD	uvHash;				// [Kaori-Chani] UserWordsHash's over them, indexes and values
	WORD	marineSprite;		// [Kaori-Chani] the sprite index, never 0 under the flag
	// [Doruk-Aksoy] features/subtic: the timing values' bytes, which travel apart, and each of the three blocks' hash (PropsBytesHash), 0 for one not set.
	WORD	timingBytes;
	DWORD	timingHash[3];
	WORD	hiddenFrom;			// [MGOOOOOO] a net id, never 0 under the flag
};

// [Kaori-Chani] A set's user-variable words as they travel, each a two-byte index and four bytes,
// read from the actor where a set is written and in place where one is read.
struct SnapUserWords
{
	const BYTE*		p;
	unsigned int	count;
};

// [Doruk-Aksoy] features/subtic: a set's timing values' bytes as they travel, packed from the actor where a set is written (WriteTiming) and in place where one is read.
struct SnapTimingBytes
{
	const BYTE*		p;
	unsigned int	count;
};

// [Doruk-Aksoy] The phases a timing block's mask covers, zx::subtic's PHASE_Count, the mask's bit saying a mask of the phases a frame set follows, and the widest block.
#define SNAP_PROPS_PHASES			31
#define SNAP_PROPS_PHASEMASK		0x7FFFFFFFu
#define SNAP_PROPS_PHASES_FRAME		0x80000000u
#define SNAP_PROPS_PHASEVALUES_MAX	(8 + 4 * SNAP_PROPS_PHASES)
// [Doruk-Aksoy] The held weapons a set tells at most, one's widest entry, and the count byte's bit saying the pawn holds more than were told.
#define SNAP_PROPS_WEAPONS_MAX		8
#define SNAP_PROPS_WEAPON_MAX		(3 + 2 * SNAP_PROPS_PHASEVALUES_MAX)
#define SNAP_PROPS_WEAPONS_MORE		0x80
// [Doruk-Aksoy] What a client takes in one payload, which a set with its words and timing values stays inside.
#define SNAP_PROPS_PAYLOAD_MAX		8192

// [Doruk-Aksoy] One block of per-phase values: which phases are set, those of them a frame set rather than a script, and each set phase's value.
struct SnapPhaseValues
{
	DWORD	set;
	DWORD	frame;
	SDWORD	v[SNAP_PROPS_PHASES];
};

// [Doruk-Aksoy] One held weapon's own values: its class's net index, which blocks it carries (SNAP_PROPS4_SPEEDS, SNAP_PROPS4_MINTICS), and those.
struct SnapWeaponTiming
{
	WORD			classId;
	BYTE			which;
	SnapPhaseValues	speeds, minTics;
};

// [Doruk-Aksoy] A set's timing values decoded: its own two blocks, then its held weapons', `more` where the pawn holds more than were told.
struct SnapTiming
{
	BYTE				which;
	SnapPhaseValues		speeds, minTics;
	BYTE				weaponCount;
	bool				more;
	SnapWeaponTiming	weapons[SNAP_PROPS_WEAPONS_MAX];
};

namespace zx { namespace netsnapshot {

// A float as its four bytes, little-endian, copied rather than punned.
inline void PutFloat32(BYTE* p, float v)
{
	DWORD bits = 0;
	memcpy(&bits, &v, 4);
	Put32(p, bits);
}
inline float ReadFloat32(const BYTE* p)
{
	const DWORD bits = Read32(p);
	float v = 0.f;
	memcpy(&v, &bits, 4);
	return v;
}

// How many of a set mask's slots are set, which is what its rows cost.
inline unsigned int PropsUniformCount(BYTE set)
{
	unsigned int n = 0;
	for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		if ((set & (1u << u)) != 0)
			++n;
	return n;
}

// Scale to and from the 1/256 the wire carries, clamped: a scale is never
// negative and 255.996 is past anything a sprite can usefully be.
inline WORD QuantScale(fixed_t v)
{
	const long long raw = (long long)v;
	const long long q = raw >> 8;
	return (WORD)((q < 0) ? 0 : ((q > 65535) ? 65535 : q));
}
inline fixed_t DequantScale(WORD q) { return (fixed_t)(((long long)q) << 8); }

// [Kaori-Chani] Gravity to and from signed 8.8, clamped: 0.125 and 2 are exact, 0.3 is 0.297.
inline SWORD QuantGravity(fixed_t v)
{
	const long long q = ((long long)v) >> 8;
	return (SWORD)((q < -32768) ? -32768 : ((q > 32767) ? 32767 : q));
}
inline fixed_t DequantGravity(SWORD q) { return (fixed_t)(((long long)q) * 256); }

// [Kaori-Chani] The alpha the render word's 63rds cannot hold, as the props carry it: 0 for one
// they can, which is every alpha at 0, 1 or past it, since the word draws those as they are.
inline WORD ExactAlphaOf(fixed_t alpha)
{
	if ((alpha <= 0) || (alpha >= SNAP_FRACUNIT) || (DequantAlpha(QuantAlpha(alpha)) == alpha))
		return 0;
	return (WORD)(long long)alpha;
}

// [Kaori-Chani] A mirror's alpha from its render word's 63rds: the exact value while it is that
// 63rd, so a fade that moves the word drops it.
inline fixed_t HeldAlpha(BYTE a6, WORD exact)
{
	const fixed_t told = (fixed_t)(long long)exact;
	return ((exact != 0) && (QuantAlpha(told) == a6)) ? told : DequantAlpha(a6);
}

// [Kaori-Chani] Degrees in signed 1/64ths, clamped to 512 either way: a whole degree is exact,
// which BAM's top 16 bits would not keep for 30 or -15.
inline SWORD QuantDegrees(double deg)
{
	const double q = floor(deg * 64.0 + 0.5);
	return (SWORD)((q < -32768.0) ? -32768 : ((q > 32767.0) ? 32767 : (int)q));
}
inline double DequantDegrees(SWORD q) { return (double)q / 64.0; }

// [Kaori-Chani] A view angle's BAM, as ZxActorExt holds it, through the same 1/64ths, signed.
inline SWORD QuantViewAngle(int bam) { return QuantDegrees((double)bam * (360.0 / 4294967296.0)); }
inline int DequantViewAngle(SWORD q)
{
	return (int)(DWORD)(long long)floor(DequantDegrees(q) * (4294967296.0 / 360.0) + 0.5);
}

// [Kaori-Chani] Whether a set carries anything in any flags byte, an exact alpha alone included.
inline bool PropsCarry(const SnapProps& s)
{
	return (s.flags | s.flags2 | s.flags3 | s.flags4) != 0;
}

// [Kaori-Chani] Whether two lights differ in what travels, a definition's look being GLDEFS's own.
inline bool PropsLightMoved(const SnapPropsLight& a, const SnapPropsLight& b)
{
	if ((a.idLen != b.idLen) || (a.defLen != b.defLen) || (memcmp(a.id, b.id, a.idLen) != 0)
		|| (memcmp(a.def, b.def, a.defLen) != 0))
		return true;
	return (a.defLen == 0) && ((a.type != b.type) || (a.color != b.color)
		|| (a.radius1 != b.radius1) || (a.radius2 != b.radius2) || (a.flags != b.flags));
}

// [Kaori-Chani] FNV-1a over a set's words, indexes and bytes, so sets differ where any word does.
inline DWORD UserWordsHash(const BYTE* p, unsigned int count)
{
	// [Kaori-Chani] None at all is 0, as a set that names no words holds.
	if (count == 0)
		return 0;
	DWORD h = 2166136261u;
	for (unsigned int b = 0; b < 6 * count; ++b)
		h = (h ^ p[b]) * 16777619u;
	return h;
}

// [Doruk-Aksoy] features/subtic: FNV-1a over a run of bytes, 0 for none, as UserWordsHash's over its words.
inline DWORD PropsBytesHash(const BYTE* p, unsigned int n)
{
	if (n == 0)
		return 0;
	DWORD h = 2166136261u;
	for (unsigned int b = 0; b < n; ++b)
		h = (h ^ p[b]) * 16777619u;
	return h;
}

// [Doruk-Aksoy] The bytes a block of per-phase values takes with these phases set and those of them a frame set, a phase past the range left out.
inline unsigned int PhaseValuesBytes(DWORD set, DWORD frame = 0)
{
	unsigned int n = ((frame & set & SNAP_PROPS_PHASEMASK) != 0) ? 8 : 4;
	for (unsigned int k = 0; k < SNAP_PROPS_PHASES; ++k)
		if ((set & (1u << k)) != 0)
			n += 4;
	return n;
}

// [Doruk-Aksoy] Writes a block of per-phase values, its mask, the frame-set phases' mask where any, then each set phase's four bytes, returning its bytes.
inline unsigned int WritePhaseValues(BYTE* p, const SnapPhaseValues& v)
{
	const DWORD set = v.set & SNAP_PROPS_PHASEMASK;
	const DWORD frame = v.frame & set;
	Put32(p, set | ((frame != 0) ? SNAP_PROPS_PHASES_FRAME : 0u));
	unsigned int n = 4;
	if (frame != 0)
	{
		Put32(p + n, frame);	n += 4;
	}
	for (unsigned int k = 0; k < SNAP_PROPS_PHASES; ++k)
	{
		if ((set & (1u << k)) != 0)
		{
			Put32(p + n, (DWORD)v.v[k]);	n += 4;
		}
	}
	return n;
}

// [Doruk-Aksoy] A block at n, moving n past it, an unset phase reading as 0; false for one cut short, or whose frame-set phases are none or not among its set ones.
inline bool ReadPhaseValues(const BYTE* p, unsigned int len, unsigned int& n, SnapPhaseValues& v)
{
	if ((n + 4) > len)
		return false;
	const DWORD mask = Read32(p + n);
	v.set = mask & SNAP_PROPS_PHASEMASK;
	v.frame = 0;
	n += 4;
	if (mask & SNAP_PROPS_PHASES_FRAME)
	{
		if ((n + 4) > len)
			return false;
		v.frame = Read32(p + n);
		n += 4;
		if ((v.frame == 0) || ((v.frame & ~v.set) != 0))
			return false;
	}
	for (unsigned int k = 0; k < SNAP_PROPS_PHASES; ++k)
	{
		v.v[k] = 0;
		if ((v.set & (1u << k)) == 0)
			continue;
		if ((n + 4) > len)
			return false;
		v.v[k] = (SDWORD)Read32(p + n);	n += 4;
	}
	return true;
}

// [Doruk-Aksoy] Writes a set's timing values, the blocks `flags4` names in their order, returning their bytes.
inline unsigned int WriteTiming(BYTE* p, BYTE flags4, const SnapTiming& t)
{
	unsigned int n = 0;
	if (flags4 & SNAP_PROPS4_SPEEDS)
		n += WritePhaseValues(p + n, t.speeds);
	if (flags4 & SNAP_PROPS4_MINTICS)
		n += WritePhaseValues(p + n, t.minTics);
	if (flags4 & SNAP_PROPS4_WEAPONS)
	{
		const unsigned int count = (t.weaponCount <= SNAP_PROPS_WEAPONS_MAX)
			? t.weaponCount : (unsigned int)SNAP_PROPS_WEAPONS_MAX;
		p[n++] = (BYTE)(count | (t.more ? SNAP_PROPS_WEAPONS_MORE : 0));
		for (unsigned int w = 0; w < count; ++w)
		{
			const SnapWeaponTiming& wt = t.weapons[w];
			const BYTE which = (BYTE)(wt.which & (SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS));
			Put16(p + n, wt.classId);	n += 2;
			p[n++] = which;
			if (which & SNAP_PROPS4_SPEEDS)
				n += WritePhaseValues(p + n, wt.speeds);
			if (which & SNAP_PROPS4_MINTICS)
				n += WritePhaseValues(p + n, wt.minTics);
		}
	}
	return n;
}

// [Doruk-Aksoy] A set's timing values from their bytes, moving n past them, with where each of the three blocks ends where `pEnds` is given; false for bytes that do not hold what `flags4` claims.
inline bool ReadTiming(const BYTE* p, unsigned int len, BYTE flags4, unsigned int& n, SnapTiming& t,
	unsigned int* pEnds = NULL)
{
	memset(&t, 0, sizeof(t));
	t.which = (BYTE)(flags4 & (SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS));
	if ((flags4 & SNAP_PROPS4_SPEEDS) && (ReadPhaseValues(p, len, n, t.speeds) == false))
		return false;
	if (pEnds != NULL)
		pEnds[0] = n;
	if ((flags4 & SNAP_PROPS4_MINTICS) && (ReadPhaseValues(p, len, n, t.minTics) == false))
		return false;
	if (pEnds != NULL)
		pEnds[1] = n;
	if (flags4 & SNAP_PROPS4_WEAPONS)
	{
		if ((n + 1) > len)
			return false;
		const unsigned int count = p[n] & (BYTE)~SNAP_PROPS_WEAPONS_MORE;
		t.more = (p[n++] & SNAP_PROPS_WEAPONS_MORE) != 0;
		if (count > SNAP_PROPS_WEAPONS_MAX)
			return false;
		t.weaponCount = (BYTE)count;
		for (unsigned int w = 0; w < count; ++w)
		{
			SnapWeaponTiming& wt = t.weapons[w];
			if ((n + 3) > len)
				return false;
			wt.classId = Read16(p + n);	n += 2;
			wt.which = p[n++];
			if ((wt.which & ~(SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS)) != 0)
				return false;
			if ((wt.which & SNAP_PROPS4_SPEEDS) && (ReadPhaseValues(p, len, n, wt.speeds) == false))
				return false;
			if ((wt.which & SNAP_PROPS4_MINTICS) && (ReadPhaseValues(p, len, n, wt.minTics) == false))
				return false;
		}
	}
	if (pEnds != NULL)
		pEnds[2] = n;
	return true;
}

// [Doruk-Aksoy] Each of the three timing blocks' hash from bytes ReadTiming measured, 0 for one `flags4` leaves out.
inline void TimingHashes(const BYTE* p, const unsigned int ends[3], BYTE flags4, DWORD hash[3])
{
	static const BYTE bits[3] = { SNAP_PROPS4_SPEEDS, SNAP_PROPS4_MINTICS, SNAP_PROPS4_WEAPONS };
	unsigned int start = 0;
	for (unsigned int b = 0; b < 3; ++b)
	{
		hash[b] = (flags4 & bits[b]) ? PropsBytesHash(p + start, ends[b] - start) : 0;
		start = ends[b];
	}
}

// [Doruk-Aksoy] The bytes a set's held weapons may take past its own blocks and `words` user-variable words, so the widest set stays inside a payload.
inline unsigned int TimingWeaponRoom(unsigned int words, unsigned int ownBytes)
{
	const unsigned int used = SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_PROPS + 6 * words + ownBytes + 1;
	return (used < SNAP_PROPS_PAYLOAD_MAX) ? SNAP_PROPS_PAYLOAD_MAX - used : 0u;
}

// [Kaori-Chani] Which fields two sets differ in, each flags byte's a byte up from the one before:
// a field moves when its flag or any value differs.
inline DWORD PropsMoved(const SnapProps& a, const SnapProps& b)
{
	DWORD m = (DWORD)((a.flags ^ b.flags) | ((a.flags2 ^ b.flags2) << 8)
		| ((a.flags3 ^ b.flags3) << 16)) | ((DWORD)(a.flags4 ^ b.flags4) << 24);
	if ((a.scaleX != b.scaleX) || (a.scaleY != b.scaleY))
		m |= SNAP_PROPS_SCALE;
	if (a.roll != b.roll)
		m |= SNAP_PROPS_ROLL;
	if ((a.matLen != b.matLen) || (memcmp(a.material, b.material, a.matLen) != 0))
		m |= SNAP_PROPS_MATERIAL;
	// [Kaori-Chani] Only the rows and args a mask covers, an unset one being never written or read.
	if (a.uniSet != b.uniSet)
		m |= SNAP_PROPS_UNIFORMS;
	for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		if (((a.uniSet & (1u << u)) != 0) && (memcmp(a.uni[u], b.uni[u], sizeof(a.uni[u])) != 0))
			m |= SNAP_PROPS_UNIFORMS;
	if (a.argSet != b.argSet)
		m |= SNAP_PROPS_ARGS;
	for (unsigned int i = 0; i < SNAP_PROPS_ARG_COUNT; ++i)
		if (((a.argSet & (1u << i)) != 0) && (a.args[i] != b.args[i]))
			m |= SNAP_PROPS_ARGS;
	if (a.stencil != b.stencil)
		m |= SNAP_PROPS_STENCIL;
	if (a.gravity != b.gravity)
		m |= SNAP_PROPS_GRAVITY;
	if (a.alpha != b.alpha)
		m |= (WORD)(SNAP_PROPS2_ALPHA << 8);
	if ((a.sprite != b.sprite) || (a.frame != b.frame) || (a.spriteState != b.spriteState))
		m |= (WORD)(SNAP_PROPS2_SPRITE << 8);
	if ((a.offsetX != b.offsetX) || (a.offsetY != b.offsetY))
		m |= (WORD)(SNAP_PROPS2_OFFSET << 8);
	if ((a.viewYaw != b.viewYaw) || (a.viewPitch != b.viewPitch) || (a.viewRoll != b.viewRoll))
		m |= (WORD)(SNAP_PROPS2_VIEW << 8);
	if ((a.spriteAngle != b.spriteAngle) || (a.spriteRotation != b.spriteRotation))
		m |= (WORD)(SNAP_PROPS2_SPRITEANGLES << 8);
	if (a.team != b.team)
		m |= (WORD)(SNAP_PROPS2_TEAM << 8);
	if (a.friendPlayer != b.friendPlayer)
		m |= (WORD)(SNAP_PROPS2_FRIEND << 8);
	if ((a.speciesLen != b.speciesLen) || (memcmp(a.species, b.species, a.speciesLen) != 0))
		m |= (DWORD)SNAP_PROPS3_SPECIES << 16;
	if ((a.shooter != b.shooter) || (a.shooterGen != b.shooterGen))
		m |= (DWORD)SNAP_PROPS3_SHOOTER << 16;
	if (a.lightCount != b.lightCount)
		m |= (DWORD)SNAP_PROPS3_LIGHTS << 16;
	for (unsigned int l = 0; (l < a.lightCount) && (l < SNAP_PROPS_LIGHTS_MAX); ++l)
		if (PropsLightMoved(a.lights[l], b.lights[l]))
			m |= (DWORD)SNAP_PROPS3_LIGHTS << 16;
	if (a.thruBits != b.thruBits)
		m |= (DWORD)SNAP_PROPS3_THRUBITS << 16;
	if ((a.tagLen != b.tagLen) || (memcmp(a.tag, b.tag, a.tagLen) != 0))
		m |= (DWORD)SNAP_PROPS3_TAG << 16;
	if (memcmp(a.visible, b.visible, sizeof(a.visible)) != 0)
		m |= (DWORD)SNAP_PROPS3_VISIBLE << 16;
	// [Kaori-Chani] Only the members a mask covers, as the args.
	if (a.memberSet != b.memberSet)
		m |= (DWORD)SNAP_PROPS4_MEMBERS << 24;
	for (unsigned int k = 0; k < SNAP_PROPS_MEMBER_COUNT; ++k)
		if (((a.memberSet & (1u << k)) != 0) && (a.members[k] != b.members[k]))
			m |= (DWORD)SNAP_PROPS4_MEMBERS << 24;
	// [Kaori-Chani] The user-variable words by count and hash, so a value moving moves them.
	if ((a.uvCount != b.uvCount) || (a.uvHash != b.uvHash))
		m |= (DWORD)SNAP_PROPS4_USERWORDS << 24;
	if (a.marineSprite != b.marineSprite)
		m |= (DWORD)SNAP_PROPS4_MARINE << 24;
	// [Doruk-Aksoy] features/subtic: each timing block by its hash, as the words by theirs.
	static const BYTE timingBits[3] = { SNAP_PROPS4_SPEEDS, SNAP_PROPS4_MINTICS, SNAP_PROPS4_WEAPONS };
	for (unsigned int t = 0; t < 3; ++t)
		if (a.timingHash[t] != b.timingHash[t])
			m |= (DWORD)timingBits[t] << 24;
	if (a.hiddenFrom != b.hiddenFrom)
		m |= (DWORD)SNAP_PROPS4_HIDDENFROM << 24;
	return m;
}

// [Kaori-Chani] One light's bytes, each name capped, and a direct light's look after its names.
inline unsigned int WritePropsLight(BYTE* p, const SnapPropsLight& l)
{
	const unsigned int idLen = (l.idLen <= SNAP_PROPS_LIGHTNAME_MAX)
		? l.idLen : SNAP_PROPS_LIGHTNAME_MAX;
	const unsigned int defLen = (l.defLen <= SNAP_PROPS_LIGHTNAME_MAX)
		? l.defLen : SNAP_PROPS_LIGHTNAME_MAX;
	unsigned int n = 0;
	p[n++] = (BYTE)idLen;
	memcpy(p + n, l.id, idLen);	n += idLen;
	p[n++] = (BYTE)defLen;
	memcpy(p + n, l.def, defLen);	n += defLen;
	if (defLen == 0)
	{
		p[n++] = l.type;
		Put32(p + n, l.color);	n += 4;
		Put32(p + n, (DWORD)l.radius1);	n += 4;
		Put32(p + n, (DWORD)l.radius2);	n += 4;
		Put16(p + n, l.flags);	n += 2;
	}
	return n;
}

// Body only; see WriteEventBody. The length byte counts everything after it.
// [Kaori-Chani] `pWords` gives the user-variable words, none where it is NULL, and `p` holds them.
// [Doruk-Aksoy] `pTiming` gives the timing values' bytes the same way.
inline unsigned int WritePropsBody(BYTE* p, const SnapProps& s, const SnapUserWords* pWords = NULL,
	const SnapTimingBytes* pTiming = NULL)
{
	p[0] = (BYTE)(SNAPGRP_EVENT | SNAPEV_PROPS);
	unsigned int n = SNAP_EVENT_MASK_BYTES;
	const unsigned int lenAt = n++;
	// [Kaori-Chani] Each MORE is the writer's own: set exactly when a later byte's flag is.
	// [Doruk-Aksoy] Timing flags with no bytes to back them are dropped, as a block is never empty.
	const BYTE flags4 = (BYTE)(s.flags4 & SNAP_PROPS4_KNOWN
		& (((pTiming != NULL) && (pTiming->count != 0)) ? 0xFF : (BYTE)~SNAP_PROPS4_TIMING));
	const BYTE flags3 = (BYTE)((s.flags3 & SNAP_PROPS3_KNOWN)
		| (((s.flags3 & SNAP_PROPS3_SHOOTER) != 0) ? SNAP_PROPS3_SHOOTERGEN : 0)
		| ((flags4 != 0) ? SNAP_PROPS3_MORE : 0));
	const BYTE flags2 = (BYTE)((s.flags2 & SNAP_PROPS2_KNOWN)
		| ((flags3 != 0) ? SNAP_PROPS2_MORE : 0));
	p[n++] = (BYTE)((flags2 != 0) ? (s.flags | SNAP_PROPS_MORE) : (s.flags & ~SNAP_PROPS_MORE));
	if (s.flags & SNAP_PROPS_SCALE)
	{
		Put16(p + n, s.scaleX);	n += 2;
		Put16(p + n, s.scaleY);	n += 2;
	}
	if (s.flags & SNAP_PROPS_ROLL)
	{
		Put16(p + n, s.roll);	n += 2;
	}
	if (s.flags & SNAP_PROPS_MATERIAL)
	{
		const unsigned int len = (s.matLen <= SNAP_PROPS_MATNAME_MAX)
			? s.matLen : SNAP_PROPS_MATNAME_MAX;
		p[n++] = (BYTE)len;
		for (unsigned int i = 0; i < len; ++i)
			p[n++] = (BYTE)s.material[i];
	}
	if (s.flags & SNAP_PROPS_UNIFORMS)
	{
		// The mask leads, so only the slots an actor actually holds cost bytes.
		p[n++] = s.uniSet;
		for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		{
			if ((s.uniSet & (1u << u)) == 0)
				continue;
			for (unsigned int k = 0; k < 4; ++k)
			{
				PutFloat32(p + n, s.uni[u][k]);
				n += 4;
			}
		}
	}
	if (s.flags & SNAP_PROPS_ARGS)
	{
		const BYTE set = (BYTE)(s.argSet & ((1u << SNAP_PROPS_ARG_COUNT) - 1));
		p[n++] = set;
		for (unsigned int a = 0; a < SNAP_PROPS_ARG_COUNT; ++a)
		{
			if ((set & (1u << a)) != 0)
			{
				Put32(p + n, (DWORD)s.args[a]);
				n += 4;
			}
		}
	}
	if (s.flags & SNAP_PROPS_STENCIL)
	{
		p[n++] = (BYTE)(s.stencil >> 16);
		p[n++] = (BYTE)(s.stencil >> 8);
		p[n++] = (BYTE)s.stencil;
	}
	if (s.flags & SNAP_PROPS_GRAVITY)
	{
		Put16(p + n, (WORD)s.gravity);	n += 2;
	}
	// [Kaori-Chani] After every first-byte field, so a reader that knows only those stops there.
	if (flags2 != 0)
	{
		p[n++] = flags2;
		if (flags2 & SNAP_PROPS2_ALPHA)
		{
			Put16(p + n, s.alpha);	n += 2;
		}
		if (flags2 & SNAP_PROPS2_SPRITE)
		{
			Put16(p + n, s.sprite);	n += 2;
			p[n++] = s.frame;
			Put16(p + n, s.spriteState);	n += 2;
		}
		if (flags2 & SNAP_PROPS2_OFFSET)
		{
			PutFloat32(p + n, s.offsetX);	n += 4;
			PutFloat32(p + n, s.offsetY);	n += 4;
		}
		if (flags2 & SNAP_PROPS2_VIEW)
		{
			Put16(p + n, (WORD)s.viewYaw);	n += 2;
			Put16(p + n, (WORD)s.viewPitch);	n += 2;
			Put16(p + n, (WORD)s.viewRoll);	n += 2;
		}
		if (flags2 & SNAP_PROPS2_SPRITEANGLES)
		{
			Put16(p + n, (WORD)s.spriteAngle);	n += 2;
			Put16(p + n, (WORD)s.spriteRotation);	n += 2;
		}
		if (flags2 & SNAP_PROPS2_TEAM)
			p[n++] = s.team;
		if (flags2 & SNAP_PROPS2_FRIEND)
			p[n++] = s.friendPlayer;
	}
	// [Kaori-Chani] After every second-byte field, as the second byte follows the first's.
	if (flags3 != 0)
	{
		p[n++] = flags3;
		if (flags3 & SNAP_PROPS3_SPECIES)
		{
			const unsigned int len = (s.speciesLen <= SNAP_PROPS_SPECIES_MAX)
				? s.speciesLen : SNAP_PROPS_SPECIES_MAX;
			p[n++] = (BYTE)len;
			for (unsigned int i = 0; i < len; ++i)
				p[n++] = (BYTE)s.species[i];
		}
		if (flags3 & SNAP_PROPS3_SHOOTER)
		{
			Put16(p + n, s.shooter);	n += 2;
			p[n++] = s.shooterGen;
		}
		if (flags3 & SNAP_PROPS3_LIGHTS)
		{
			const unsigned int count = (s.lightCount <= SNAP_PROPS_LIGHTS_MAX)
				? s.lightCount : SNAP_PROPS_LIGHTS_MAX;
			p[n++] = (BYTE)count;
			for (unsigned int l = 0; l < count; ++l)
				n += WritePropsLight(p + n, s.lights[l]);
		}
		if (flags3 & SNAP_PROPS3_THRUBITS)
		{
			Put32(p + n, s.thruBits);	n += 4;
		}
		if (flags3 & SNAP_PROPS3_TAG)
		{
			const unsigned int len = (s.tagLen <= SNAP_PROPS_TAG_MAX)
				? s.tagLen : SNAP_PROPS_TAG_MAX;
			p[n++] = (BYTE)len;
			memcpy(p + n, s.tag, len);	n += len;
		}
		if (flags3 & SNAP_PROPS3_VISIBLE)
		{
			for (unsigned int v = 0; v < SNAP_PROPS_VISIBLE_ANGLES; ++v)
			{
				Put16(p + n, (WORD)s.visible[v]);	n += 2;
			}
		}
	}
	// [Kaori-Chani] After every third-byte field, as the third byte follows the second's.
	if (flags4 != 0)
	{
		p[n++] = flags4;
		if (flags4 & SNAP_PROPS4_MEMBERS)
		{
			p[n++] = s.memberSet;
			for (unsigned int k = 0; k < SNAP_PROPS_MEMBER_COUNT; ++k)
			{
				if (s.memberSet & (1u << k))
				{
					Put32(p + n, (DWORD)s.members[k]);	n += 4;
				}
			}
		}
		if (flags4 & SNAP_PROPS4_MARINE)
		{
			Put16(p + n, s.marineSprite);	n += 2;
		}
		// [Kaori-Chani] A two-byte count, then each word's index and four bytes, as packed.
		if (flags4 & SNAP_PROPS4_USERWORDS)
		{
			const unsigned int given = (pWords != NULL) ? pWords->count : 0u;
			const unsigned int count = (given <= SNAP_PROPS_USERWORDS_MAX)
				? given : (unsigned int)SNAP_PROPS_USERWORDS_MAX;
			Put16(p + n, (WORD)count);	n += 2;
			if (count != 0)
				memcpy(p + n, pWords->p, 6 * count);
			n += 6 * count;
		}
		// [Doruk-Aksoy] features/subtic: the timing values' bytes as packed, after the words.
		if (flags4 & SNAP_PROPS4_TIMING)
		{
			memcpy(p + n, pTiming->p, pTiming->count);
			n += pTiming->count;
		}
		if (flags4 & SNAP_PROPS4_HIDDENFROM)
		{
			Put16(p + n, s.hiddenFrom);	n += 2;
		}
	}
	// Never 0: a zero length is EventRecordBytes' own sentinel for a bad body.
	const unsigned int body = n - lenAt - 1;
	if (body <= SNAP_EVLEN_MAX)
	{
		p[lenAt] = (BYTE)body;
		return n;
	}
	// [Kaori-Chani] A body past one byte's lengths moves up two for the wide length.
	memmove(p + lenAt + 3, p + lenAt + 1, body);
	p[lenAt] = (BYTE)SNAP_EVLEN_WIDE;
	Put16(p + lenAt + 1, (WORD)body);
	return n + 2;
}

// [Kaori-Chani] One light at n, moving n past it; false for a body that cuts it short or a name
// past the cap.
inline bool ReadPropsLight(const BYTE* p, unsigned int len, unsigned int& n, SnapPropsLight& l)
{
	if ((n + 1) > len)
		return false;
	const unsigned int idLen = p[n++];
	if ((idLen > SNAP_PROPS_LIGHTNAME_MAX) || ((n + idLen + 1) > len))
		return false;
	l.idLen = (BYTE)idLen;
	memcpy(l.id, p + n, idLen);	n += idLen;
	const unsigned int defLen = p[n++];
	if ((defLen > SNAP_PROPS_LIGHTNAME_MAX) || ((n + defLen) > len))
		return false;
	l.defLen = (BYTE)defLen;
	memcpy(l.def, p + n, defLen);	n += defLen;
	if (defLen != 0)
		return true;
	if ((n + SNAP_PROPS_LIGHTLOOK) > len)
		return false;
	l.type = p[n++];
	l.color = Read32(p + n);	n += 4;
	l.radius1 = (int)Read32(p + n);	n += 4;
	l.radius2 = (int)Read32(p + n);	n += 4;
	l.flags = Read16(p + n);	n += 2;
	return true;
}

// [Kaori-Chani] A set's words at `p` into its count and hash, and in place where the caller wants
// them.
inline void ReadPropsWords(const BYTE* p, unsigned int count, SnapProps& s, SnapUserWords* pWords)
{
	s.uvCount = (WORD)count;
	s.uvHash = UserWordsHash(p, count);
	if (pWords != NULL)
	{
		pWords->p = p;
		pWords->count = count;
	}
}

// Payload only, past the length byte, `len` being what that byte said. False
// for a body that does not hold what its flags claim, which the caller counts.
// [Kaori-Chani] `pWords`, where given, points at the user-variable words in place.
// [Doruk-Aksoy] And `pTiming` at the timing values' bytes, the set taking their length and hashes.
inline bool ReadProps(const BYTE* p, unsigned int len, SnapProps& s, SnapUserWords* pWords = NULL,
	SnapTimingBytes* pTiming = NULL)
{
	memset(&s, 0, sizeof(s));
	if (pWords != NULL)
	{
		pWords->p = NULL;
		pWords->count = 0;
	}
	if (pTiming != NULL)
	{
		pTiming->p = NULL;
		pTiming->count = 0;
	}
	bool bOldWords = false;
	if (len < 1)
		return false;
	unsigned int n = 0;
	s.flags = p[n++];
	// [Kaori-Chani] The writer's, so never kept: a caller compares flags as they were set.
	const bool more = (s.flags & SNAP_PROPS_MORE) != 0;
	s.flags &= (BYTE)~SNAP_PROPS_MORE;
	if (s.flags & SNAP_PROPS_SCALE)
	{
		if ((n + 4) > len)
			return false;
		s.scaleX = Read16(p + n);	n += 2;
		s.scaleY = Read16(p + n);	n += 2;
	}
	if (s.flags & SNAP_PROPS_ROLL)
	{
		if ((n + 2) > len)
			return false;
		s.roll = Read16(p + n);	n += 2;
	}
	if (s.flags & SNAP_PROPS_MATERIAL)
	{
		if ((n + 1) > len)
			return false;
		const unsigned int mat = p[n++];
		if ((mat > SNAP_PROPS_MATNAME_MAX) || ((n + mat) > len))
			return false;
		s.matLen = (BYTE)mat;
		for (unsigned int i = 0; i < mat; ++i)
			s.material[i] = (char)p[n++];
	}
	if (s.flags & SNAP_PROPS_UNIFORMS)
	{
		if ((n + 1) > len)
			return false;
		s.uniSet = p[n++];
		if ((n + 16 * PropsUniformCount(s.uniSet)) > len)
			return false;
		for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		{
			if ((s.uniSet & (1u << u)) == 0)
				continue;
			for (unsigned int k = 0; k < 4; ++k)
			{
				s.uni[u][k] = ReadFloat32(p + n);
				n += 4;
			}
		}
	}
	if (s.flags & SNAP_PROPS_ARGS)
	{
		if ((n + 1) > len)
			return false;
		s.argSet = p[n++];
		if ((s.argSet >> SNAP_PROPS_ARG_COUNT) != 0)
			return false;
		for (unsigned int a = 0; a < SNAP_PROPS_ARG_COUNT; ++a)
		{
			if ((s.argSet & (1u << a)) == 0)
				continue;
			if ((n + 4) > len)
				return false;
			s.args[a] = (int)Read32(p + n);
			n += 4;
		}
	}
	if (s.flags & SNAP_PROPS_STENCIL)
	{
		if ((n + 3) > len)
			return false;
		s.stencil = ((DWORD)p[n] << 16) | ((DWORD)p[n + 1] << 8) | (DWORD)p[n + 2];
		n += 3;
	}
	if (s.flags & SNAP_PROPS_GRAVITY)
	{
		if ((n + 2) > len)
			return false;
		s.gravity = (SWORD)Read16(p + n);	n += 2;
	}
	// [Kaori-Chani] A second-byte flag this reader does not know is skipped with the body's rest.
	if (more)
	{
		if ((n + 1) > len)
			return false;
		s.flags2 = p[n++];
		if (s.flags2 & SNAP_PROPS2_ALPHA)
		{
			if ((n + 2) > len)
				return false;
			s.alpha = Read16(p + n);	n += 2;
		}
		if (s.flags2 & SNAP_PROPS2_SPRITE)
		{
			if ((n + 5) > len)
				return false;
			s.sprite = Read16(p + n);	n += 2;
			s.frame = p[n++];
			s.spriteState = Read16(p + n);	n += 2;
		}
		if (s.flags2 & SNAP_PROPS2_OFFSET)
		{
			if ((n + 8) > len)
				return false;
			s.offsetX = ReadFloat32(p + n);	n += 4;
			s.offsetY = ReadFloat32(p + n);	n += 4;
		}
		if (s.flags2 & SNAP_PROPS2_VIEW)
		{
			if ((n + 6) > len)
				return false;
			s.viewYaw = (SWORD)Read16(p + n);	n += 2;
			s.viewPitch = (SWORD)Read16(p + n);	n += 2;
			s.viewRoll = (SWORD)Read16(p + n);	n += 2;
		}
		if (s.flags2 & SNAP_PROPS2_SPRITEANGLES)
		{
			if ((n + 4) > len)
				return false;
			s.spriteAngle = (SWORD)Read16(p + n);	n += 2;
			s.spriteRotation = (SWORD)Read16(p + n);	n += 2;
		}
		if (s.flags2 & SNAP_PROPS2_TEAM)
		{
			if ((n + 1) > len)
				return false;
			s.team = p[n++];
		}
		if (s.flags2 & SNAP_PROPS2_FRIEND)
		{
			if ((n + 1) > len)
				return false;
			s.friendPlayer = p[n++];
		}
	}
	// [Kaori-Chani] The third byte follows the second's fields, its MORE the writer's alone.
	const bool more2 = (s.flags2 & SNAP_PROPS2_MORE) != 0;
	s.flags2 &= (BYTE)~SNAP_PROPS2_MORE;
	if (more2)
	{
		if ((n + 1) > len)
			return false;
		s.flags3 = p[n++];
		if (s.flags3 & SNAP_PROPS3_SPECIES)
		{
			if ((n + 1) > len)
				return false;
			const unsigned int name = p[n++];
			if ((name > SNAP_PROPS_SPECIES_MAX) || ((n + name) > len))
				return false;
			s.speciesLen = (BYTE)name;
			for (unsigned int i = 0; i < name; ++i)
				s.species[i] = (char)p[n++];
		}
		if (s.flags3 & SNAP_PROPS3_SHOOTER)
		{
			if ((n + 2) > len)
				return false;
			s.shooter = Read16(p + n);	n += 2;
		}
		// [Kaori-Chani] The writer's own bit, so the set reads back as it was handed over.
		if (s.flags3 & SNAP_PROPS3_SHOOTERGEN)
		{
			if (((s.flags3 & SNAP_PROPS3_SHOOTER) == 0) || ((n + 1) > len))
				return false;
			s.shooterGen = p[n++];
			s.flags3 &= (BYTE)~SNAP_PROPS3_SHOOTERGEN;
		}
		if (s.flags3 & SNAP_PROPS3_LIGHTS)
		{
			if ((n + 1) > len)
				return false;
			const unsigned int count = p[n++];
			if (count > SNAP_PROPS_LIGHTS_MAX)
				return false;
			s.lightCount = (BYTE)count;
			for (unsigned int l = 0; l < count; ++l)
				if (!ReadPropsLight(p, len, n, s.lights[l]))
					return false;
		}
		if (s.flags3 & SNAP_PROPS3_THRUBITS)
		{
			if ((n + 4) > len)
				return false;
			s.thruBits = Read32(p + n);	n += 4;
		}
		if (s.flags3 & SNAP_PROPS3_TAG)
		{
			if ((n + 1) > len)
				return false;
			const unsigned int tag = p[n++];
			if ((tag > SNAP_PROPS_TAG_MAX) || ((n + tag) > len))
				return false;
			s.tagLen = (BYTE)tag;
			memcpy(s.tag, p + n, tag);	n += tag;
		}
		if (s.flags3 & SNAP_PROPS3_VISIBLE)
		{
			if ((n + 2 * SNAP_PROPS_VISIBLE_ANGLES) > len)
				return false;
			for (unsigned int v = 0; v < SNAP_PROPS_VISIBLE_ANGLES; ++v)
			{
				s.visible[v] = (SWORD)Read16(p + n);	n += 2;
			}
		}
	}
	// [Kaori-Chani] The fourth byte follows the third's fields, its MORE the writer's alone.
	const bool more3 = (s.flags3 & SNAP_PROPS3_MORE) != 0;
	s.flags3 &= (BYTE)~SNAP_PROPS3_MORE;
	if (more3)
	{
		if ((n + 1) > len)
			return false;
		s.flags4 = p[n++];
		if (s.flags4 & SNAP_PROPS4_MEMBERS)
		{
			if ((n + 1) > len)
				return false;
			s.memberSet = p[n++];
			for (unsigned int k = 0; k < SNAP_PROPS_MEMBER_COUNT; ++k)
			{
				if ((s.memberSet & (1u << k)) == 0)
					continue;
				if ((n + 4) > len)
					return false;
				s.members[k] = (int)Read32(p + n);	n += 4;
			}
		}
		// [Kaori-Chani] An older writer's words, a one-byte count before the marine's sprite.
		if (s.flags4 & SNAP_PROPS4_USERVARS)
		{
			if ((n + 1) > len)
				return false;
			const unsigned int count = p[n++];
			if ((count > SNAP_PROPS_USERVARS_MAX) || ((n + 6 * count) > len))
				return false;
			ReadPropsWords(p + n, count, s, pWords);
			n += 6 * count;
			bOldWords = true;
		}
		if (s.flags4 & SNAP_PROPS4_MARINE)
		{
			if ((n + 2) > len)
				return false;
			s.marineSprite = Read16(p + n);	n += 2;
		}
		if (s.flags4 & SNAP_PROPS4_USERWORDS)
		{
			if ((n + 2) > len)
				return false;
			const unsigned int count = Read16(p + n);	n += 2;
			if ((count > SNAP_PROPS_USERWORDS_MAX) || ((n + 6 * count) > len))
				return false;
			ReadPropsWords(p + n, count, s, pWords);
			n += 6 * count;
		}
		// [Doruk-Aksoy] features/subtic: the timing values, measured and hashed in place.
		if (s.flags4 & SNAP_PROPS4_TIMING)
		{
			SnapTiming t;
			unsigned int ends[3];
			unsigned int m = 0;
			if (ReadTiming(p + n, len - n, s.flags4, m, t, ends) == false)
				return false;
			s.timingBytes = (WORD)m;
			TimingHashes(p + n, ends, s.flags4, s.timingHash);
			if (pTiming != NULL)
			{
				pTiming->p = p + n;
				pTiming->count = m;
			}
			n += m;
		}
		if (s.flags4 & SNAP_PROPS4_HIDDENFROM)
		{
			if ((n + 2) > len)
				return false;
			s.hiddenFrom = Read16(p + n);	n += 2;
		}
		// [Kaori-Chani] An older writer's words read as this build's own, which both mean.
		if (bOldWords)
			s.flags4 = (BYTE)((s.flags4 & ~SNAP_PROPS4_USERVARS) | SNAP_PROPS4_USERWORDS);
	}
	return true;
}

}} // namespace zx::netsnapshot

// Set by the server from its suppression cvar, since the machine that gates
// MoveLocalPlayer must be the one that says so.
#define SNAPLOCAL_AUTHORITATIVE	( 1 << 0 )

// What cl_pred.cpp's replay takes as server truth; viewheight, on-ground,
// crouch and the weapon timeline are not carried (4.2).
struct SnapLocalState
{
	BYTE	flags;			// SNAPLOCAL_*
	DWORD	clientTic;		// the client gametic the server last processed
	fixed_t	x, y, z;		// unquantized
	fixed_t	velx, vely, velz;
	SWORD	jumpTics;		// signed: -1 and -2 are live values (p_user.cpp)
};

namespace zx { namespace netsnapshot {

// Body only; see WriteEventBody.
inline unsigned int WriteLocalBody(BYTE* p, const SnapFrame& f,
	const SnapLocalState& s)
{
	p[0] = (BYTE)(SNAPGRP_EVENT | SNAPEV_LOCAL);
	unsigned int n = SNAP_EVENT_MASK_BYTES;
	p[n] = s.flags;							n += 1;
	Put32(p + n, s.clientTic);			n += 4;
	n += PutFixedIn(p + n, f, 0, s.x);
	n += PutFixedIn(p + n, f, 1, s.y);
	n += PutFixedIn(p + n, f, 2, s.z);
	Put32(p + n, (DWORD)s.velx);		n += 4;
	Put32(p + n, (DWORD)s.vely);		n += 4;
	Put32(p + n, (DWORD)s.velz);		n += 4;
	Put16(p + n, (WORD)s.jumpTics);	n += 2;
	return n;
}

// Payload only; the caller has already consumed id and mask.
inline void ReadLocal(const BYTE* p, const SnapFrame& f, SnapLocalState& s)
{
	s.flags = p[0];							p += 1;
	s.clientTic = Read32(p);			p += 4;
	s.x = ReadFixedIn(p, f, 0);		p += FixedBytes(f, 0);
	s.y = ReadFixedIn(p, f, 1);		p += FixedBytes(f, 1);
	s.z = ReadFixedIn(p, f, 2);		p += FixedBytes(f, 2);
	s.velx = ReadFixed32(p);		p += 4;
	s.vely = ReadFixed32(p);		p += 4;
	s.velz = ReadFixed32(p);		p += 4;
	s.jumpTics = (SWORD)Read16(p);		p += 2;
}

}} // namespace zx::netsnapshot

// The writer and reader above must match the constant that sizes every
// buffer carrying them.
typedef char snap_assert_evbytes_local[
	(SNAP_EVBYTES_LOCAL == (1 + 4 + 4 + 4 + 4 + 4 + 4 + 4 + 2)) ? 1 : -1];

namespace zx { namespace netsnapshot {

// Reads a branch payload (id and mask consumed), returning the tic it was
// observed on, so the caller can reject one older than the state it overwrites.
inline WORD ReadEvent(const BYTE * p, const SnapFrame& f, BYTE type,
	SnapEntityState & e)
{
	WORD tic = 0;
	if (EventIsBranch(type))
	{
		tic = Read16(p);		p += 2;
		// [Kaori-Chani] The tics its state was entered before `tic`, 0 on time (v43).
		const bool headed = ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHHEAD)
			|| EventIsDeath(type);
		e.appearAge = (headed || ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHAGED)) ? *p++ : (BYTE)0;
		e.qstate = Read16(p);	p += 2;
		e.qtics = p[0];				p += 1;
		e.qx = ReadPosIn(p, f, 0);	p += PosBytes(f, 0);
		e.qy = ReadPosIn(p, f, 1);	p += PosBytes(f, 1);
		e.qz = ReadPosIn(p, f, 2);	p += PosBytes(f, 2);
		// [Kaori-Chani] Its chain's head, none for an event that carries none (v45).
		e.headQState = headed ? Read16(p) : (WORD)SNAP_STATE_UNKNOWN;
		e.headAge = headed ? p[2] : (BYTE)0;
		// [Doruk-Aksoy] The bit is the type's to say, so a head and its turns come together or not at all (v53).
		const bool way = ((type & SNAPEV_TYPEMASK) == SNAPEV_BRANCHWAY);
		e.headAge = (BYTE)((e.headAge & ~SNAP_HEAD_WAY) | (way ? SNAP_HEAD_WAY : 0));
		e.wayTurns = way ? Read16(p + SNAP_RECORD_HEAD_BYTES) : (WORD)0;
	}
	return tic;
}

}} // namespace zx::netsnapshot

// [Kaori-Chani] The stream version whose record mask may take the second byte SNAPGRP_EXT
// announces.
#define ZSNAP_VERSION_MASKEXT	36

// [Kaori-Chani] The stream version whose second mask byte may carry SNAPGRP_TARGET.
#define ZSNAP_VERSION_TARGET	40

// [Kaori-Chani] The stream version whose second mask byte's bit 6 is SNAPGRP_EXT2, not EXACTVEL.
#define ZSNAP_VERSION_MASKEXT2	41

// [Kaori-Chani] The stream version whose third mask byte may carry SNAPGRP_HEAD.
#define ZSNAP_VERSION_HEAD	45

// [Kaori-Chani] The stream version whose enters and TARGET carry a generation after each net id.
#define ZSNAP_VERSION_GEN	46

// [Kaori-Chani] The stream version whose chain head's age byte is its tics since plus one.
#define ZSNAP_VERSION_HEADTIC	47

// [Doruk-Aksoy] The stream version whose third mask byte may carry SNAPGRP_FUAINDEX.
#define ZSNAP_VERSION_FUAINDEX	50
// [Doruk-Aksoy] The stream version whose third mask byte may carry SNAPGRP_SYNCKEYS.
#define ZSNAP_VERSION_SYNCKEYS	51
// [Kaori-Chani] The stream version whose third mask byte may carry SNAPGRP_FLIGHT.
#define ZSNAP_VERSION_FLIGHT	52
// [Doruk-Aksoy] The stream version whose head may tell a Death's way (SNAP_HEAD_WAY).
#define ZSNAP_VERSION_WAY	53
// [Doruk-Aksoy] The stream version whose third mask byte may carry SNAPGRP_SUBTIC and whose props' fourth byte carries the sub-tic values.
#define ZSNAP_VERSION_SUBTIC	54
// [Kaori-Chani] What ReadRecordMask returns for a mask it cannot take, which ends the payload.
#define SNAPMASK_TRUNCATED	(-1)
#define SNAPMASK_UNKNOWN	(-2)

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A frame's generation bytes as a stream of `version` carries them.
inline void FrameTakeVersion(SnapFrame& f, unsigned int version)
{
	f.genBytes = (BYTE)((version >= ZSNAP_VERSION_GEN) ? SNAP_GEN_BYTES : 0);
}

// [Kaori-Chani] The tics since a chain head's entry its age byte tells in a stream of `version`,
// the byte less one from v47, so 1 is its own tic, and 0 for none.
inline int HeadAgeTics(BYTE wire, unsigned int version)
{
	const int age = (version >= ZSNAP_VERSION_WAY) ? (int)(wire & ~SNAP_HEAD_WAY) : (int)wire;
	return ((version >= ZSNAP_VERSION_HEADTIC) && (age != 0)) ? age - 1 : age;
}

// [Kaori-Chani] A record's mask bytes, the second for a bit past the first and the third for a bit
// past the second, as WriteRecordMask writes them.
inline unsigned int RecordMaskBytes(DWORD mask)
{
	return ((mask & 0xFF0000) != 0) ? 3u : ((mask & 0xFF00) != 0) ? 2u : 1u;
}

// [Kaori-Chani] Writes a record's mask, each further byte only when a bit in it or past it is set,
// so a record that sets none is byte for byte a v35 one.
inline unsigned int WriteRecordMask(BYTE* p, DWORD mask)
{
	const unsigned int n = RecordMaskBytes(mask);
	p[0] = (BYTE)((mask & 0xFF) | ((n > 1) ? SNAPGRP_EXT : 0));
	if (n > 1)
		p[1] = (BYTE)(((mask >> 8) & 0xFF) | ((n > 2) ? (SNAPGRP_EXT2 >> 8) : 0));
	if (n > 2)
		p[2] = (BYTE)(mask >> 16);
	return n;
}

// [Kaori-Chani] A state record's mask from its first byte, returning the bytes it took past that
// byte or a SNAPMASK_ value: from v36 SNAPGRP_EXT announces a second byte at `p`, before v36 ENTER.
// [Kaori-Chani] From v41 SNAPGRP_EXT2 announces a third, and before v41 that bit is EXACTVEL.
inline int ReadRecordMask(BYTE first, const BYTE* p, unsigned int avail, unsigned int version,
	DWORD& mask)
{
	mask = (DWORD)(first & SNAPGRP_GROUPMASK);
	if ((first & SNAPGRP_EXT) == 0)
		return 0;
	if (version < ZSNAP_VERSION_MASKEXT)
	{
		mask |= SNAPGRP_ENTER;
		return 0;
	}
	if (avail < 1)
		return SNAPMASK_TRUNCATED;
	// [Kaori-Chani] TARGET is unknown to a stream before v40, as no older writer set it.
	const DWORD known = (version >= ZSNAP_VERSION_TARGET) ? (DWORD)SNAPGRP_EXTKNOWN
		: (DWORD)(SNAPGRP_EXTKNOWN & ~SNAPGRP_TARGET);
	if ((p[0] & ~(known >> 8)) != 0)
		return SNAPMASK_UNKNOWN;
	const bool bExt2 = (p[0] & (SNAPGRP_EXT2 >> 8)) != 0;
	mask |= (DWORD)(p[0] << 8) & ~(DWORD)SNAPGRP_EXT2;
	if (bExt2 == false)
		return 1;
	// [Kaori-Chani] An older stream's bit 6 is EXACTVEL itself.
	if (version < ZSNAP_VERSION_MASKEXT2)
	{
		mask |= SNAPGRP_EXACTVEL;
		return 1;
	}
	if (avail < 2)
		return SNAPMASK_TRUNCATED;
	// [Kaori-Chani] HEAD is unknown to a stream before v45, as no older writer set it.
	// [Doruk-Aksoy] And FUAINDEX before v50, SYNCKEYS before v51.
	// [Kaori-Chani] And FLIGHT before v52.
	// [Doruk-Aksoy] And SUBTIC before v54.
	const DWORD known2 = (DWORD)SNAPGRP_EXT2KNOWN
		& ((version >= ZSNAP_VERSION_HEAD) ? ~(DWORD)0 : ~(DWORD)SNAPGRP_HEAD)
		& ((version >= ZSNAP_VERSION_FUAINDEX) ? ~(DWORD)0 : ~(DWORD)SNAPGRP_FUAINDEX)
		& ((version >= ZSNAP_VERSION_SYNCKEYS) ? ~(DWORD)0 : ~(DWORD)SNAPGRP_SYNCKEYS)
		& ((version >= ZSNAP_VERSION_FLIGHT) ? ~(DWORD)0 : ~(DWORD)SNAPGRP_FLIGHT)
		& ((version >= ZSNAP_VERSION_SUBTIC) ? ~(DWORD)0 : ~(DWORD)SNAPGRP_SUBTIC);
	if ((p[1] & ~(known2 >> 16)) != 0)
		return SNAPMASK_UNKNOWN;
	mask |= (DWORD)p[1] << 16;
	return 2;
}

// [Kaori-Chani] Whether a record tells where its actor is on its tic: its height alone does, as x
// and y go with any change of theirs, so they are where they were told.
inline bool CarriesPlace(DWORD mask)
{
	return (mask & (SNAPGRP_POS | SNAPGRP_POSZ)) != 0;
}

// [Kaori-Chani] Whether a record carries velocity remainders: given, on an enter with VELMISC,
// whose steps they complete, which is the one rule the writer and every reader keep.
inline bool CarriesVelFrac(DWORD mask, const SnapVelFrac* pFrac)
{
	return (pFrac != NULL) && ((mask & SNAPGRP_ENTER) != 0) && ((mask & SNAPGRP_VELMISC) != 0);
}

// [Kaori-Chani] Whether a record carries a missile's flight: with its remainders, for one with any
// tics, which is the one rule the writer and every reader keep (v52).
inline bool CarriesFlight(DWORD mask, const SnapVelFrac* pFrac)
{
	return CarriesVelFrac(mask, pFrac) && (pFrac->tics != 0);
}

// [Kaori-Chani] Whether a record carries its actor's spawn age: an enter's, for one spawned before
// the snapshot carrying it, which is the one rule the writer and every reader keep (v42).
inline bool CarriesSpawnAge(DWORD mask, const SnapEntityState& e)
{
	return ((mask & SNAPGRP_ENTER) != 0) && (e.spawnAge != 0);
}

// [Kaori-Chani] Whether a record carries its actor's chain head: with APPEAR, its age past 0, which
// is the one rule the writer and every reader keep (v45).
inline bool CarriesHead(DWORD mask, const SnapEntityState& e)
{
	return ((mask & SNAPGRP_APPEAR) != 0) && (e.headAge != 0);
}

// [Doruk-Aksoy] features/subtic: whether a record carries its state's phase and carry: with APPEAR, for an actor the capture gave them, which is the one rule the writer and every reader keep (v54).
inline bool CarriesSubTic(DWORD mask, const SnapEntityState& e)
{
	return ((mask & SNAPGRP_APPEAR) != 0) && (e.subPhase != 0);
}

// [Doruk-Aksoy] A record's phase and carry from their two bytes, the phase held plus one.
inline void ReadRecordSubTic(const BYTE* p, SnapEntityState& st)
{
	st.subPhase = (BYTE)(p[0] + 1);
	st.subCarry = p[1];
}

// [Doruk-Aksoy] The bytes a record's head takes by its age byte, its way's turns among them (v53).
inline unsigned int HeadBytes(BYTE headAge)
{
	return SNAP_RECORD_HEAD_BYTES + (HeadTellsWay(headAge) ? SNAP_RECORD_WAY_BYTES : 0u);
}

// [Doruk-Aksoy] Reads a record's head from a stream of `version` and returns its bytes, 0 when fewer are left.
inline unsigned int ReadHead(const BYTE* p, unsigned int avail, unsigned int version, SnapEntityState& e)
{
	if (avail < SNAP_RECORD_HEAD_BYTES)
		return 0;
	const unsigned int n = (version >= ZSNAP_VERSION_WAY) ? HeadBytes(p[2]) : (unsigned int)SNAP_RECORD_HEAD_BYTES;
	if (avail < n)
		return 0;
	e.headQState = Read16(p);
	e.headAge = p[2];
	e.wayTurns = (n > SNAP_RECORD_HEAD_BYTES) ? Read16(p + SNAP_RECORD_HEAD_BYTES) : (WORD)0;
	return n;
}

// Writes a record body, mask, classId on an enter, then the groups: SNAPGRP_ALL
// with the classId enters, mask 0 is a leave, and a nonzero `targetId` on an
// enter follows the class.
inline unsigned int WriteRecordBody(BYTE* p, const SnapFrame& f, DWORD mask,
	WORD classId, const SnapEntityState& e, const SnapEntityState* pHeld = NULL,
	WORD targetId = 0, const SnapFlagWords* pFlags = NULL, const SnapVelFrac* pFrac = NULL,
	BYTE shooterGen = 0, const SnapSyncValues* pSync = NULL)
{
	// [Kaori-Chani] The bit only where the remainders follow, whatever the caller's mask held.
	const bool frac = CarriesVelFrac(mask, pFrac);
	mask = frac ? (mask | SNAPGRP_EXACTVEL) : (mask & ~(DWORD)SNAPGRP_EXACTVEL);
	const bool aged = CarriesSpawnAge(mask, e);
	mask = aged ? (mask | SNAPGRP_SPAWNAGE) : (mask & ~(DWORD)SNAPGRP_SPAWNAGE);
	const bool flown = CarriesFlight(mask, pFrac);
	mask = flown ? (mask | SNAPGRP_FLIGHT) : (mask & ~(DWORD)SNAPGRP_FLIGHT);
	const bool headed = CarriesHead(mask, e);
	mask = headed ? (mask | SNAPGRP_HEAD) : (mask & ~(DWORD)SNAPGRP_HEAD);
	const bool timed = CarriesSubTic(mask, e);
	mask = timed ? (mask | SNAPGRP_SUBTIC) : (mask & ~(DWORD)SNAPGRP_SUBTIC);
	unsigned int n = WriteRecordMask(p, mask);
	if ((mask & SNAPGRP_GROUPMASK) == 0)
		return n;					// leave tombstone
	if (mask & SNAPGRP_ENTER)
	{
		Put16(p + n, (WORD)((classId & SNAP_CLASS_MASK)
			| ((targetId != 0) ? SNAP_CLASS_TARGET : 0))); n += 2;
		if (f.genBytes != 0)
			p[n++] = e.generation;
		if (targetId != 0)
		{
			Put16(p + n, targetId); n += 2;
			if (f.genBytes != 0)
				p[n++] = shooterGen;
		}
		for (unsigned int k = 0; frac && (k < 3); ++k)
		{
			Put16(p + n, (WORD)pFrac->v[k]); n += 2;
		}
		if (aged)
			p[n++] = e.spawnAge;
		for (unsigned int k = 0; flown && (k < 3); ++k)
		{
			Put16(p + n, (WORD)pFrac->from[k]); n += 2;
		}
		if (flown)
			p[n++] = pFrac->tics;
	}
	if (headed)
	{
		Put16(p + n, e.headQState); n += 2;
		p[n++] = e.headAge;
		if (HeadTellsWay(e.headAge))
		{
			Put16(p + n, e.wayTurns); n += 2;
		}
	}
	if (timed)
	{
		p[n++] = (BYTE)(e.subPhase - 1);
		p[n++] = e.subCarry;
	}
	n += WriteGroups(p + n, f, e, mask, pHeld, pFlags, pSync);
	return n;
}

// A whole record, id included, for the producers that write a payload in one
// pass, unlike the per-client emitter, which writes ids at layout.
inline unsigned int WriteRecord(BYTE* p, const SnapFrame& f, WORD id,
	SnapIdCursor& c, DWORD mask, WORD classId, const SnapEntityState& e,
	const SnapEntityState* pHeld = NULL, WORD targetId = 0, const SnapFlagWords* pFlags = NULL,
	const SnapVelFrac* pFrac = NULL, BYTE shooterGen = 0, const SnapSyncValues* pSync = NULL)
{
	unsigned int n = WriteRecordId(p, id, c);
	n += WriteRecordBody(p + n, f, mask, classId, e, pHeld, targetId, pFlags, pFrac, shooterGen,
		pSync);
	return n;
}

// [Kaori-Chani] The bytes WriteRecordBody writes for this record, which the emitter's budget takes
// rather than the worst case, which FLAGS made more than twice what most records are.
inline unsigned int RecordBodyBytes(const SnapFrame& f, DWORD mask, const SnapEntityState& e,
	WORD targetId, const SnapVelFrac* pFrac = NULL)
{
	const bool frac = CarriesVelFrac(mask, pFrac);
	mask = frac ? (mask | SNAPGRP_EXACTVEL) : (mask & ~(DWORD)SNAPGRP_EXACTVEL);
	const bool aged = CarriesSpawnAge(mask, e);
	mask = aged ? (mask | SNAPGRP_SPAWNAGE) : (mask & ~(DWORD)SNAPGRP_SPAWNAGE);
	const bool flown = CarriesFlight(mask, pFrac);
	mask = flown ? (mask | SNAPGRP_FLIGHT) : (mask & ~(DWORD)SNAPGRP_FLIGHT);
	const bool headed = CarriesHead(mask, e);
	mask = headed ? (mask | SNAPGRP_HEAD) : (mask & ~(DWORD)SNAPGRP_HEAD);
	const bool timed = CarriesSubTic(mask, e);
	mask = timed ? (mask | SNAPGRP_SUBTIC) : (mask & ~(DWORD)SNAPGRP_SUBTIC);
	unsigned int n = RecordMaskBytes(mask);
	if ((mask & SNAPGRP_GROUPMASK) == 0)
		return n;
	if (mask & SNAPGRP_ENTER)
		n += EnterHeadBytes(f, targetId != 0)
			+ (frac ? (unsigned int)SNAP_ENTER_VELFRAC_BYTES : 0u)
			+ (aged ? (unsigned int)SNAP_ENTER_SPAWNAGE_BYTES : 0u)
			+ (flown ? (unsigned int)SNAP_ENTER_FLIGHT_BYTES : 0u);
	if (headed)
		n += HeadBytes(e.headAge);
	if (timed)
		n += SNAP_RECORD_SUBTIC_BYTES;
	return n + GroupBytesFor(f, mask, e);
}

// [Kaori-Chani] The tics from `at` to `now`, held to 0 to `cap`, as a stamp's byte carries (v42).
inline BYTE TicAge(int now, int at, int cap)
{
	const int age = now - at;
	return (BYTE)((age < 0) ? 0 : ((age > cap) ? cap : age));
}

// [Kaori-Chani] The tics past its spawn a server still sends an enter's spawn age, a second,
// past ComputeMsSpawnReplay's reach: SNAP_MS_CATCHUP past a frame's 8-tic clamp (c44d8).
static const int SNAP_SPAWNAGE_HORIZON = 35;

// [Kaori-Chani] The spawn age a server sends, none for an actor spawned on the tic or past the
// horizon, which no replay could use, so its enter carries no byte for it (c44d8).
inline BYTE SpawnAgeSent(int now, int spawnTic)
{
	const int age = now - spawnTic;
	return ((age > 0) && (age <= SNAP_SPAWNAGE_HORIZON)) ? (BYTE)age : (BYTE)0;
}

// [Kaori-Chani] The APPEAR age a server sends, held so the qtics a reader adds it to stays a stay
// under the 255 sentinel, as a state past 254 tics would otherwise end early (c44d8).
inline BYTE AppearAgeSent(int now, int stateTic, BYTE qtics)
{
	const BYTE age = TicAge(now, stateTic, SNAP_APPEAR_AGE_MASK);
	return ((qtics != 255) && (qtics + age > 254)) ? (BYTE)(254 - qtics) : age;
}

// [Doruk-Aksoy] Whether a told age may stand for a longer one, at either cap of AppearAgeSent (stampedTics is the qtics StampAppearTics leaves), and so give one pass a later entry each time; not a state whose own stay reaches the cap, whose next pass looks the same.
inline bool ComputeAppearAgeHeld(int age, int stampedTics, int stateTics)
{
	return (stateTics < SNAP_APPEAR_AGE_MASK)
		&& ((age >= SNAP_APPEAR_AGE_MASK) || (stampedTics == 254));
}

// [Kaori-Chani] A late APPEAR's tics as at the tic its age stamps, which an on-time record carries,
// so a reader ages them from its entry as it does every record's (v42).
inline void StampAppearTics(SnapEntityState& st, DWORD mask)
{
	if (((mask & SNAPGRP_APPEAR) != 0) && (st.appearAge != 0) && (st.qtics != 255))
		st.qtics = (BYTE)((st.qtics + st.appearAge > 254) ? 254 : st.qtics + st.appearAge);
}

// [Kaori-Chani] Reads an enter's velocity remainders, false when fewer than their bytes are left.
inline bool ReadVelFrac(const BYTE* p, unsigned int avail, SnapVelFrac& out)
{
	if (avail < SNAP_ENTER_VELFRAC_BYTES)
		return false;
	for (unsigned int k = 0; k < 3; ++k)
		out.v[k] = (SWORD)Read16(p + 2 * k);
	return true;
}

// [Kaori-Chani] Reads an enter's flight, false when fewer than its bytes are left.
inline bool ReadFlight(const BYTE* p, unsigned int avail, SnapVelFrac& out)
{
	if (avail < SNAP_ENTER_FLIGHT_BYTES)
		return false;
	for (unsigned int k = 0; k < 3; ++k)
		out.from[k] = (SWORD)Read16(p + 2 * k);
	out.tics = p[6];
	return true;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	.ZSNAP FIXTURE FILE FRAMING (design doc appendix B; little-endian)
//
// The file's constants and versions are with ZSNAP_VERSION, after the movers.

//*****************************************************************************
//	MOVER RECORDS
//
// Sector and polyobject thinkers, captured rather than announced (7.1), with
// id 0 and the index in the body, so each costs a one-byte gap.

// Which thinker a body describes, the values appended, never reordered.
enum
{
	SNAPMV_PLAT = 0,
	SNAPMV_FLOOR,
	SNAPMV_ELEVATOR,
	SNAPMV_PILLAR,
	SNAPMV_CEILING,
	SNAPMV_DOOR,
	SNAPMV_ANIMDOOR,
	SNAPMV_POLY,		// one record per polyobject, every action on it
	SNAPMV_COUNT
};

// SVC2_MOVERSOUND's one byte: the class's own choice in the low two bits, the kind above it,
// since a mover whose sound command is keyed on the mover has none a gated client can use.
enum
{
	SNAPSND_CEILING = 0,	// choice is DCeiling's m_Silent, 0 to 2
	SNAPSND_PLAT,			// choice is client_PlayPlatSound's type, 0 to 3
	SNAPSND_ELEVATOR,		// no choice: DElevator::StartFloorSound takes none
	SNAPSND_PILLAR,			// no choice either, and stock has no command of its own
	SNAPSND_COUNT
};
#define SNAPSND_PACK( kind, choice )	(BYTE)((( choice ) & 3 ) | (( kind ) << 2 ))
#define SNAPSND_KIND( packed )		(( packed ) >> 2 )
#define SNAPSND_CHOICE( packed )	(( packed ) & 3 )

namespace zx { namespace netsnapshot {

// The classes the snapshot path tracks, whose legacy commands a gating server
// stops (DAnimatedDoor is replicated by its effects).
inline bool MoverClassTracked(unsigned int cls)
{
	return (cls < SNAPMV_COUNT) && (cls != SNAPMV_ANIMDOOR);
}

}} // namespace zx::netsnapshot

// Flags byte, blocked replicated since a client running no collision for a
// mover cannot tell a stall from a reversal (7.1).
#define SNAPMVF_BLOCKED		0x01	// server's mover is stalled on an obstruction
#define SNAPMVF_GONE		0x02	// thinker destroyed; the client drops its own
#define SNAPMVF_UPDATE		0x04	// RESERVED: body is the mutable subset, not full
// 0x08 was SNAPMVF_POLY, retired in v31 as SNAPMV_POLY says it; never reused.
#define SNAPMVF_STAIR		0x10	// floor body carries the stair timers
// A GONE of a two-plane class no longer speaking for a plane a successor took
// (both set would be a retire, never emitted).
#define SNAPMVF_NOFLOOR		0x20
#define SNAPMVF_NOCEILING	0x40

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The server's map-reset count is a byte and wraps, so how far one count is
// ahead of another is their signed 8-bit difference, which holds while they are under 128 apart.
inline int ResetAhead(BYTE count, BYTE against)
{
	return (int)(SBYTE)(BYTE)(count - against);
}

// The envelope's width for a stream version and the map's index width: class, flags, index
// and the generation (never 0), which a pre-v28 envelope lacks and reads as 0.
inline unsigned int MoverHeaderBytes(unsigned int version, unsigned int indexBytes)
{
	const unsigned int n = 3 + indexBytes;
	return (version >= 28) ? n : (n - 1);
}

inline unsigned int WriteMoverHeader(BYTE* p, BYTE cls, BYTE flags,
	unsigned int index, BYTE gen, unsigned int indexBytes)
{
	p[0] = cls;
	p[1] = flags;
	if (indexBytes >= SNAPMV_INDEX_WIDE)
		Put32(p + 2, index);
	else
		Put16(p + 2, (WORD)index);
	p[2 + indexBytes] = gen;
	return 3 + indexBytes;
}

// `hdrBytes` is MoverHeaderBytes of the stream being read, `indexBytes` its map's.
inline void ReadMoverHeader(const BYTE* p, unsigned int hdrBytes, unsigned int indexBytes,
	BYTE& cls, BYTE& flags, unsigned int& index, BYTE& gen)
{
	cls = p[0];
	flags = p[1];
	index = (indexBytes >= SNAPMV_INDEX_WIDE) ? Read32(p + 2) : Read16(p + 2);
	gen = (hdrBytes > (2 + indexBytes)) ? p[2 + indexBytes] : 0;
}

}} // namespace zx::netsnapshot

// One plat: every field DPlat::Serialize carries, plus the plane, which no
// field of the thinker gives.
struct SnapMoverPlat
{
	fixed_t	speed, low, high, planeD;
	SWORD	wait, count, tag, platID, crush;
	BYTE	status, oldStatus, type;
};

#define SNAPMV_PLAT_BYTES	(4 + 4 + 4 + 4 + 2 + 2 + 2 + 2 + 2 + 1 + 1 + 1)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverPlat(BYTE* p, const SnapMoverPlat& s)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.speed);	n += 4;
	Put32(p + n, (DWORD)s.low);	n += 4;
	Put32(p + n, (DWORD)s.high);	n += 4;
	Put32(p + n, (DWORD)s.planeD);	n += 4;
	Put16(p + n, (WORD)s.wait);	n += 2;
	Put16(p + n, (WORD)s.count);	n += 2;
	Put16(p + n, (WORD)s.tag);		n += 2;
	Put16(p + n, (WORD)s.platID);	n += 2;
	Put16(p + n, (WORD)s.crush);	n += 2;
	p[n++] = s.status;
	p[n++] = s.oldStatus;
	p[n++] = s.type;
	return n;
}

inline void ReadMoverPlat(const BYTE* p, SnapMoverPlat& s)
{
	unsigned int n = 0;
	s.speed  = ReadFixed32(p + n);	n += 4;
	s.low	 = ReadFixed32(p + n);	n += 4;
	s.high	 = ReadFixed32(p + n);	n += 4;
	s.planeD = ReadFixed32(p + n);	n += 4;
	s.wait	 = (SWORD)Read16(p + n);	n += 2;
	s.count	 = (SWORD)Read16(p + n);	n += 2;
	s.tag	 = (SWORD)Read16(p + n);	n += 2;
	s.platID = (SWORD)Read16(p + n);	n += 2;
	s.crush	 = (SWORD)Read16(p + n);	n += 2;
	s.status	= p[n++];
	s.oldStatus	= p[n++];
	s.type		= p[n++];
}

}} // namespace zx::netsnapshot

// One ceiling: DCeiling::Serialize's members less m_Texture and m_NewSpecial,
// read only at a terminal pastdest (format.md).
struct SnapMoverCeiling
{
	fixed_t	speed, speed1, speed2, bottom, top, planeD;	// the ceiling plane
	SWORD	tag, ceilingID, crush;
	BYTE	type, silent, hexencrush;
	SBYTE	direction, oldDirection;	// -1 down, 0 stasis, 1 up
};

#define SNAPMV_CEILING_BYTES	(4 + 4 + 4 + 4 + 4 + 4 + 2 + 2 + 2 + 1 + 1 + 1 + 1 + 1)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverCeiling(BYTE* p, const SnapMoverCeiling& s)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.speed);		n += 4;
	Put32(p + n, (DWORD)s.speed1);		n += 4;
	Put32(p + n, (DWORD)s.speed2);		n += 4;
	Put32(p + n, (DWORD)s.bottom);		n += 4;
	Put32(p + n, (DWORD)s.top);		n += 4;
	Put32(p + n, (DWORD)s.planeD);		n += 4;
	Put16(p + n, (WORD)s.tag);			n += 2;
	Put16(p + n, (WORD)s.ceilingID);	n += 2;
	Put16(p + n, (WORD)s.crush);		n += 2;
	p[n++] = s.type;
	p[n++] = s.silent;
	p[n++] = s.hexencrush;
	p[n++] = (BYTE)s.direction;
	p[n++] = (BYTE)s.oldDirection;
	return n;
}

inline void ReadMoverCeiling(const BYTE* p, SnapMoverCeiling& s)
{
	unsigned int n = 0;
	s.speed		= ReadFixed32(p + n);	n += 4;
	s.speed1	= ReadFixed32(p + n);	n += 4;
	s.speed2	= ReadFixed32(p + n);	n += 4;
	s.bottom	= ReadFixed32(p + n);	n += 4;
	s.top		= ReadFixed32(p + n);	n += 4;
	s.planeD	= ReadFixed32(p + n);	n += 4;
	s.tag		= (SWORD)Read16(p + n);	n += 2;
	s.ceilingID	= (SWORD)Read16(p + n);	n += 2;
	s.crush		= (SWORD)Read16(p + n);	n += 2;
	s.type			= p[n++];
	s.silent		= p[n++];
	s.hexencrush	= p[n++];
	s.direction		= (SBYTE)p[n++];
	s.oldDirection	= (SBYTE)p[n++];
}

}} // namespace zx::netsnapshot

// One floor: DFloor::Serialize's members less m_Texture and m_NewSpecial, as
// for the ceiling, SNAPMVF_STAIR selecting the shape with the stair fields.
struct SnapMoverFloor
{
	fixed_t	speed, destDist, planeD;
	SWORD	floorID, crush;
	BYTE	type, hexencrush;
	SBYTE	direction;

	// SNAPMVF_STAIR only; zeroed by the reader otherwise.
	fixed_t	orgDist;
	int		resetCount, delay, pauseTime, stepTime, perStepTime;
};

#define SNAPMV_FLOOR_BYTES		(4 + 4 + 4 + 2 + 2 + 1 + 1 + 1)
#define SNAPMV_FLOOR_STAIR_BYTES	(SNAPMV_FLOOR_BYTES + 4 + 4 + 4 + 4 + 4 + 4)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverFloor(BYTE* p, const SnapMoverFloor& s,
	bool bStair)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.speed);		n += 4;
	Put32(p + n, (DWORD)s.destDist);	n += 4;
	Put32(p + n, (DWORD)s.planeD);		n += 4;
	Put16(p + n, (WORD)s.floorID);		n += 2;
	Put16(p + n, (WORD)s.crush);		n += 2;
	p[n++] = s.type;
	p[n++] = s.hexencrush;
	p[n++] = (BYTE)s.direction;
	if (bStair)
	{
		Put32(p + n, (DWORD)s.orgDist);		n += 4;
		Put32(p + n, (DWORD)s.resetCount);		n += 4;
		Put32(p + n, (DWORD)s.delay);			n += 4;
		Put32(p + n, (DWORD)s.pauseTime);		n += 4;
		Put32(p + n, (DWORD)s.stepTime);		n += 4;
		Put32(p + n, (DWORD)s.perStepTime);	n += 4;
	}
	return n;
}

inline void ReadMoverFloor(const BYTE* p, SnapMoverFloor& s, bool bStair)
{
	unsigned int n = 0;
	s.speed		= ReadFixed32(p + n);	n += 4;
	s.destDist	= ReadFixed32(p + n);	n += 4;
	s.planeD	= ReadFixed32(p + n);	n += 4;
	s.floorID	= (SWORD)Read16(p + n);	n += 2;
	s.crush		= (SWORD)Read16(p + n);	n += 2;
	s.type			= p[n++];
	s.hexencrush	= p[n++];
	s.direction		= (SBYTE)p[n++];
	if (bStair)
	{
		s.orgDist		= ReadFixed32(p + n);	n += 4;
		s.resetCount	= (int)Read32(p + n);		n += 4;
		s.delay			= (int)Read32(p + n);		n += 4;
		s.pauseTime		= (int)Read32(p + n);		n += 4;
		s.stepTime		= (int)Read32(p + n);		n += 4;
		s.perStepTime	= (int)Read32(p + n);		n += 4;
	}
	else
	{
		// Defined, since a decoded record carries only what the wire did.
		s.orgDist = 0;
		s.resetCount = s.delay = s.pauseTime = s.stepTime = s.perStepTime = 0;
	}
}

}} // namespace zx::netsnapshot

// One door: DDoor::Serialize's members plus the plane, m_BotSpot crossing as
// one of the sector's line ends (movers.md).
struct SnapMoverDoor
{
	fixed_t	speed, topDist, botDist, oldFloorDist, planeD;
	SDWORD	topWait, topCountdown, botSpot;	// topCountdown 0 unless waiting
	SWORD	lightTag, doorID;
	BYTE	type;
	SBYTE	direction;	// -1 down, 0 waiting, 1 up, 2 doorRaiseIn5Mins's first wait
};

#define SNAPMV_DOOR_BYTES	(4 + 4 + 4 + 4 + 4 + 4 + 4 + 4 + 2 + 2 + 1 + 1)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverDoor(BYTE* p, const SnapMoverDoor& s)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.speed);			n += 4;
	Put32(p + n, (DWORD)s.topDist);		n += 4;
	Put32(p + n, (DWORD)s.botDist);		n += 4;
	Put32(p + n, (DWORD)s.oldFloorDist);	n += 4;
	Put32(p + n, (DWORD)s.planeD);			n += 4;
	Put32(p + n, (DWORD)s.topWait);		n += 4;
	Put32(p + n, (DWORD)s.topCountdown);	n += 4;
	Put32(p + n, (DWORD)s.botSpot);		n += 4;
	Put16(p + n, (WORD)s.lightTag);		n += 2;
	Put16(p + n, (WORD)s.doorID);			n += 2;
	p[n++] = s.type;
	p[n++] = (BYTE)s.direction;
	return n;
}

inline void ReadMoverDoor(const BYTE* p, SnapMoverDoor& s)
{
	unsigned int n = 0;
	s.speed			= ReadFixed32(p + n);	n += 4;
	s.topDist		= ReadFixed32(p + n);	n += 4;
	s.botDist		= ReadFixed32(p + n);	n += 4;
	s.oldFloorDist	= ReadFixed32(p + n);	n += 4;
	s.planeD		= ReadFixed32(p + n);	n += 4;
	s.topWait		= (SDWORD)Read32(p + n);	n += 4;
	s.topCountdown	= (SDWORD)Read32(p + n);	n += 4;
	s.botSpot		= (SDWORD)Read32(p + n);	n += 4;
	s.lightTag		= (SWORD)Read16(p + n);	n += 2;
	s.doorID		= (SWORD)Read16(p + n);	n += 2;
	s.type			= p[n++];
	s.direction		= (SBYTE)p[n++];
}

}} // namespace zx::netsnapshot

// One elevator: DElevator::Serialize less its interpolations, plus both planes,
// which the GONE carries too.
struct SnapMoverElevator
{
	fixed_t	speed, floorDestDist, ceilingDestDist, floorPlaneD, ceilingPlaneD;
	SWORD	elevatorID;
	BYTE	type;
	SBYTE	direction;
};

#define SNAPMV_ELEVATOR_BYTES	(4 + 4 + 4 + 4 + 4 + 2 + 1 + 1)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverElevator(BYTE* p, const SnapMoverElevator& s)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.speed);				n += 4;
	Put32(p + n, (DWORD)s.floorDestDist);		n += 4;
	Put32(p + n, (DWORD)s.ceilingDestDist);	n += 4;
	Put32(p + n, (DWORD)s.floorPlaneD);		n += 4;
	Put32(p + n, (DWORD)s.ceilingPlaneD);		n += 4;
	Put16(p + n, (WORD)s.elevatorID);			n += 2;
	p[n++] = s.type;
	p[n++] = (BYTE)s.direction;
	return n;
}

inline void ReadMoverElevator(const BYTE* p, SnapMoverElevator& s)
{
	unsigned int n = 0;
	s.speed				= ReadFixed32(p + n);	n += 4;
	s.floorDestDist		= ReadFixed32(p + n);	n += 4;
	s.ceilingDestDist	= ReadFixed32(p + n);	n += 4;
	s.floorPlaneD		= ReadFixed32(p + n);	n += 4;
	s.ceilingPlaneD		= ReadFixed32(p + n);	n += 4;
	s.elevatorID		= (SWORD)Read16(p + n);	n += 2;
	s.type				= p[n++];
	s.direction			= (SBYTE)p[n++];
}

}} // namespace zx::netsnapshot

// One pillar: DPillar::Serialize less its interpolations, plus both planes,
// with `blocked` saying which plane stalled (SNAPMV_PLANE_*).
struct SnapMoverPillar
{
	fixed_t	floorSpeed, ceilingSpeed, floorTarget, ceilingTarget;
	fixed_t	floorPlaneD, ceilingPlaneD;
	SWORD	pillarID, crush;
	BYTE	type, hexencrush, blocked;
};

#define SNAPMV_PILLAR_BYTES	(4 + 4 + 4 + 4 + 4 + 4 + 2 + 2 + 1 + 1 + 1)

namespace zx { namespace netsnapshot {

inline unsigned int WriteMoverPillar(BYTE* p, const SnapMoverPillar& s)
{
	unsigned int n = 0;
	Put32(p + n, (DWORD)s.floorSpeed);		n += 4;
	Put32(p + n, (DWORD)s.ceilingSpeed);	n += 4;
	Put32(p + n, (DWORD)s.floorTarget);	n += 4;
	Put32(p + n, (DWORD)s.ceilingTarget);	n += 4;
	Put32(p + n, (DWORD)s.floorPlaneD);	n += 4;
	Put32(p + n, (DWORD)s.ceilingPlaneD);	n += 4;
	Put16(p + n, (WORD)s.pillarID);		n += 2;
	Put16(p + n, (WORD)s.crush);			n += 2;
	p[n++] = s.type;
	p[n++] = s.hexencrush;
	p[n++] = s.blocked;
	return n;
}

inline void ReadMoverPillar(const BYTE* p, SnapMoverPillar& s)
{
	unsigned int n = 0;
	s.floorSpeed	= ReadFixed32(p + n);	n += 4;
	s.ceilingSpeed	= ReadFixed32(p + n);	n += 4;
	s.floorTarget	= ReadFixed32(p + n);	n += 4;
	s.ceilingTarget	= ReadFixed32(p + n);	n += 4;
	s.floorPlaneD	= ReadFixed32(p + n);	n += 4;
	s.ceilingPlaneD	= ReadFixed32(p + n);	n += 4;
	s.pillarID		= (SWORD)Read16(p + n);	n += 2;
	s.crush			= (SWORD)Read16(p + n);	n += 2;
	s.type			= p[n++];
	s.hexencrush	= p[n++];
	s.blocked		= p[n++];
}

}} // namespace zx::netsnapshot

// One polyobject: its StartSpot and angle, then every action on it in creation
// order (override specials run several at once), no entries being the GONE.
#define SNAPPO_ROTATE		0
#define SNAPPO_MOVE			1
#define SNAPPO_MOVETO		2
#define SNAPPO_SLIDE		3	// DPolyDoor, PODOOR_SLIDE
#define SNAPPO_SWING		4	// DPolyDoor, PODOOR_SWING
#define SNAPPO_TYPEMASK		0x07
#define SNAPPO_SPECIAL		0x08	// the action poly->specialdata names
#define SNAPPO_NOINTERP		0x40	// interpolation dropped at creation
#define SNAPPO_BLOCKED		0x80	// stalled on an obstruction

// DPolyAction::Serialize per class, less the interpolation and, for a door,
// DMovePoly's m_Angle, which a door never reads.
struct SnapPolyEntry
{
	BYTE	kind, gen;			// gen names the action, never 0
	int		speed, dist;
	SWORD	angle;				// MOVE: fine angle
	SWORD	direction;			// doors
	fixed_t	xSpeed, ySpeed;		// MOVE, MOVETO, doors
	fixed_t	xTarget, yTarget;	// MOVETO
	int		totalDist, tics, waitTics;	// doors
	BYTE	close;				// doors
};

// In the narrow frame: a wide axis adds a byte to the header's x or y and to
// a MOVETO's target on it (PolyHeaderBytes, PolyEntryBytes).
#define SNAPPO_HEADER_BYTES		(4 + 4 + 4 + 1)
#define SNAPPO_ENTRY_BYTES		(1 + 1 + 4 + 4)
#define SNAPPO_MOVE_BYTES		(SNAPPO_ENTRY_BYTES + 2 + 4 + 4)
#define SNAPPO_MOVETO_BYTES		(SNAPPO_ENTRY_BYTES + 4 + 4 + 4 + 4)
#define SNAPPO_DOOR_BYTES		(SNAPPO_ENTRY_BYTES + 4 + 4 + 2 + 4 + 4 + 4 + 1)
#define SNAPPO_MAXENTRIES		((SNAPMV_BODY_MAX - SNAPPO_HEADER_BYTES) / SNAPPO_ENTRY_BYTES)

struct SnapMoverPoly
{
	fixed_t			x, y;
	angle_t			angle;
	BYTE			count;
	SnapPolyEntry	e[SNAPPO_MAXENTRIES];
};

namespace zx { namespace netsnapshot {

// The header's bytes in frame `f`: x, y, angle and the count.
inline unsigned int PolyHeaderBytes(const SnapFrame& f)
{
	return SNAPPO_HEADER_BYTES + FrameExtra(f, 0) + FrameExtra(f, 1);
}

// One entry's bytes in frame `f`, or 0 for a kind this build does not know.
inline unsigned int PolyEntryBytes(const SnapFrame& f, BYTE kind)
{
	switch (kind & SNAPPO_TYPEMASK)
	{
	case SNAPPO_ROTATE:	return SNAPPO_ENTRY_BYTES;
	case SNAPPO_MOVE:	return SNAPPO_MOVE_BYTES;
	case SNAPPO_MOVETO:	return SNAPPO_MOVETO_BYTES + FrameExtra(f, 0) + FrameExtra(f, 1);
	case SNAPPO_SLIDE:
	case SNAPPO_SWING:	return SNAPPO_DOOR_BYTES;
	default:			return 0;
	}
}

// The body's length in frame `f`, walked, or 0 if it overruns `avail`, names an
// unknown kind or counts past SNAPPO_MAXENTRIES.
inline unsigned int MoverPolyBodyBytes(const SnapFrame& f, const BYTE* p,
	unsigned int avail)
{
	const unsigned int header = PolyHeaderBytes(f);
	if (avail < header)
		return 0;
	const unsigned int count = p[header - 1];
	if (count > SNAPPO_MAXENTRIES)
		return 0;
	unsigned int n = header;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (n >= avail)
			return 0;
		const unsigned int b = PolyEntryBytes(f, p[n]);
		if ((b == 0) || (n + b > avail))
			return 0;
		n += b;
	}
	return n;
}

// The capture keeps this within SNAPMV_BODY_MAX in the widest frame.
inline unsigned int WriteMoverPoly(BYTE* p, const SnapFrame& f,
	const SnapMoverPoly& s)
{
	unsigned int n = 0;
	n += PutFixedIn(p + n, f, 0, s.x);
	n += PutFixedIn(p + n, f, 1, s.y);
	Put32(p + n, (DWORD)s.angle);	n += 4;
	p[n++] = s.count;
	for (unsigned int i = 0; i < s.count; ++i)
	{
		const SnapPolyEntry & e = s.e[i];
		p[n++] = e.kind;
		p[n++] = e.gen;
		Put32(p + n, (DWORD)e.speed);	n += 4;
		Put32(p + n, (DWORD)e.dist);	n += 4;
		switch (e.kind & SNAPPO_TYPEMASK)
		{
		case SNAPPO_MOVE:
			Put16(p + n, (WORD)e.angle);		n += 2;
			Put32(p + n, (DWORD)e.xSpeed);		n += 4;
			Put32(p + n, (DWORD)e.ySpeed);		n += 4;
			break;
		case SNAPPO_MOVETO:
			Put32(p + n, (DWORD)e.xSpeed);		n += 4;
			Put32(p + n, (DWORD)e.ySpeed);		n += 4;
			n += PutFixedIn(p + n, f, 0, e.xTarget);
			n += PutFixedIn(p + n, f, 1, e.yTarget);
			break;
		case SNAPPO_SLIDE:
		case SNAPPO_SWING:
			Put32(p + n, (DWORD)e.xSpeed);		n += 4;
			Put32(p + n, (DWORD)e.ySpeed);		n += 4;
			Put16(p + n, (WORD)e.direction);	n += 2;
			Put32(p + n, (DWORD)e.totalDist);	n += 4;
			Put32(p + n, (DWORD)e.tics);		n += 4;
			Put32(p + n, (DWORD)e.waitTics);	n += 4;
			p[n++] = e.close;
			break;
		default:
			break;
		}
	}
	return n;
}

// False on a body MoverPolyBodyBytes refuses or that disagrees with
// `bodyBytes`, fields a kind does not carry reading as 0.
inline bool ReadMoverPoly(const BYTE* p, const SnapFrame& f,
	unsigned int bodyBytes, SnapMoverPoly& s)
{
	if (MoverPolyBodyBytes(f, p, bodyBytes) != bodyBytes)
		return false;
	unsigned int n = 0;
	s.x		= ReadFixedIn(p + n, f, 0);	n += FixedBytes(f, 0);
	s.y		= ReadFixedIn(p + n, f, 1);	n += FixedBytes(f, 1);
	s.angle	= (angle_t)Read32(p + n);	n += 4;
	s.count	= p[n++];
	for (unsigned int i = 0; i < s.count; ++i)
	{
		SnapPolyEntry & e = s.e[i];
		e = SnapPolyEntry();
		e.kind	= p[n++];
		e.gen	= p[n++];
		e.speed	= (int)Read32(p + n);	n += 4;
		e.dist	= (int)Read32(p + n);	n += 4;
		switch (e.kind & SNAPPO_TYPEMASK)
		{
		case SNAPPO_MOVE:
			e.angle		= (SWORD)Read16(p + n);	n += 2;
			e.xSpeed	= ReadFixed32(p + n);	n += 4;
			e.ySpeed	= ReadFixed32(p + n);	n += 4;
			break;
		case SNAPPO_MOVETO:
			e.xSpeed	= ReadFixed32(p + n);	n += 4;
			e.ySpeed	= ReadFixed32(p + n);	n += 4;
			e.xTarget	= ReadFixedIn(p + n, f, 0);	n += FixedBytes(f, 0);
			e.yTarget	= ReadFixedIn(p + n, f, 1);	n += FixedBytes(f, 1);
			break;
		case SNAPPO_SLIDE:
		case SNAPPO_SWING:
			e.xSpeed	= ReadFixed32(p + n);	n += 4;
			e.ySpeed	= ReadFixed32(p + n);	n += 4;
			e.direction	= (SWORD)Read16(p + n);	n += 2;
			e.totalDist	= (int)Read32(p + n);		n += 4;
			e.tics		= (int)Read32(p + n);		n += 4;
			e.waitTics	= (int)Read32(p + n);		n += 4;
			e.close		= p[n++];
			break;
		default:	// ROTATE carries nothing more; the walk refused the rest
			break;
		}
	}
	return true;
}

// Body bytes for a fixed-shape class and its flags (which pick a shape), or 0
// for a class this build does not know, which the reader refuses.
inline unsigned int MoverBodyBytes(BYTE cls, BYTE flags)
{
	switch (cls)
	{
	case SNAPMV_PLAT:	return SNAPMV_PLAT_BYTES;
	case SNAPMV_CEILING:	return SNAPMV_CEILING_BYTES;
	case SNAPMV_DOOR:	return SNAPMV_DOOR_BYTES;
	case SNAPMV_ELEVATOR:	return SNAPMV_ELEVATOR_BYTES;	// NOFLOOR/NOCEILING: no shape
	case SNAPMV_PILLAR:		return SNAPMV_PILLAR_BYTES;
	case SNAPMV_FLOOR:	return (flags & SNAPMVF_STAIR)
							? SNAPMV_FLOOR_STAIR_BYTES : SNAPMV_FLOOR_BYTES;
	default:			return 0;	// SNAPMV_POLY too: its length is in its body
	}
}

// The body length a reader uses: by class and flags, or walked for a
// polyobject, 0 refusing the record.
inline unsigned int MoverRecordBodyBytes(const SnapFrame& f, BYTE cls, BYTE flags,
	const BYTE* pBody, unsigned int avail)
{
	if (cls == SNAPMV_POLY)
		return MoverPolyBodyBytes(f, pBody, avail);
	return MoverBodyBytes(cls, flags);
}

}} // namespace zx::netsnapshot

// The sector planes a class moves, one list for both ends, tested by
// intersection (0 for a class without a line, which each end refuses).
#define SNAPMV_PLANE_FLOOR		0x01
#define SNAPMV_PLANE_CEILING	0x02
#define SNAPMV_PLANE_BOTH		( SNAPMV_PLANE_FLOOR | SNAPMV_PLANE_CEILING )

namespace zx { namespace netsnapshot {

inline BYTE MoverPlanes(BYTE cls)
{
	switch (cls)
	{
	case SNAPMV_PLAT:
	case SNAPMV_FLOOR:		return SNAPMV_PLANE_FLOOR;
	case SNAPMV_CEILING:
	case SNAPMV_DOOR:		return SNAPMV_PLANE_CEILING;
	case SNAPMV_ELEVATOR:
	case SNAPMV_PILLAR:		return SNAPMV_PLANE_BOTH;
	default:			return 0;
	}
}

// The planes one record speaks for: its class's, less any a server takeover
// narrowed off a GONE.
inline BYTE RecordPlanes(BYTE cls, BYTE flags)
{
	BYTE m = MoverPlanes(cls);
	if (flags & SNAPMVF_NOFLOOR)
		m &= (BYTE)~SNAPMV_PLANE_FLOOR;
	if (flags & SNAPMVF_NOCEILING)
		m &= (BYTE)~SNAPMV_PLANE_CEILING;
	return m;
}

}} // namespace zx::netsnapshot

typedef char snap_assert_mover_body[
	((SNAPMV_PLAT_BYTES <= SNAPMV_BODY_MAX)
	&& (SNAPMV_CEILING_BYTES <= SNAPMV_BODY_MAX)
	&& (SNAPMV_FLOOR_STAIR_BYTES <= SNAPMV_BODY_MAX)
	&& (SNAPMV_DOOR_BYTES <= SNAPMV_BODY_MAX)
	&& (SNAPMV_ELEVATOR_BYTES <= SNAPMV_BODY_MAX)
	&& (SNAPMV_PILLAR_BYTES <= SNAPMV_BODY_MAX)
	&& ((SNAPPO_HEADER_BYTES + 2 + SNAPPO_DOOR_BYTES) <= SNAPMV_BODY_MAX)
	&& (SNAPPO_MAXENTRIES <= 255)
	&& ((SNAPMV_HEADER_MAX + SNAPMV_BODY_MAX) <= SNAP_EVLEN_MAX)) ? 1 : -1];

namespace zx { namespace netsnapshot {

// Writes a mover event's body (mask, length, envelope, body; the caller writes
// the id), taking `bodyBytes` so a body under the wrong class mismatches.
inline unsigned int WriteMoverBody(BYTE* p, BYTE cls, BYTE flags,
	unsigned int index, BYTE gen, const BYTE* pBody, unsigned int bodyBytes,
	unsigned int indexBytes)
{
	p[0] = (BYTE)(SNAPGRP_EVENT | SNAPEV_MOVER);
	unsigned int n = SNAP_EVENT_MASK_BYTES;
	p[n++] = (BYTE)(3 + indexBytes + bodyBytes);
	n += WriteMoverHeader(p + n, cls, flags, index, gen, indexBytes);
	for (unsigned int b = 0; b < bodyBytes; ++b)
		p[n + b] = pBody[b];
	return n + bodyBytes;
}

}} // namespace zx::netsnapshot

// The stream's version, raised for a change of meaning as well as of shape; the
// history is in format.md.
#define ZSNAP_VERSION		55
// The oldest stream this reader decodes (v22 gave APPEAR two widths), raised
// whenever an older stream would be misread rather than skipped.
#define ZSNAP_VERSION_MIN	22
#define ZSNAP_FLAG_ZSTD		( 1 << 0 )
#define ZSNAP_HEADER_SIZE	16		// magic, version, ticrate, flags, reserved
// from v33: three 32-bit origins and three widths; from v35 the mover index's width too
#define ZSNAP_HEADER_FRAME	15
#define ZSNAP_HEADER_FRAME35	16
#define ZSNAP_RECHDR_SIZE	18

namespace zx { namespace netsnapshot {

// The header's size for a file of `version`, so every reader takes it from the
// version rather than assuming the current one.
inline unsigned int ZsnapHeaderBytes(unsigned int version)
{
	if (version >= 35)
		return ZSNAP_HEADER_SIZE + ZSNAP_HEADER_FRAME35;
	return ZSNAP_HEADER_SIZE + ((version >= 33) ? ZSNAP_HEADER_FRAME : 0);
}

}} // namespace zx::netsnapshot

// A ceiling on one record's uncompressed payload, so a hostile file cannot
// drive an absurd allocation.
#define ZSNAP_MAX_RAWSIZE	( 64 * 1024 * 1024 )

// SVC2_SNAPSOUND flags; the channel travels as its low byte, CHAN_LOOP being
// the only higher bit carried.
#define SNAP_SOUND_POINT	0x01	// x, y, z, then the NetID to attach to once known
#define SNAP_SOUND_LOOP		0x02	// CHAN_LOOP (never on a point, as SoundPoint)
#define SNAP_SOUND_VOLUME	0x04	// volume byte follows; else 127
#define SNAP_SOUND_ATTEN	0x08	// attenuation byte follows; else ATTN_INT_NORM
#define SNAP_SOUND_PITCH	0x10	// [Kaori-Chani] pitch Short follows; else -1, the client's own

// SVC2_SNAPCOSMETIC: the map stamp, a count, then each event's flags byte and
// body (format.md).
#define SNAP_COSE_KIND_MASK		0x03
#define SNAP_COSE_COPY			0		// generic; the copy gets NETFL_CLIENTSIDEONLY
#define SNAP_COSE_PLAIN			1		// generic; a plain NetID-0 copy
#define SNAP_COSE_BLOOD			2		// P_SpawnBlood
#define SNAP_COSE_SPLATTER		3		// P_BloodSplatter (P_BloodSplatter2 with SPLATTER2)
#define SNAP_COSE_AGE_SHIFT		2		// tics old within the pump, 0-7
#define SNAP_COSE_AGE_MASK		0x1C
#define SNAP_COSE_STATE			0x20	// generic: state WORD, ancestor depth << 12 | offset
#define SNAP_COSE_BLOODPLAIN	0x20	// blood kinds: a plain NetID-0 copy
#define SNAP_COSE_FINEVEL		0x40	// generic: velocity 3 SHORTs at 1/256; else 3 bytes at 1/4
#define SNAP_COSE_SPLATTER2		0x40	// splatter: P_BloodSplatter2
#define SNAP_COSE_EXTRAS		0x80	// generic: an extras mask byte and its fields

// The longest generic body in the widest frame, every field present (35
// narrow).
#define SNAP_COSE_GENERIC_MAX	( 35 + 3 * (SNAP_FRAME_WIDEST - SNAP_FRAME_NARROW) )
#define SNAP_COSX_TRANSLATION	0x01	// type BYTE, index WORD
#define SNAP_COSX_ALPHA			0x02	// BYTE, 255 = opaque
#define SNAP_COSX_SCALE			0x04	// x, y WORD at 1/256
#define SNAP_COSX_STYLE			0x08	// LONG, FRenderStyle
#define SNAP_COSX_ACTED			0x10	// no field: the state's action ran on the server, whose
										// children and sounds went separately (a released hold)
#define SNAP_COSX_TID			0x20	// [Doruk-Aksoy] LONG, the TID an ACS spawn gave it, which its own states may read

// A cosmetic event's body in engine units, quantized by the writers.
struct SnapCosGeneric
{
	WORD		classId;
	fixed_t		x, y, z;			// whole units on the wire
	angle_t		angle;				// its top byte
	fixed_t		vel[3];				// 1/256 unit under SNAP_COSE_FINEVEL, else 1/4
	int			stateCode;			// -1 none; else ancestor depth << 12 | offset
	int			extras;				// SNAP_COSX_ mask, ACTED included; 0 none
	BYTE		transType;
	WORD		transIndex;
	fixed_t		alpha;				// a byte, 255 opaque
	fixed_t		scaleX, scaleY;		// 1/256
	DWORD		style;
	int			tid;				// [Doruk-Aksoy] under SNAP_COSX_TID
};
struct SnapCosBlood
{
	fixed_t		x, y, z;			// whole units on the wire
	angle_t		dir;				// SNAP_COSE_BLOOD only: its top byte
	int			damage;				// SNAP_COSE_BLOOD only: 0-255
	WORD		originator;
};

// The readers' stream, as BYTESTREAM_s reads: past `end` a read returns -1
// and still advances, so a truncated body is found after it is read (p > end).
struct SnapCosCursor
{
	const BYTE*	p;
	const BYTE*	end;
};

namespace zx { namespace netsnapshot {

inline int CosRead8(SnapCosCursor& c)
{
	const int v = (c.p + 1 <= c.end) ? c.p[0] : -1;
	c.p += 1;
	return v;
}
inline int CosRead16(SnapCosCursor& c)
{
	const int v = (c.p + 2 <= c.end) ? (short)(c.p[0] + (c.p[1] << 8)) : -1;
	c.p += 2;
	return v;
}
inline int CosRead32(SnapCosCursor& c)
{
	const int v = (c.p + 4 <= c.end) ? (int)((DWORD)c.p[0] | ((DWORD)c.p[1] << 8)
		| ((DWORD)c.p[2] << 16) | ((DWORD)c.p[3] << 24)) : -1;
	c.p += 4;
	return v;
}
// A position on axis k in whole units, relative to the frame's origin on the
// wire, -1 relative read past the end as CosRead16 reads.
inline int CosReadPos(SnapCosCursor& c, const SnapFrame& f, unsigned int k)
{
	const unsigned int w = PosBytes(f, k);
	const SDWORD rel = (c.p + w <= c.end) ? (SDWORD)ReadSigned(c.p, w) : -1;
	c.p += w;
	return PosAbs(f, k, rel);
}
// [Kaori-Chani] Clamps in 64-bit, so a 48.16 value meets the wire's range without truncating on
// the way in.
inline long long CosClamp(long long in, long long lo, long long hi)
{
	return (in <= lo) ? lo : (in >= hi) ? hi : in;
}

// Writes a generic event of kind SNAP_COSE_COPY or SNAP_COSE_PLAIN, flags byte
// first with no age (the pump adds it), in at most SNAP_COSE_GENERIC_MAX bytes;
// bBig and bSmall say why the velocity went fine, for the census.
inline unsigned int CosWriteGeneric(BYTE* pOut, const SnapFrame& f, BYTE kind,
	const SnapCosGeneric& g, bool& bBig, bool& bSmall)
{
	BYTE* p = pOut;
	BYTE* const pFlags = p++;
	BYTE flags = kind;
	Put16(p, g.classId);						p += 2;
	p += PutPosIn(p, f, 0, FloorPosIn(f, 0, g.x));
	p += PutPosIn(p, f, 1, FloorPosIn(f, 1, g.y));
	p += PutPosIn(p, f, 2, FloorPosIn(f, 2, g.z));
	*p++ = (BYTE)(g.angle >> 24);

	// 1/4 unit a tic fits +-32; slow smoke and anything faster take 1/256.
	bBig = false;
	bSmall = false;
	for (unsigned int k = 0; k < 3; ++k)
	{
		const fixed_t a = abs(g.vel[k]);
		if (a > 32 * FRACUNIT)
			bBig = true;
		else if ((a != 0) && (a < FRACUNIT))
			bSmall = true;
	}
	if (bBig || bSmall)
	{
		flags |= SNAP_COSE_FINEVEL;
		for (unsigned int k = 0; k < 3; ++k)
		{
			Put16(p, (WORD)CosClamp((long long)(g.vel[k] >> 8), -32768, 32767));
			p += 2;
		}
	}
	else
	{
		for (unsigned int k = 0; k < 3; ++k)
		{
			// [Kaori-Chani] Rounded from the floor and the fraction, as QuantPosIn is.
			const long long rv = (long long)g.vel[k];
			*p++ = (BYTE)(signed char)CosClamp((rv >> 14)
				+ (((rv & 0x3FFF) >= 0x2000) ? 1 : 0), -127, 127);
		}
	}

	if (g.stateCode >= 0)
	{
		flags |= SNAP_COSE_STATE;
		Put16(p, (WORD)g.stateCode);			p += 2;
	}

	if (g.extras != 0)
	{
		flags |= SNAP_COSE_EXTRAS;
		*p++ = (BYTE)g.extras;
		if (g.extras & SNAP_COSX_TRANSLATION)
		{
			*p++ = g.transType;
			Put16(p, g.transIndex);			p += 2;
		}
		if (g.extras & SNAP_COSX_ALPHA)
		{
			// Clamped first: past 128.0 the multiply would overflow.
			const long long alpha = CosClamp((long long)g.alpha, 0, (long long)FRACUNIT);
			*p++ = (BYTE)((alpha * 255 + (long long)FRACUNIT / 2) / (long long)FRACUNIT);
		}
		if (g.extras & SNAP_COSX_SCALE)
		{
			Put16(p, (WORD)CosClamp((long long)(g.scaleX >> 8), 0, 65535));	p += 2;
			Put16(p, (WORD)CosClamp((long long)(g.scaleY >> 8), 0, 65535));	p += 2;
		}
		if (g.extras & SNAP_COSX_STYLE)
		{
			Put32(p, g.style);					p += 4;
		}
		if (g.extras & SNAP_COSX_TID)
		{
			Put32(p, (DWORD)g.tid);				p += 4;
		}
	}
	*pFlags = flags;
	return (unsigned int)(p - pOut);
}

// [Kaori-Chani] A signed field scaled up by a 64-bit multiply, since a negative value shifted left
// is undefined and the 32-bit reinterpret would zero-extend it into 48.16.
inline fixed_t CosScale(int v, int shift)
{
	return (fixed_t)((long long)v * (1LL << shift));
}

// Reads the generic body after its flags byte, every extras field read when the
// mask was read past the end (-1), as the stream would.
inline void CosReadGeneric(SnapCosCursor& c, const SnapFrame& f, int flags,
	SnapCosGeneric& g)
{
	g.classId = (WORD)CosRead16(c);
	g.x = CosScale(CosReadPos(c, f, 0), FRACBITS);
	g.y = CosScale(CosReadPos(c, f, 1), FRACBITS);
	g.z = CosScale(CosReadPos(c, f, 2), FRACBITS);
	g.angle = (angle_t)CosRead8(c) << 24;
	for (unsigned int k = 0; k < 3; ++k)
		g.vel[k] = (flags & SNAP_COSE_FINEVEL) ? CosScale(CosRead16(c), 8)
			: CosScale((signed char)CosRead8(c), 14);
	g.stateCode = (flags & SNAP_COSE_STATE) ? (WORD)CosRead16(c) : -1;
	g.extras = 0;
	g.transType = 0;
	g.transIndex = 0;
	g.alpha = 0;
	g.scaleX = g.scaleY = 0;
	g.style = 0;
	g.tid = 0;
	if (flags & SNAP_COSE_EXTRAS)
	{
		g.extras = CosRead8(c);
		if (g.extras & SNAP_COSX_TRANSLATION)
		{
			g.transType = (BYTE)CosRead8(c);
			g.transIndex = (WORD)CosRead16(c);
		}
		if (g.extras & SNAP_COSX_ALPHA)
			g.alpha = (CosRead8(c) * FRACUNIT + 127) / 255;
		if (g.extras & SNAP_COSX_SCALE)
		{
			g.scaleX = (WORD)CosRead16(c) << 8;
			g.scaleY = (WORD)CosRead16(c) << 8;
		}
		if (g.extras & SNAP_COSX_STYLE)
			g.style = (DWORD)CosRead32(c);
		if (g.extras & SNAP_COSX_TID)
			g.tid = CosRead32(c);
	}
}

// Writes a blood or splatter event, its flags byte (the kind,
// SNAP_COSE_BLOODPLAIN, SNAP_COSE_SPLATTER2) first, with a direction and damage
// for SNAP_COSE_BLOOD only.
inline unsigned int CosWriteBlood(BYTE* pOut, const SnapFrame& f, BYTE flags,
	const SnapCosBlood& b)
{
	BYTE* p = pOut;
	*p++ = flags;
	p += PutPosIn(p, f, 0, FloorPosIn(f, 0, b.x));
	p += PutPosIn(p, f, 1, FloorPosIn(f, 1, b.y));
	p += PutPosIn(p, f, 2, FloorPosIn(f, 2, b.z));
	if ((flags & SNAP_COSE_KIND_MASK) == SNAP_COSE_BLOOD)
	{
		*p++ = (BYTE)(b.dir >> 24);
		*p++ = (BYTE)CosClamp(b.damage, 0, 255);
	}
	Put16(p, b.originator);					p += 2;
	return (unsigned int)(p - pOut);
}

inline void CosReadBlood(SnapCosCursor& c, const SnapFrame& f, int flags,
	SnapCosBlood& b)
{
	b.x = CosScale(CosReadPos(c, f, 0), FRACBITS);
	b.y = CosScale(CosReadPos(c, f, 1), FRACBITS);
	b.z = CosScale(CosReadPos(c, f, 2), FRACBITS);
	b.dir = 0;
	b.damage = 0;
	if ((flags & SNAP_COSE_KIND_MASK) == SNAP_COSE_BLOOD)
	{
		b.dir = (angle_t)CosRead8(c) << 24;
		b.damage = CosRead8(c);
	}
	b.originator = (WORD)CosRead16(c);
}

}} // namespace zx::netsnapshot

// Sound-table answer on CLC_SNAPSHOTACK: answered, match, and the stamp's low 6
// bits, harmless when repeated since the client sends 0 until it has the table.
#define SNAP_SOUNDIDS_ANSWERED	0x80
#define SNAP_SOUNDIDS_MATCH		0x40
#define SNAP_SOUNDIDS_STAMP		0x3F

#endif // ZX_NETSNAPSHOT_FORMAT_H
