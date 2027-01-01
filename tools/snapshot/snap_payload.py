#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Kaori Ishida
"""snap_payload.py - the entity-record walk, shared by both offline readers.

.zsnap and .csnap differ only in framing: the payload inside them is the same
stream of entity records. csnap2.py and zsnap_info.py both call walk() here,
so the record layout has one Python copy, and `--verify` checks this file's
constants against format.h.

A record is:

    id | mask | [second mask byte, from v36 when the first's bit 5 is set] |
    [classId, when ENTER] | [target NetID, when the classId's top bit is set] |
    group fields per mask

where `id` is a varint gap from the previous record's id in the same payload,
and the first record of a payload carries a raw 16-bit id instead. A payload
is one datagram, so the base restarts at every chunk, which is what lets a
chunk be decoded without the chunk before it.
"""

DELTA, FRAME, RESET, MIRROR, MAP = 1, 2, 3, 4, 5

G_POS, G_ANG, G_POSZ, G_APPEAR, G_VELMISC, G_EXT, G_EVENT, G_RENDER = (
    1, 2, 4, 8, 16, 32, 64, 128)
# [Kaori-Chani] The second mask byte's bits as the mask's 8 to 15, from v36 (WIRE_MASKEXT);
# before it G_EXT's bit was ENTER itself.
G_ENTER, G_HEALTH, G_TID, G_FLAGS, G_SIZE = 1 << 8, 1 << 9, 1 << 10, 1 << 11, 1 << 13
G_FLOORCLIP = 1 << 12
# [Kaori-Chani] A monster's target, the second byte's bit 7, from v40: a net id after FLOORCLIP.
G_TARGET = 1 << 15
# [Kaori-Chani] From v41 the second byte's bit 6 announces a third byte, the mask's bits 16 to 23.
G_EXT2 = 1 << 14
# [Kaori-Chani] Not a group: an enter's velocity remainders follow its shooter, only with VELMISC.
# [Kaori-Chani] The third byte's bit 0 from v41, and the second byte's bit 6 before it.
G_EXACTVEL = 1 << 16
# [Kaori-Chani] A pulse's or stealth fade's anchor, the third byte's bit 1, from v41, after TARGET.
G_FADE = 1 << 17
# [Kaori-Chani] An enter's spawn age, the third byte's bit 2, from v42: a byte after its remainders.
G_SPAWNAGE = 1 << 18
# [Kaori-Chani] A dying actor's chain head, the third byte's bit 3, from v45: after an enter's
# bytes, only with APPEAR.
G_HEAD = 1 << 19
# [Doruk-Aksoy] An actor index, the third byte's bit 4, from v50: after FADE, in HEALTH's form.
G_FUAINDEX = 1 << 20
# [Doruk-Aksoy] An actor's synced data keys, the third byte's bit 5, from v51: after every other group.
G_SYNCKEYS = 1 << 21
# [Kaori-Chani] A missile's flight from its muzzle, the third byte's bit 6, from v52: after an
# enter's spawn age, only with EXACTVEL.
G_FLIGHT = 1 << 22
# [Doruk-Aksoy] An APPEAR's phase and carry, the third byte's bit 7, from v54: two bytes after the head.
G_SUBTIC = 1 << 23
EXT_KNOWN = (G_ENTER | G_HEALTH | G_TID | G_FLAGS | G_SIZE | G_FLOORCLIP | G_EXT2
             | G_TARGET)
EXT2_KNOWN = (G_EXACTVEL | G_FADE | G_SPAWNAGE | G_HEAD | G_FUAINDEX | G_SYNCKEYS
              | G_FLIGHT | G_SUBTIC)
GROUPMASK = (G_POS | G_POSZ | G_ANG | G_VELMISC | G_APPEAR | G_RENDER | G_HEALTH | G_TID
             | G_FLAGS | G_SIZE | G_FLOORCLIP | G_TARGET | G_FADE | G_FUAINDEX
             | G_SYNCKEYS)

# The fixed groups' widths; APPEAR is 2 bytes, or 4 with its first byte's top
# bit set.
GB = {G_POS: 4, G_POSZ: 2, G_ANG: 3, G_VELMISC: 9, G_RENDER: 4}
APPEAR_NARROW = 2
APPEAR_WIDE = 4
APPEAR_WIDE_FLAG = 0x80
# [Kaori-Chani] HEALTH, after RENDER, is 2 bytes, or 4 with its first byte's low bit set.
HEALTH_NARROW = 2
HEALTH_WIDE = 4
HEALTH_WIDE_FLAG = 0x01
# [Kaori-Chani] TID, after HEALTH from v37, in the same form.
TID_NARROW = 2
TID_WIDE = 4
TID_WIDE_FLAG = 0x01
# [Kaori-Chani] FLAGS, after TID from v38: a 2-byte word mask, then 4 bytes for each bit it sets.
FLAGS_MASK = 2
FLAGS_WORD = 4
FLAGWORDS = 14
# [Kaori-Chani] SIZE, after FLAGS within v38: radius then height, a signed word each.
SIZE_BYTES = 4
# [Kaori-Chani] FLOORCLIP, after SIZE within v38: one signed word.
FLOORCLIP_BYTES = 2
# [Kaori-Chani] TARGET, after FLOORCLIP from v40: one net id.
TARGET_BYTES = 2
# [Kaori-Chani] FADE, after TARGET from v41: kind and direction, a server tic and a 16.16 alpha.
FADE_BYTES = 9
# [Doruk-Aksoy] FUAINDEX, after FADE from v50, 2 bytes or 4 with its first byte's low bit set.
FUAINDEX_NARROW = 2
FUAINDEX_WIDE = 4
FUAINDEX_WIDE_FLAG = 0x01
# [Doruk-Aksoy] SYNCKEYS, last, from v51: a byte of the keys set, one of those not zero, then 4 bytes for each of these.
SYNCKEYS_MASKS = 2
SYNCKEYS_VALUE = 4

EVBYTES_BRANCH = 11
EVBYTES_PSPRITE = 8
EVBYTES_LOCAL = 31
EVBYTES_BRANCHAGED = 12
EVBYTES_BRANCHHEAD = 15
EVBYTES_BRANCHDIED = 15
EVBYTES_BRANCHWAY = 17
EVBYTES_PSPRITEHELD = 9
EVBYTES_PSPRITEJUMPED = 10
EVBYTES = {0: EVBYTES_BRANCH, 1: EVBYTES_PSPRITE, 2: EVBYTES_LOCAL, 3: EVBYTES_BRANCHAGED,
           4: EVBYTES_BRANCHHEAD, 5: EVBYTES_PSPRITEHELD, 6: EVBYTES_PSPRITEJUMPED,
           7: EVBYTES_BRANCHDIED, 8: EVBYTES_BRANCHWAY}
# The positioned event types, which take a byte more an axis on a wide one; a late branch
# carries its age after its tic (v43).
# [Kaori-Chani] One past its chain's head carries the head's qstate and age last (v45).
# [Kaori-Chani] A death's carries the same, its head age 0 for no head (v52).
# [Doruk-Aksoy] And one that tells the Death's way its turns after that (v53).
EV_BRANCH, EV_LOCAL, EV_BRANCHAGED, EV_BRANCHHEAD, EV_BRANCHDIED, EV_BRANCHWAY = 0, 2, 3, 4, 7, 8
EV_BRANCHES = (EV_BRANCH, EV_BRANCHAGED, EV_BRANCHHEAD, EV_BRANCHDIED, EV_BRANCHWAY)

# The map's position frame (format.h), whose wide axis adds a byte to each
# position on it; the tables above are the narrow frame's.
FRAME_NARROW = 2
FRAME_WIDE = 3

