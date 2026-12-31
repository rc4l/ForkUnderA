// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: ack_compute.h
//
// Description: The server's reading of a client's ack: whether it is read at
// all, whether its history covers everything since the last one, and the
// verdict on each pending datagram it reaches. Pure: clienttrack.cpp walks
// the client's pending datagrams, folds the delivered, repairs the lost and
// counts both by what these return. Also the ack lag each datagram echoes,
// and the client's test of whether the server had repaired every loss before
// a datagram when it built it, which decides whether its checksums count.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_ACK_COMPUTE_H__
#define __SNAP_ACK_COMPUTE_H__

#include "features/net-snapshot/format.h"		// SNAP_REORDER_WINDOW

// Datagrams before the acked one that an ack's history mask covers.
#define SNAP_ACK_HISTORY		32

// How an ack stands against the last one processed.
struct SnapAckRead
{
	bool			bStale;			// older than the last processed, so ignored
	bool			bWide;			// further past the last than its history reaches
	bool			bCanReadBits;	// its history covers every datagram since the last
	bool			bAhead;			// names a datagram not yet sent, so ignored
};

namespace zx { namespace netsnapshot {

// An ack's standing: the first one can be read only for the datagram it
// names, and the same sequence again is read, since a late datagram is acked
// under the sequence already seen.
SnapAckRead ComputeAckRead(bool bHaveAck, unsigned int lastAckedSeq, unsigned int seq,
	unsigned int nextSeq);

// Whether an ack PROVES a pending datagram arrived: it is the acked datagram,
// or the history is readable and has its bit set.
bool ComputeProvenDelivered(unsigned int ackSeq, unsigned int history, bool bCanReadBits,
	unsigned int pfSeq);

}} // namespace zx::netsnapshot

// What an ack says of one pending datagram, the walk stopping at AHEAD or WAIT.
enum
{
	SNAP_ACK_AHEAD,				// newer than the ack: not yet answered
	SNAP_ACK_DELIVERED,			// proven delivered
	SNAP_ACK_WAIT,				// bit clear but inside SNAP_REORDER_WINDOW: may only be late
	SNAP_ACK_LOST,				// bit clear and past the window
	SNAP_ACK_LOST_UNPROVEN,		// past the history, or the ack gap was wider: may have arrived
};

namespace zx { namespace netsnapshot {

int ComputeAckVerdict(unsigned int ackSeq, unsigned int history, bool bCanReadBits,
	unsigned int pfSeq);

}} // namespace zx::netsnapshot

// The ack lag a datagram echoes, its sequence less the newest processed ack
// (255 for 255 or more, 0 before any ack).
#define SNAP_ACK_LAG_NONE		0
#define SNAP_ACK_LAG_FAR		255

namespace zx { namespace netsnapshot {

BYTE ComputeAckLag(bool bHaveAck, unsigned int lastAckedSeq, unsigned int seq);

// Whether a record in datagram `seq` is settled: its echoed ack (seq - lag) is
// at least SNAP_REORDER_WINDOW past every datagram missing before it, the
// newest of which is `missingBack` behind `seq` (0: none in the history).
bool ComputeAckSettled(unsigned int seq, unsigned int lag, unsigned int missingBack);

// Whether a datagram arriving now is one the server has declared lost, the
// client having acked SNAP_REORDER_WINDOW past it while it was missing, or one
// past the history; `lastAckSeq` and `history` are the ack state before it.
bool ComputeAckTooLate(unsigned int seq, unsigned int lastAckSeq, unsigned int history);

// The client's ack state after datagram `seq` arrives: the newest sequence and
// the history behind it, a duplicate or one past the history setting no bit.
void ComputeAckFold(unsigned int seq, unsigned int& lastAckSeq, unsigned int& history);

// The server's record of the datagrams it declared lost, bit b-1 for the one b
// behind its newest processed ack: re-based to ack `seq`, a loss marked, and
// the bits a later history sets counted.
unsigned int ComputeLostMaskAdvance(unsigned int mask, bool bHaveAck, unsigned int lastAckedSeq,
	unsigned int seq);
unsigned int ComputeLostMaskMark(unsigned int mask, unsigned int seq, unsigned int lostSeq);
unsigned int ComputeSetAfterLost(unsigned int mask, unsigned int history);

// [Kaori-Chani] Whether a lane's cut link is down on a tic: `length` tics from `from` on, and again
// each `every` tics after, or once for an `every` of 0.
bool ComputeLinkCut(int tic, int from, int length, int every);

// [Kaori-Chani] Some server tics: a bit for the newest, the lowest, and for each of the 63 before.
struct SnapTicSet
{
	int					newest;
	unsigned long long	bits;
};
// [Kaori-Chani] One tic more in the set, what falls past its 64 dropped.
void ComputeTicAdd(SnapTicSet& set, int tic);
// [Kaori-Chani] A datagram's tic and each before it back to the last sent, `after`, whose states it
// holds where the server ran them and sent nothing.
void ComputeTicSpanAdd(SnapTicSet& set, int after, int tic);
// [Kaori-Chani] Every tic of another set in this one too.
void ComputeTicsJoin(SnapTicSet& set, const SnapTicSet& other);
// [Kaori-Chani] Whether a tic is in the set.
bool ComputeTicHas(const SnapTicSet& set, int tic);

// [Kaori-Chani] What a client's acks say it heard: the server tic the newest came on, the newest
// game tic heard before that, and the newest now.
struct SnapAckTics
{
	int					at;
	int					before;
	int					newest;
};
// [Kaori-Chani] A game tic a client says it heard, in an ack that came on server tic `now`.
void ComputeAckTicAdd(SnapAckTics& acked, int now, int tic);
// [Kaori-Chani] The tics it heard and may not have walked, into a set: those its newest acks
// brought, sent as its tic starts, before its mirrors run, and the `least` tics up to those.
void ComputeAckUnwalked(SnapTicSet& set, const SnapAckTics& acked, int least);

}} // namespace zx::netsnapshot

#endif // __SNAP_ACK_COMPUTE_H__