# A mover record's sector index: two bytes up to 65,535 sectors and four above, taken per
# map and carried in the join and in both recordings (format.h's SNAPMV_INDEX_*).
MV_INDEX_NARROW = 2
MV_INDEX_WIDE = 4


class Frame(object):
    __slots__ = ('origin', 'width', 'index_bytes')

    def __init__(self, origin=(0, 0, 0), width=(FRAME_NARROW,) * 3, index_bytes=MV_INDEX_NARROW):
        self.origin = tuple(origin)
        self.width = tuple(width)
        self.index_bytes = index_bytes

    def extra(self, k):
        """Bytes axis k adds to a field over its narrow form."""
        return self.width[k] - FRAME_NARROW

    def wide(self):
        return any(w != FRAME_NARROW for w in self.width)


NARROW = Frame()


def frame_width_known(width):
    return width in (FRAME_NARROW, FRAME_WIDE)


def read_signed(buf, off, n):
    """A little-endian signed value of n bytes, as ReadSigned."""
    return int.from_bytes(bytes(buf[off:off + n]), 'little', signed=True)


def event_bytes(et, frame=NARROW):
    """A fixed-length type's payload bytes in `frame`, or None if unknown."""
    if et not in EVBYTES:
        return None
    extra = (sum(frame.extra(k) for k in range(3))
             if et in EV_BRANCHES + (EV_LOCAL,) else 0)
    return EVBYTES[et] + extra

# Event types 0-15 are fixed length; 16-31 carry a length byte, so a reader can
# skip one it does not know (docs/net-snapshot/tools.md).
EV_SELFDESC = 0x10

# Self-describing types this decoder can interpret beyond skipping them.
EV_MOVER = EV_SELFDESC | 0

# Mover envelope: class, flags, index and generation, then a body whose length
# comes from the class, never the length byte (docs/net-snapshot/tools.md).
MV_HEADER_BYTES = 5
MV_BODY_MAX = 128
MV_PLAT = 0
MV_PLAT_BYTES = 29
MV_FLOOR = 1
MV_FLOOR_BYTES = 19
MV_FLOOR_STAIR_BYTES = 43
MV_ELEVATOR = 2
MV_ELEVATOR_BYTES = 24
MV_PILLAR = 3
MV_PILLAR_BYTES = 31
MV_CEILING = 4
MV_CEILING_BYTES = 35
MV_DOOR = 5
MV_DOOR_BYTES = 38
# [Kaori-Chani] Declared by the header and never written: an animated door is replicated by its
# effects, so no body has a shape here (format.h's MoverClassTracked excludes it).
MV_ANIMDOOR = 6
MV_NOBODY = (MV_ANIMDOOR,)
# One record per polyobject, every action on it, walked by mover_poly_body_bytes.
MV_POLY = 7
PO_HEADER_BYTES = 13
PO_ENTRY_BYTES = 10
PO_MOVE_BYTES = 20
PO_MOVETO_BYTES = 26
PO_DOOR_BYTES = 33
PO_TYPEMASK = 0x07
PO_SPECIAL = 0x08
PO_NOINTERP = 0x40
PO_BLOCKED = 0x80
PO_TYPENAME = ('rotate', 'move', 'moveto', 'slide', 'swing')
PO_TYPEBYTES = (PO_ENTRY_BYTES, PO_MOVE_BYTES, PO_MOVETO_BYTES, PO_DOOR_BYTES,
                PO_DOOR_BYTES)
PO_MAXENTRIES = (MV_BODY_MAX - PO_HEADER_BYTES) // PO_ENTRY_BYTES
MVF_STAIR = 0x10
# GONE only, two-plane classes: the record no longer speaks for that plane.
MVF_NOFLOOR = 0x20
MVF_NOCEILING = 0x40
MV_CLSNAME = {MV_PLAT: 'plat', MV_FLOOR: 'floor', MV_ELEVATOR: 'elevator',
              MV_PILLAR: 'pillar', MV_CEILING: 'ceiling', MV_DOOR: 'door',
              MV_ANIMDOOR: 'animdoor', MV_POLY: 'poly'}


def mover_body_bytes(cls, flags):
    """Body width for a class and its flags, or None for one this decoder does
    not know."""
    if cls == MV_PLAT:
        return MV_PLAT_BYTES
    if cls == MV_CEILING:
        return MV_CEILING_BYTES
    if cls == MV_DOOR:
        return MV_DOOR_BYTES
    if cls == MV_ELEVATOR:
        return MV_ELEVATOR_BYTES   # NOFLOOR/NOCEILING change no shape
    if cls == MV_PILLAR:
        return MV_PILLAR_BYTES
    if cls == MV_FLOOR:
        return MV_FLOOR_STAIR_BYTES if (flags & MVF_STAIR) else MV_FLOOR_BYTES
    return None

MVF_BLOCKED = 0x01
MVF_GONE = 0x02
MVF_UPDATE = 0x04
# The old polyobject form's bit, which mover_header refuses.
MVF_POLY_RETIRED = 0x08

IDGAP_MAXBYTES = 3
REC_IDBYTES_RAW = 2

# The wire version these tables describe, which both readers require.
WIRE_VERSION = 55
# [Kaori-Chani] The first wire version whose mask may take a second byte.
WIRE_MASKEXT = 36
# [Kaori-Chani] The first wire version whose second mask byte may carry TARGET.
WIRE_TARGET = 40
# [Kaori-Chani] The first wire version whose second mask byte's bit 6 announces a third byte.
WIRE_MASKEXT2 = 41
# [Kaori-Chani] The first wire version whose third mask byte may carry G_HEAD.
WIRE_HEAD = 45
# [Doruk-Aksoy] The first wire version whose third mask byte may carry G_FUAINDEX.
WIRE_FUAINDEX = 50
# [Doruk-Aksoy] The first wire version whose third mask byte may carry G_SYNCKEYS.
WIRE_SYNCKEYS = 51
# [Kaori-Chani] The first wire version whose third mask byte may carry G_FLIGHT.
WIRE_FLIGHT = 52
# [Doruk-Aksoy] The first wire version whose chain head may tell a Death's way.
WIRE_WAY = 53
# [Doruk-Aksoy] The first wire version whose third mask byte may carry G_SUBTIC.
WIRE_SUBTIC = 54
# [Kaori-Chani] The first wire version whose enters and TARGET put a generation after each net id.
WIRE_GEN = 46
GEN_BYTES = 1
# The versions whose payloads these tables read: v33 changed only the .zsnap
# header, so a v32 payload is v33's, v34's is v33's in a narrow frame, and v35's is v34's
# in a map of 65,535 sectors or fewer, which is every map these readers have seen; v36 reads its
# own mask's second byte, and an older payload has none; v37 adds TID and v38 FLAGS, SIZE and
# FLOORCLIP, which no older one sets.
# [Kaori-Chani] v39 lets a self-describing length of 255 say two bytes of length follow, which no
# older payload wrote, and v40 adds TARGET, which no older one sets.
# [Kaori-Chani] v41 moves EXACTVEL to a third byte, read as an older payload's bit 6 is.
# [Kaori-Chani] v42 adds a wide APPEAR's age, in bits a v41 writer left clear, and SPAWNAGE.
# [Kaori-Chani] v43 adds a late branch's own event type, which no older writer sends.
# [Kaori-Chani] v44 counts an enter's spawn age from its spawn's own tic, in v43's layout.
# [Kaori-Chani] v45 adds a dying actor's chain head, a mask bit and an event type, unset before.
# [Kaori-Chani] v46 puts an occupant's generation after each net id an enter or TARGET carries.
# [Kaori-Chani] v48 adds the level's freeze, a self-describing event type.
# [Kaori-Chani] v49 adds a psprite record with an attack button down, and one of a player whose
# weapon has jumped, an event type each.
# [Doruk-Aksoy] v50 adds an actor index, a mask bit no older writer sets.
# [Doruk-Aksoy] v51 adds the synced keys, a mask bit no older writer sets.
# [Kaori-Chani] v52 adds a missile's flight, a mask bit no older writer sets, and a death's own
# event type.
# [Doruk-Aksoy] v53 adds a Death's turns to a chain head, by an age bit and an event type no older
# writer sets.
# [Doruk-Aksoy] v54 adds an APPEAR's phase and carry, a mask bit no older writer sets, and props' sub-tic values, skipped by the props' length.
# [MGOOOOOO] v55 adds the cut of a missile's first stay to its flight's tics, how far on it ended to an end's chain head, and props' hidden-from id, skipped by the props' length: bits no older writer sets.
WIRE_READABLE = (32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
                 48, 49, 50, 51, 52, 53, 54, 55)
# [Kaori-Chani] The length byte that says two bytes of length follow, from v39.
EVLEN_WIDE = 255


def csnap_wire(ver):
    """The wire version of a .csnap's payloads, which carry none of their own, as
    CsnapStreamVersion in record.h gives it."""
    if ver >= 39:
        return 55
    if ver >= 38:
        return 54
    if ver >= 37:
        return 53
    if ver >= 36:
        return 52
    if ver >= 35:
        return 51
    if ver >= 34:
        return 50
    if ver >= 33:
        return 49
    if ver >= 32:
        return 48
    if ver >= 31:
        return 47
    if ver >= 30:
        return 46
    if ver >= 29:
        return 45
    if ver >= 28:
        return 44
    if ver >= 27:
        return 43
    if ver >= 26:
        return 42
    if ver >= 25:
        return 41
    if ver >= 24:
        return 40
    if ver >= 23:
        return 39
    if ver >= 22:
        return 38
    if ver >= 21:
        return 37
    return 36 if ver >= 20 else (35 if ver >= 15 else 28)

# An enter's classId bit for a 2-byte target NetID, masked off the class.
CLASS_TARGET = 0x8000
CLASS_MASK = 0x7FFF
# [Kaori-Chani] An enter's three signed velocity remainders, after the shooter, within v38.
ENTER_VELFRAC_BYTES = 6
# [Kaori-Chani] An enter's spawn age, after its remainders, from v42.
ENTER_SPAWNAGE_BYTES = 1
# [Kaori-Chani] A missile's flight, three words and the tics, after its spawn age, from v52.
ENTER_FLIGHT_BYTES = 7
# [Kaori-Chani] A record's chain head, a qstate word and an age byte, after an enter's bytes, v45.
RECORD_HEAD_BYTES = 3
# [Doruk-Aksoy] The age byte's bit for a Death's way, and the turns' bytes after it, v53.
HEAD_WAY = 0x80
RECORD_WAY_BYTES = 2
# [Doruk-Aksoy] An APPEAR's phase and carry, after the head, from v54.
RECORD_SUBTIC_BYTES = 2


def mover_header(body, frame=NARROW):
    """(cls, flags, index, gen, body_bytes) from a SNAPEV_MOVER payload past its
    length byte, as walk() hands it, in the map's `frame`; None for a class this
    decoder does not know or a length that does not match it. The index is the frame's
    width, two bytes or four, and the generation follows it."""
    ix = getattr(frame, "index_bytes", MV_INDEX_NARROW)
    hdr = 3 + ix
    if len(body) < hdr:
        return None
    cls = body[0]
    flags = body[1]
    if flags & MVF_POLY_RETIRED:
        return None
    index = int.from_bytes(bytes(body[2:2 + ix]), "little")
    gen = body[2 + ix]
    if cls == MV_POLY:
        want = mover_poly_body_bytes(body[hdr:], frame)
    else:
        want = mover_body_bytes(cls, flags)
    if want is None or (hdr + want) != len(body):
        return None
    return (cls, flags, index, gen, body[hdr:])


def mover_plat(body):
    """The plat body as a dict. `body` is what mover_header returned."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    return dict(speed=s32(0), low=s32(4), high=s32(8), planeD=s32(12),
                wait=s16(16), count=s16(18), tag=s16(20), platID=s16(22),
                crush=s16(24), status=body[26], oldStatus=body[27],
                type=body[28])


def mover_ceiling(body):
    """The ceiling body as a dict, planeD the ceiling plane. `body` is what
    mover_header returned."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    def s8(o):
        return body[o] - 256 if body[o] & 0x80 else body[o]
    return dict(speed=s32(0), speed1=s32(4), speed2=s32(8), bottom=s32(12),
                top=s32(16), planeD=s32(20), tag=s16(24), ceilingID=s16(26),
                crush=s16(28), type=body[30], silent=body[31],
                hexencrush=body[32], direction=s8(33), oldDirection=s8(34))


def mover_door(body):
    """The door body as a dict. planeD is the CEILING plane; botSpot is an end
    of one of the sector's lines, line slot * 2, plus 1 for v2, or -1 for
    none. topCountdown is 0 outside directions 0 and 2."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    def s8(o):
        return body[o] - 256 if body[o] & 0x80 else body[o]
    return dict(speed=s32(0), topDist=s32(4), botDist=s32(8),
                oldFloorDist=s32(12), planeD=s32(16), topWait=s32(20),
                topCountdown=s32(24), botSpot=s32(28), lightTag=s16(32),
                doorID=s16(34), type=body[36], direction=s8(37))


def mover_elevator(body):
    """The elevator body as a dict: both planes, since it drives both."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    def s8(o):
        return body[o] - 256 if body[o] & 0x80 else body[o]
    return dict(speed=s32(0), floorDestDist=s32(4), ceilingDestDist=s32(8),
                floorPlaneD=s32(12), ceilingPlaneD=s32(16), elevatorID=s16(20),
                type=body[22], direction=s8(23))


def mover_pillar(body):
    """The pillar body as a dict. `blocked` is a plane mask (1 floor, 2
    ceiling): its planes stall independently."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    return dict(floorSpeed=s32(0), ceilingSpeed=s32(4), floorTarget=s32(8),
                ceilingTarget=s32(12), floorPlaneD=s32(16), ceilingPlaneD=s32(20),
                pillarID=s16(24), crush=s16(26), type=body[28],
                hexencrush=body[29], blocked=body[30])


def mover_floor(body, flags):
    """The floor body as a dict. The six stair fields are present only under
    SNAPMVF_STAIR, and are reported as None otherwise rather than as zero - the
    wire did not carry them."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    def s8(o):
        return body[o] - 256 if body[o] & 0x80 else body[o]
    d = dict(speed=s32(0), destDist=s32(4), planeD=s32(8), floorID=s16(12),
             crush=s16(14), type=body[16], hexencrush=body[17],
             direction=s8(18))
    names = ('orgDist', 'resetCount', 'delay', 'pauseTime', 'stepTime',
             'perStepTime')
    for i, nm in enumerate(names):
        d[nm] = s32(19 + i * 4) if (flags & MVF_STAIR) else None
    return d


def po_header_bytes(frame=NARROW):
    """A polyobject body's header in `frame`: x, y, angle and the count."""
    return PO_HEADER_BYTES + frame.extra(0) + frame.extra(1)


def po_entry_bytes(t, frame=NARROW):
    """One entry's bytes in `frame` by its type, or None for one unknown."""
    if t >= len(PO_TYPEBYTES):
        return None
    return PO_TYPEBYTES[t] + ((frame.extra(0) + frame.extra(1)) if t == 2 else 0)


def mover_poly_body_bytes(body, frame=NARROW):
    """A polyobject body's walked length in `frame`, or None if it overruns,
    names an unknown kind or counts past PO_MAXENTRIES. As
    MoverPolyBodyBytes."""
    hdr = po_header_bytes(frame)
    if len(body) < hdr:
        return None
    count = body[hdr - 1]
    if count > PO_MAXENTRIES:
        return None
    n = hdr
    for _ in range(count):
        if n >= len(body):
            return None
        b = po_entry_bytes(body[n] & PO_TYPEMASK, frame)
        if b is None or n + b > len(body):
            return None
        n += b
    return n


def mover_poly(body, frame=NARROW):
    """The polyobject body as a dict: x, y, angle and a list of entries, each
    with its type name and only the fields its kind carries. Positions are
    absolute 16.16, the frame's origin added back."""
    def u32(o):
        return body[o] | (body[o+1] << 8) | (body[o+2] << 16) | (body[o+3] << 24)
    def s32(o):
        v = u32(o)
        return v - (1 << 32) if v & 0x80000000 else v
    def s16(o):
        v = body[o] | (body[o+1] << 8)
        return v - (1 << 16) if v & 0x8000 else v
    def fixed(o, k):
        return read_signed(body, o, frame.width[k] + 2) + (frame.origin[k] << 16)
    xb, yb = frame.width[0] + 2, frame.width[1] + 2
    d = dict(x=fixed(0, 0), y=fixed(xb, 1), angle=u32(xb + yb), entries=[])
    n = po_header_bytes(frame)
    for _ in range(body[n - 1]):
        k = body[n]
        t = k & PO_TYPEMASK
        e = dict(type=PO_TYPENAME[t], special=bool(k & PO_SPECIAL),
                 nointerp=bool(k & PO_NOINTERP), blocked=bool(k & PO_BLOCKED),
                 gen=body[n+1], speed=s32(n+2), dist=s32(n+6))
        o = n + PO_ENTRY_BYTES
        if t == 1:
            e.update(angle=s16(o), xSpeed=s32(o+2), ySpeed=s32(o+6))
        elif t == 2:
            e.update(xSpeed=s32(o), ySpeed=s32(o+4), xTarget=fixed(o+8, 0),
                     yTarget=fixed(o+8+xb, 1))
        elif t in (3, 4):
            e.update(xSpeed=s32(o), ySpeed=s32(o+4), direction=s16(o+8),
                     totalDist=s32(o+10), tics=s32(o+14), waitTics=s32(o+18),
                     close=body[o+22])
        d['entries'].append(e)
        n += po_entry_bytes(t, frame)
    return d


def group_bytes_before_appear(mask, frame=NARROW):
    """Bytes ahead of APPEAR, from the mask and the frame alone, as APPEAR
    follows POS, POSZ, ANG and VELMISC."""
    n = sum(b for g, b in GB.items()
            if (mask & g) and g in (G_POS, G_POSZ, G_ANG, G_VELMISC))
    if mask & G_POS:
        n += frame.extra(0) + frame.extra(1)
    if mask & G_POSZ:
        n += frame.extra(2)
    return n


def decode_pos(mask, body, frame=NARROW):
    """(x, y, z) in absolute whole units from a record's groups, each None
    where its group is absent. POSZ follows POS, or leads when POS is absent."""
    x = y = z = None
    o = 0
    if mask & G_POS:
        x = read_signed(body, o, frame.width[0]) + frame.origin[0]
        o += frame.width[0]
        y = read_signed(body, o, frame.width[1]) + frame.origin[1]
        o += frame.width[1]
    if mask & G_POSZ:
        z = read_signed(body, o, frame.width[2]) + frame.origin[2]
    return x, y, z


def ext2_known(wire):
    """The third mask byte's bits a payload of this wire version may set, as ReadRecordMask has them."""
    known = EXT2_KNOWN
    if wire < WIRE_HEAD:
        known &= ~G_HEAD
    if wire < WIRE_FUAINDEX:
        known &= ~G_FUAINDEX
    if wire < WIRE_SYNCKEYS:
        known &= ~G_SYNCKEYS
    if wire < WIRE_FLIGHT:
        known &= ~G_FLIGHT
    if wire < WIRE_SUBTIC:
        known &= ~G_SUBTIC
    return known


def group_bytes(mask, buf=None, off=0, end=0, frame=NARROW, wire=WIRE_VERSION):
    """Bytes the groups occupy, or None if APPEAR's, HEALTH's, TID's or FUAINDEX's flag byte,
    or FLAGS' word mask or SYNCKEYS' masks, which set a size, is not in hand; TARGET's generation from v46."""
    pre = group_bytes_before_appear(mask, frame)
    total = pre
    if mask & G_APPEAR:
        if buf is None:
            return None
        if off + pre + 1 > end:
            return None
        total += (APPEAR_WIDE if (buf[off + pre] & APPEAR_WIDE_FLAG)
                  else APPEAR_NARROW)
    if mask & G_RENDER:
        total += GB[G_RENDER]
    if mask & G_HEALTH:
        if (buf is None) or (off + total + 1 > end):
            return None
        total += (HEALTH_WIDE if (buf[off + total] & HEALTH_WIDE_FLAG)
                  else HEALTH_NARROW)
    if mask & G_TID:
        if (buf is None) or (off + total + 1 > end):
            return None
        total += (TID_WIDE if (buf[off + total] & TID_WIDE_FLAG) else TID_NARROW)
    if mask & G_FLAGS:
        if (buf is None) or (off + total + FLAGS_MASK > end):
            return None
        words = buf[off + total] | (buf[off + total + 1] << 8)
        total += FLAGS_MASK + bin(words).count('1') * FLAGS_WORD
    if mask & G_SIZE:
        total += SIZE_BYTES
    if mask & G_FLOORCLIP:
        total += FLOORCLIP_BYTES
    if mask & G_TARGET:
        total += TARGET_BYTES + (GEN_BYTES if wire >= WIRE_GEN else 0)
    if mask & G_FADE:
        total += FADE_BYTES
    if mask & G_FUAINDEX:
        if (buf is None) or (off + total + 1 > end):
            return None
        total += (FUAINDEX_WIDE if (buf[off + total] & FUAINDEX_WIDE_FLAG)
                  else FUAINDEX_NARROW)
    if mask & G_SYNCKEYS:
        if (buf is None) or (off + total + SYNCKEYS_MASKS > end):
            return None
        total += SYNCKEYS_MASKS + bin(buf[off + total + 1]).count('1') * SYNCKEYS_VALUE
    return total


def read_id(buf, off, end, prev, first):
    """(id, bytes consumed), or (None, 0) if truncated or longer than the three
    bytes a 16-bit gap can need."""
    if first:
        if end - off < REC_IDBYTES_RAW:
            return None, 0
        return buf[off] | (buf[off + 1] << 8), REC_IDBYTES_RAW
    v = 0
    shift = 0
    n = 0
    while (off + n < end) and (n < IDGAP_MAXBYTES):
        b = buf[off + n]
        n += 1
        v |= (b & 0x7F) << shift
        if (b & 0x80) == 0:
            return (prev + (v & 0xFFFF)) & 0xFFFF, n
        shift += 7
    return None, 0


class Record(object):
    __slots__ = ('id', 'mask', 'kind', 'offset', 'idbytes', 'classid',
                 'target', 'evtype', 'body')

    def __init__(self, **kw):
        for k in self.__slots__:
            setattr(self, k, kw.get(k))


def walk(buf, on_record=None, on_error=None, frame=NARROW, wire=WIRE_VERSION):
    """Walk one payload in the map's `frame` and `wire` version, returning the
    number of errors.

    `on_record(rec)` is called per record with a Record whose `kind` is 'enter',
    'dirty', 'leave' or 'event' and whose `body` is the raw group or event
    bytes, undecoded. The id base restarts at every payload, so payloads are
    walked one at a time, never concatenated.
    """
    errors = 0
    off = 0
    n = len(buf)
    prev = 0
    first = True

    def err(msg):
        if on_error is not None:
            on_error(msg)

    while off < n:
        start = off
        eid, used = read_id(buf, off, n, prev, first)
        if used == 0:
            err("malformed entity id at offset %d" % off)
            return errors + 1
        off += used
        prev = eid
        first = False
        if off + 1 > n:
            err("truncated entity header at offset %d" % off)
            return errors + 1
        raw_mask = buf[off]
        off += 1

        # EVENT before groups, whose flags a high event type's bits overlap.
        if raw_mask & G_EVENT:
            et = raw_mask & 0x1F
            if et & EV_SELFDESC:
                # Self-describing: skip it whether or not this reader knows it.
                if off + 1 > n:
                    err("truncated event length at offset %d" % off)
                    return errors + 1
                ln = buf[off]
                off += 1
                # [Kaori-Chani] A wide length's two bytes, little-endian, after its 255.
                if ln == EVLEN_WIDE:
                    if off + 2 > n:
                        err("truncated wide event length at offset %d" % off)
                        return errors + 1
                    ln = buf[off] | (buf[off + 1] << 8)
                    off += 2
                if (ln == 0) or (off + ln > n):
                    err("bad self-describing event length %d at offset %d"
                        % (ln, off))
                    return errors + 1
                if on_record is not None:
                    on_record(Record(id=eid, mask=raw_mask, kind='event',
                                     offset=start, idbytes=used, evtype=et,
                                     body=buf[off:off + ln]))
                off += ln
                continue
            need = event_bytes(et, frame)
            if need is None:
                err("unknown event type %d at offset %d; rest of payload "
                    "unparseable" % (et, start))
                return errors + 1
            if off + need > n:
                err("truncated event payload for id %d" % eid)
                return errors + 1
            if on_record is not None:
                on_record(Record(id=eid, mask=raw_mask, kind='event',
                                 offset=start, idbytes=used, evtype=et,
                                 body=buf[off:off + need]))
            off += need
            continue

        full = raw_mask & GROUPMASK
        if raw_mask & G_EXT:
            if wire < WIRE_MASKEXT:
                full |= G_ENTER
            elif off + 1 > n:
                err("truncated mask for id %d" % eid)
                return errors + 1
            elif (buf[off] << 8) & ~(EXT_KNOWN if wire >= WIRE_TARGET else EXT_KNOWN & ~G_TARGET):
                err("unknown mask bits 0x%02X for id %d" % (buf[off], eid))
                return errors + 1
            else:
                second = buf[off]
                full |= (second << 8) & ~G_EXT2
                off += 1
                if (second << 8) & G_EXT2:
                    if wire < WIRE_MASKEXT2:
                        full |= G_EXACTVEL
                    elif off + 1 > n:
                        err("truncated mask for id %d" % eid)
                        return errors + 1
                    elif (buf[off] << 16) & ~ext2_known(wire):
                        err("unknown mask bits 0x%02X for id %d" % (buf[off], eid))
                        return errors + 1
                    else:
                        full |= buf[off] << 16
                        off += 1
        mask = full & GROUPMASK
        if (full & G_EXACTVEL) and not ((full & G_ENTER) and (mask & G_VELMISC)):
            err("velocity remainders without an enter's VELMISC for id %d" % eid)
            return errors + 1
        if (full & G_SPAWNAGE) and not (full & G_ENTER):
            err("a spawn age off an enter for id %d" % eid)
            return errors + 1
        if (full & G_FLIGHT) and not (full & G_EXACTVEL):
            err("a flight without velocity remainders for id %d" % eid)
            return errors + 1
        # [Kaori-Chani] A head is its APPEAR's chain's, so on another record the writer erred.
        if (full & G_HEAD) and not (mask & G_APPEAR):
            err("a head off an APPEAR for id %d" % eid)
            return errors + 1
        # [Doruk-Aksoy] A phase and carry are their APPEAR's state's too.
        if (full & G_SUBTIC) and not (mask & G_APPEAR):
            err("a phase and carry off an APPEAR for id %d" % eid)
            return errors + 1
        if mask == 0:
            if on_record is not None:
                on_record(Record(id=eid, mask=0, kind='leave', offset=start,
                                 idbytes=used, body=b''))
            continue

        classid = None
        target = None
        if full & G_ENTER:
            # [Kaori-Chani] Each net id with its generation after it from v46.
            idlen = 2 + (GEN_BYTES if wire >= WIRE_GEN else 0)
            if off + idlen > n:
                err("truncated classId for id %d" % eid)
                return errors + 1
            classid = buf[off] | (buf[off + 1] << 8)
            off += idlen
            if classid & CLASS_TARGET:
                if off + idlen > n:
                    err("truncated target for id %d" % eid)
                    return errors + 1
                target = buf[off] | (buf[off + 1] << 8)
                off += idlen
                classid &= CLASS_MASK
            if full & G_EXACTVEL:
                if off + ENTER_VELFRAC_BYTES > n:
                    err("truncated velocity remainders for id %d" % eid)
                    return errors + 1
                off += ENTER_VELFRAC_BYTES
            if full & G_SPAWNAGE:
                if off + ENTER_SPAWNAGE_BYTES > n:
                    err("truncated spawn age for id %d" % eid)
                    return errors + 1
                off += ENTER_SPAWNAGE_BYTES
            if full & G_FLIGHT:
                if off + ENTER_FLIGHT_BYTES > n:
                    err("truncated flight for id %d" % eid)
                    return errors + 1
                off += ENTER_FLIGHT_BYTES
        if full & G_HEAD:
            if off + RECORD_HEAD_BYTES > n:
                err("truncated head for id %d" % eid)
                return errors + 1
            way = (wire >= WIRE_WAY) and (buf[off + 2] & HEAD_WAY)
            off += RECORD_HEAD_BYTES + (RECORD_WAY_BYTES if way else 0)
            if off > n:
                err("truncated way for id %d" % eid)
                return errors + 1
        if full & G_SUBTIC:
            if off + RECORD_SUBTIC_BYTES > n:
                err("truncated phase and carry for id %d" % eid)
                return errors + 1
            off += RECORD_SUBTIC_BYTES

        need = group_bytes(mask, buf, off, n, frame, wire)
        if (need is None) or (off + need > n):
            err("truncated groups for id %d at offset %d" % (eid, off))
            return errors + 1
        if on_record is not None:
            on_record(Record(id=eid, mask=mask, offset=start, idbytes=used,
                             kind='enter' if classid is not None else 'dirty',
                             classid=classid, target=target,
                             body=buf[off:off + need]))
        off += need

    return errors


def _verify_csnap(rec, zver, csnap_read):
    """record.h's container versions against csnap_wire: every one from
    CSNAP_VERSION_MIN to CSNAP_VERSION read as CsnapStreamVersion reads it, the
    newest as the header's wire, and csnap_read, where given, that range.
    Returns the differences, and the range."""
    import re
    hi = re.search(r'#define CSNAP_VERSION\s+(\d+)', rec)
    lo = re.search(r'#define CSNAP_VERSION_MIN\s+(\d+)', rec)
    body = re.search(r'CsnapStreamVersion\(unsigned int csnapVersion\)\s*\{(.*?)\n\}', rec,
                     re.S)
    if not (hi and lo and body):
        return (['  record.h: CSNAP_VERSION, CSNAP_VERSION_MIN or CsnapStreamVersion '
                 'not found'], 0, 0)
    # [Kaori-Chani] Its tests in order, each version's wire after it, and the last the default's.
    steps = [int(n) for n in re.findall(r'csnapVersion >= (\d+)', body.group(1))]
    wires = [int(n) for n in re.findall(r'(\d+)u\b', body.group(1))]
    if len(wires) != len(steps) + 1:
        return (['  record.h: CsnapStreamVersion has %d tests and %d versions'
                 % (len(steps), len(wires))], 0, 0)

    def record_wire(ver):
        for step, wire in zip(steps, wires):
            if ver >= step:
                return wire
        return wires[-1]

    lo, hi = int(lo.group(1)), int(hi.group(1))
    bad = ['  csnap_wire(%d): record.h %d, decoder %d' % (v, record_wire(v), csnap_wire(v))
           for v in range(lo, hi + 1) if csnap_wire(v) != record_wire(v)]
    if (zver is not None) and (record_wire(hi) != zver):
        bad.append("  CsnapStreamVersion(%d): %d, not the header's ZSNAP_VERSION %d"
                   % (hi, record_wire(hi), zver))
    if (csnap_read is not None) and (tuple(csnap_read) != tuple(range(lo, hi + 1))):
        bad.append('  container versions read: v%d-v%d, record.h v%d-v%d'
                   % (min(csnap_read), max(csnap_read), lo, hi))
    return (bad, lo, hi)


# [Kaori-Chani] A sum as format.h writes one, of whole numbers, `+`, brackets and spaces alone, its
# brackets worked out from the innermost, and a ValueError for anything else.
def header_sum(text):
    import re
    plain = r'[0-9]+(?:\+[0-9]+)*'
    left = re.sub(r' *([+()]) *', r'\1', text.strip(' '))
    while re.fullmatch(plain, left) is None:
        left, n = re.subn(r'(?<![0-9)])\((' + plain + r')\)(?![0-9(])',
                          lambda m: str(sum(map(int, m.group(1).split('+')))), left)
        if n == 0:
            raise ValueError('not a sum: %r' % text)
    return sum(map(int, left.split('+')))


def verify_header(path, csnap_read=None):
    """Check every constant above, the id encoding included, against
    format.h, and csnap_wire against record.h beside it; csnap_read is the
    caller's container versions, checked against record.h's range."""
    import os
    import re
    import sys
    try:
        raw = open(path, 'rb').read()
    except OSError as e:
        sys.exit('cannot read %s: %s' % (path, e))
    # Refused before any comparison, or a wrong file reads as a layout mismatch.
    if raw[:4] in (b'CSNP', b'ZSNP'):
        sys.exit('%s is a recording; --verify takes the path to format.h' % path)
    src = raw.decode('utf-8', errors='ignore')
    if 'ZX_NETSNAPSHOT_FORMAT_H' not in src:
        sys.exit('%s is not format.h (it has no ZX_NETSNAPSHOT_FORMAT_H guard);'
                 ' --verify takes the path to it' % path)
    bad = []

    # Widths from their #defines, which GroupBytes sums.
    def define(nm):
        m = re.search(r'#define ' + nm + r'\s+(\d+)', src)
        return int(m.group(1)) if m else None

    for nm, want in (('SNAP_GRPB_POS', GB[G_POS]), ('SNAP_GRPB_POSZ', GB[G_POSZ]),
                     ('SNAP_GRPB_ANG', GB[G_ANG]),
                     ('SNAP_GRPB_VELMISC', GB[G_VELMISC]),
                     ('SNAP_GRPB_RENDER', GB[G_RENDER]),
                     ('SNAP_GRPB_APPEAR_NARROW', APPEAR_NARROW),
                     ('SNAP_GRPB_APPEAR_WIDE', APPEAR_WIDE),
                     ('SNAP_GRPB_HEALTH_NARROW', HEALTH_NARROW),
                     ('SNAP_GRPB_HEALTH_WIDE', HEALTH_WIDE),
                     ('SNAP_GRPB_TID_NARROW', TID_NARROW),
                     ('SNAP_GRPB_TID_WIDE', TID_WIDE),
                     ('SNAP_GRPB_FLAGS_MASK', FLAGS_MASK),
                     ('SNAP_GRPB_FLAGS_WORD', FLAGS_WORD),
                     ('SNAP_FLAGWORDS', FLAGWORDS),
                     ('SNAP_GRPB_SIZE', SIZE_BYTES),
                     ('SNAP_GRPB_FLOORCLIP', FLOORCLIP_BYTES),
                     ('SNAP_GRPB_TARGET', TARGET_BYTES),
                     ('SNAP_GRPB_FADE', FADE_BYTES),
                     ('SNAP_GRPB_FUAINDEX', FUAINDEX_WIDE),
                     ('SNAP_GRPB_SYNCKEYS_MASKS', SYNCKEYS_MASKS),
                     ('SNAP_GRPB_SYNCKEYS_VALUE', SYNCKEYS_VALUE),
                     ('SNAP_ENTER_VELFRAC_BYTES', ENTER_VELFRAC_BYTES),
                     ('SNAP_ENTER_SPAWNAGE_BYTES', ENTER_SPAWNAGE_BYTES),
                     ('SNAP_ENTER_FLIGHT_BYTES', ENTER_FLIGHT_BYTES),
                     ('SNAP_RECORD_HEAD_BYTES', RECORD_HEAD_BYTES),
                     ('SNAP_RECORD_WAY_BYTES', RECORD_WAY_BYTES),
                     ('SNAP_RECORD_SUBTIC_BYTES', RECORD_SUBTIC_BYTES)):
        got = define(nm)
        if got != want:
            bad.append('  %s: header %s, decoder %d' % (nm, got, want))

    m = re.search(r'SNAPEV_SELFDESC = (0x[0-9A-Fa-f]+)', src)
    if m is None:
        bad.append('  SNAPEV_SELFDESC: not in header')
    elif int(m.group(1), 16) != EV_SELFDESC:
        bad.append('  SNAPEV_SELFDESC: header %s, decoder 0x%02X'
                   % (m.group(1), EV_SELFDESC))

    m = re.search(r'#define SNAP_CLASS_TARGET\s+(0x[0-9A-Fa-f]+)', src)
    if m is None:
        bad.append('  SNAP_CLASS_TARGET: not in header')
    elif int(m.group(1), 16) != CLASS_TARGET:
        bad.append('  SNAP_CLASS_TARGET: header %s, decoder 0x%04X'
                   % (m.group(1), CLASS_TARGET))

    for nm, want in (('SNAP_APPEAR_WIDE_FLAG', APPEAR_WIDE_FLAG),
                     ('SNAP_HEALTH_WIDE_FLAG', HEALTH_WIDE_FLAG),
                     ('SNAP_TID_WIDE_FLAG', TID_WIDE_FLAG)):
        m = re.search(r'#define ' + nm + r'\s+(0x[0-9A-Fa-f]+)', src)
        if m is None:
            bad.append('  %s: not in header' % nm)
        elif int(m.group(1), 16) != want:
            bad.append('  %s: header %s, decoder 0x%02X' % (nm, m.group(1), want))

    # The frame's widths, and what a wide axis adds to the positioned events:
    # the event tables are the narrow frame's.
    for nm, want in (('SNAP_FRAME_NARROW', FRAME_NARROW), ('SNAP_FRAME_WIDE', FRAME_WIDE),
                     ('SNAP_EVBYTES_WIDE_EXTRA', 3 * (FRAME_WIDE - FRAME_NARROW))):
        got = define(nm)
        if got != want:
            bad.append('  %s: header %s, decoder %d' % (nm, got, want))

    for nm, want in (('BRANCH', EVBYTES_BRANCH), ('PSPRITE', EVBYTES_PSPRITE),
                     ('LOCAL', EVBYTES_LOCAL), ('BRANCHHEAD', EVBYTES_BRANCHHEAD),
                     ('BRANCHDIED', EVBYTES_BRANCHDIED),
                     ('BRANCHWAY', EVBYTES_BRANCHWAY),
                     ('PSPRITEHELD', EVBYTES_PSPRITEHELD),
                     ('PSPRITEJUMPED', EVBYTES_PSPRITEJUMPED)):
        m = re.search(r'#define SNAP_EVBYTES_' + nm + r'\s+(\d+)', src)
        if m is None:
            bad.append('  EVBYTES_%s: not in header' % nm)
        elif int(m.group(1)) != want:
            bad.append('  EVBYTES_%s: header %s, decoder %d' % (nm, m.group(1), want))

    # [Kaori-Chani] Every event type the header declares is one this walk can size: a
    # self-describing one carries its own length, a fixed-length one must be in EVBYTES.
    types = {}
    for m in re.finditer(r'\bSNAPEV_([A-Z]+)\s*=\s*(SNAPEV_SELFDESC \| \d+|0x[0-9A-Fa-f]+|\d+)',
                         src):
        nm, expr = m.group(1), m.group(2)
        if nm in ('TYPEMASK', 'SELFDESC', 'MAX'):
            continue
        if expr.startswith('SNAPEV_SELFDESC'):
            types[nm] = EV_SELFDESC | int(expr.split('|')[1])
        else:
            types[nm] = int(expr, 16) if expr.startswith('0x') else int(expr)
    if not types:
        bad.append('  SNAPEV_*: no event type read from the header at all')
    for nm, val in sorted(types.items()):
        if (val < EV_SELFDESC) and (val not in EVBYTES):
            bad.append('  SNAPEV_%s = %d: a fixed-length event this decoder cannot size'
                       % (nm, val))

    for nm, want in (('POS', G_POS), ('ANG', G_ANG), ('POSZ', G_POSZ),
                     ('APPEAR', G_APPEAR), ('VELMISC', G_VELMISC),
                     ('EXT', G_EXT), ('ENTER', G_ENTER), ('EVENT', G_EVENT),
                     ('RENDER', G_RENDER), ('HEALTH', G_HEALTH), ('TID', G_TID),
                     ('FLAGS', G_FLAGS), ('SIZE', G_SIZE),
                     ('FLOORCLIP', G_FLOORCLIP), ('EXACTVEL', G_EXACTVEL),
                     ('TARGET', G_TARGET), ('EXT2', G_EXT2), ('FADE', G_FADE),
                     ('HEAD', G_HEAD), ('FUAINDEX', G_FUAINDEX),
                     ('SYNCKEYS', G_SYNCKEYS), ('FLIGHT', G_FLIGHT),
                     ('SUBTIC', G_SUBTIC)):
        m = re.search(r'SNAPGRP_' + nm + r'\s*=\s*1 << (\d+)', src)
        if m and (1 << int(m.group(1))) != want:
            bad.append('  bit SNAPGRP_%s: header %d, decoder %d'
                       % (nm, 1 << int(m.group(1)), want))

    # The id encoding, its widths and then the varint's shape.
    for nm, want in (('SNAP_IDGAP_MAXBYTES', IDGAP_MAXBYTES),
                     ('SNAP_REC_IDBYTES_RAW', REC_IDBYTES_RAW)):
        m = re.search(r'#define ' + nm + r'\s+(\d+)', src)
        if m is None:
            bad.append('  %s: not in header' % nm)
        elif int(m.group(1)) != want:
            bad.append('  %s: header %s, decoder %d' % (nm, m.group(1), want))

    thresholds = re.findall(r'if \(gap < (0x[0-9A-Fa-f]+)\)', src)
    if thresholds[:2] != ['0x80', '0x4000']:
        bad.append('  IdGapBytes thresholds: header %s, decoder '
                   "['0x80', '0x4000']" % thresholds[:2])

    # The mover envelope, as a body can be split differently at equal lengths.
    for nm, want in (('SNAPMV_HEADER_BYTES', MV_HEADER_BYTES),
                     ('SNAPMV_INDEX_NARROW', MV_INDEX_NARROW),
                     ('SNAPMV_INDEX_WIDE', MV_INDEX_WIDE),
                     ('SNAPMV_BODY_MAX', MV_BODY_MAX)):
        got = define(nm)
        if got is None:
            bad.append('  %s: not in header' % nm)
        elif got != want:
            bad.append('  %s: header %s, decoder %d' % (nm, got, want))

    # One per class, from the header's own sum expression: a body width that
    # exists in two places is maintained in one.
    for nm, want in (('SNAPMV_PLAT_BYTES', MV_PLAT_BYTES),
                     ('SNAPMV_CEILING_BYTES', MV_CEILING_BYTES),
                     ('SNAPMV_FLOOR_BYTES', MV_FLOOR_BYTES),
                     ('SNAPMV_DOOR_BYTES', MV_DOOR_BYTES),
                     ('SNAPMV_ELEVATOR_BYTES', MV_ELEVATOR_BYTES),
                     ('SNAPMV_PILLAR_BYTES', MV_PILLAR_BYTES)):
        m = re.search(r'#define ' + nm + r'\s+(\([^)]*\))', src)
        if m is None:
            bad.append('  %s: not in header' % nm)
            continue
        try:
            got = header_sum(m.group(1))
            if got != want:
                bad.append('  %s: header %s = %d, decoder %d'
                           % (nm, m.group(1), got, want))
        except ValueError:
            bad.append('  %s: header %s not evaluable' % (nm, m.group(1)))

    # Polyobject entry widths, from the header's sums; the derived ones refer
    # to SNAPPO_ENTRY_BYTES, which is substituted.
    for nm, want in (('SNAPPO_HEADER_BYTES', PO_HEADER_BYTES),
                     ('SNAPPO_ENTRY_BYTES', PO_ENTRY_BYTES),
                     ('SNAPPO_MOVE_BYTES', PO_MOVE_BYTES),
                     ('SNAPPO_MOVETO_BYTES', PO_MOVETO_BYTES),
                     ('SNAPPO_DOOR_BYTES', PO_DOOR_BYTES)):
        m = re.search(r'#define ' + nm + r'\s+(\([^)]*\))', src)
        if m is None:
            bad.append('  %s: not in header' % nm)
            continue
        expr = m.group(1).replace('SNAPPO_ENTRY_BYTES', str(PO_ENTRY_BYTES))
        try:
            got = header_sum(expr)
            if got != want:
                bad.append('  %s: header %s = %d, decoder %d'
                           % (nm, m.group(1), got, want))
        except ValueError:
            bad.append('  %s: header %s not evaluable' % (nm, m.group(1)))
    for nm, want in (('SNAPPO_TYPEMASK', PO_TYPEMASK), ('SNAPPO_SPECIAL', PO_SPECIAL),
                     ('SNAPPO_NOINTERP', PO_NOINTERP), ('SNAPPO_BLOCKED', PO_BLOCKED)):
        m = re.search(r'#define ' + nm + r'\s+(0x[0-9A-Fa-f]+)', src)
        if m is None or int(m.group(1), 16) != want:
            bad.append('  %s: header %s, decoder 0x%02X'
                       % (nm, m.group(1) if m else 'missing', want))
    if re.search(r'#define SNAPMVF_POLY\b', src):
        bad.append('  SNAPMVF_POLY: in header; 0x08 must stay unused')

    # The stair shape is a sum of the base define, so check it after the base.
    m = re.search(r'#define SNAPMV_FLOOR_STAIR_BYTES\s+\(SNAPMV_FLOOR_BYTES([^)]*)\)', src)
    if m is None:
        bad.append('  SNAPMV_FLOOR_STAIR_BYTES: not in header')
    else:
        try:
            if MV_FLOOR_BYTES + header_sum('0' + m.group(1)) != MV_FLOOR_STAIR_BYTES:
                bad.append('  SNAPMV_FLOOR_STAIR_BYTES: header disagrees with decoder %d'
                           % MV_FLOOR_STAIR_BYTES)
        except ValueError:
            bad.append('  SNAPMV_FLOOR_STAIR_BYTES: header not evaluable')

    m = re.search(r'#define SNAPMVF_STAIR\s+(0x[0-9A-Fa-f]+)', src)
    if m is not None and int(m.group(1), 16) != MVF_STAIR:
        bad.append('  SNAPMVF_STAIR: header %s, decoder 0x%02x' % (m.group(1), MVF_STAIR))

    # Class numbering: a decoder with the right widths against the wrong class
    # ids reads every body through the wrong table.
    for nm, want in (('SNAPMV_PLAT', MV_PLAT), ('SNAPMV_FLOOR', MV_FLOOR),
                     ('SNAPMV_ELEVATOR', MV_ELEVATOR), ('SNAPMV_PILLAR', MV_PILLAR),
                     ('SNAPMV_CEILING', MV_CEILING), ('SNAPMV_DOOR', MV_DOOR)):
        m = re.search(r'\b' + nm + r'\b\s*=\s*(\d+)', src)
        if m is not None and int(m.group(1)) != want:
            bad.append('  %s: header %s, decoder %d' % (nm, m.group(1), want))
    # The enum is implicit past SNAPMV_PLAT = 0, so the polyobject's value is
    # its position in it.
    m = re.search(r'enum\s*\{\s*SNAPMV_PLAT = 0,(.*?)SNAPMV_COUNT', src, re.S)
    names = re.findall(r'\b(SNAPMV_\w+)\s*,', m.group(1)) if m else []
    # [Kaori-Chani] The enum against this decoder's own classes, name by name from PLAT: a class
    # added or moved names itself, where a check by position alone names the one it displaced.
    want = [MV_CLSNAME[c].upper() for c in sorted(MV_CLSNAME)]
    got = ['PLAT'] + [nm[len('SNAPMV_'):] for nm in names]
    for i in range(max(len(want), len(got))):
        a = want[i] if i < len(want) else None
        b = got[i] if i < len(got) else None
        if a != b:
            bad.append('  class %d: the header has %s, this decoder has %s'
                       % (i, ('SNAPMV_' + b) if b else 'nothing',
                          a.lower() if a else 'nothing, and places no body there'))
            break

    m = re.search(r'SNAPEV_MOVER = SNAPEV_SELFDESC \| (\d+)', src)
    if m is None:
        bad.append('  SNAPEV_MOVER: not in header')
    elif (EV_SELFDESC | int(m.group(1))) != EV_MOVER:
        bad.append('  SNAPEV_MOVER: header 0x%02X, decoder 0x%02X'
                   % (EV_SELFDESC | int(m.group(1)), EV_MOVER))

    for nm, want in (('BLOCKED', MVF_BLOCKED), ('GONE', MVF_GONE),
                     ('UPDATE', MVF_UPDATE),
                     ('NOFLOOR', MVF_NOFLOOR), ('NOCEILING', MVF_NOCEILING)):
        m = re.search(r'#define SNAPMVF_' + nm + r'\s+(0x[0-9A-Fa-f]+)', src)
        if m is None:
            bad.append('  SNAPMVF_%s: not in header' % nm)
        elif int(m.group(1), 16) != want:
            bad.append('  SNAPMVF_%s: header %s, decoder 0x%02X'
                       % (nm, m.group(1), want))

    m = re.search(r'#define ZSNAP_VERSION_MASKEXT\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_MASKEXT):
        bad.append('  ZSNAP_VERSION_MASKEXT: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_MASKEXT))
    m = re.search(r'#define ZSNAP_VERSION_TARGET\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_TARGET):
        bad.append('  ZSNAP_VERSION_TARGET: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_TARGET))
    m = re.search(r'#define ZSNAP_VERSION_MASKEXT2\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_MASKEXT2):
        bad.append('  ZSNAP_VERSION_MASKEXT2: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_MASKEXT2))
    m = re.search(r'#define ZSNAP_VERSION_HEAD\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_HEAD):
        bad.append('  ZSNAP_VERSION_HEAD: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_HEAD))

    m = re.search(r'#define ZSNAP_VERSION_WAY\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_WAY):
        bad.append('  ZSNAP_VERSION_WAY: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_WAY))

    m = re.search(r'#define ZSNAP_VERSION_FUAINDEX\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_FUAINDEX):
        bad.append('  ZSNAP_VERSION_FUAINDEX: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_FUAINDEX))

    m = re.search(r'#define ZSNAP_VERSION_SYNCKEYS\s+(\d+)', src)
    if (m is None) or (int(m.group(1)) != WIRE_SYNCKEYS):
        bad.append('  ZSNAP_VERSION_SYNCKEYS: header %s, decoder %d'
                   % (m.group(1) if m else 'missing', WIRE_SYNCKEYS))

    m = re.search(r'#define ZSNAP_VERSION\s+(\d+)', src)
    if m is None:
        bad.append('  ZSNAP_VERSION: not found')
    elif int(m.group(1)) != WIRE_VERSION:
        bad.append('  ZSNAP_VERSION: header %s, decoder %d'
                   % (m.group(1), WIRE_VERSION))
    if WIRE_VERSION not in WIRE_READABLE:
        bad.append('  WIRE_READABLE: lacks WIRE_VERSION %d' % WIRE_VERSION)

    # [Kaori-Chani] A version bump moves record.h's map and the header together, so both are read.
    rec_path = os.path.join(os.path.dirname(path), 'record.h')
    try:
        rec = open(rec_path, 'rb').read().decode('utf-8', errors='ignore')
    except OSError as e:
        sys.exit('cannot read %s beside %s: %s' % (rec_path, path, e))
    csnap_bad, csnap_lo, csnap_hi = _verify_csnap(rec, int(m.group(1)) if m else None,
                                                  csnap_read)
    bad.extend(csnap_bad)

    if bad:
        sys.exit('LAYOUT MISMATCH against %s:\n%s' % (path, '\n'.join(bad)))
    print('layout matches %s: wire v%d, 5 fixed group widths + APPEAR %d/%d + HEALTH %d/%d '
          '+ TID %d/%d + FLAGS %d+%dn + SIZE %d + FLOORCLIP %d + TARGET %d + FADE %d + FUAINDEX %d/%d '
          '+ SYNCKEYS %d+%dn, an '
          'enter\'s remainders %d, '
          '8 mask bits, a second byte and a third, %d event payloads, %d mover classes, '
          'id varint %d/%d'
          % (path, WIRE_VERSION, APPEAR_NARROW, APPEAR_WIDE, HEALTH_NARROW, HEALTH_WIDE,
             TID_NARROW, TID_WIDE, FLAGS_MASK, FLAGS_WORD, SIZE_BYTES, FLOORCLIP_BYTES,
             TARGET_BYTES, FADE_BYTES, FUAINDEX_NARROW, FUAINDEX_WIDE,
             SYNCKEYS_MASKS, SYNCKEYS_VALUE,
             ENTER_VELFRAC_BYTES,
             len(EVBYTES),
             len(MV_CLSNAME), REC_IDBYTES_RAW, IDGAP_MAXBYTES))
    print('container versions match %s: csnap v%d-v%d, v%d read as wire v%d'
          % (rec_path, csnap_lo, csnap_hi, csnap_hi, csnap_wire(csnap_hi)))


if __name__ == '__main__':
    import sys
    if (len(sys.argv) == 3) and (sys.argv[1] == '--verify'):
        verify_header(sys.argv[2])
    else:
        sys.exit('usage: snap_payload.py --verify <path/to/format.h>')
