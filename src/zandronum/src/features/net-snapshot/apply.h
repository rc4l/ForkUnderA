// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: apply.h
//
// Description: The client's snapshot commands: the snapshot datagram
// and its ack, the door sound, the sound table and a sound by table index.
// cl_main.cpp's dispatch calls these, each reading its body from the stream.
//
//-----------------------------------------------------------------------------

#ifndef ZX_NETSNAPSHOT_APPLY_H
#define ZX_NETSNAPSHOT_APPLY_H

#include "basictypes.h"

struct BYTESTREAM_s;

namespace zx { namespace netsnapshot {

void OnSnapshot( BYTESTREAM_s *pByteStream );
void OnDoorSound( BYTESTREAM_s *pByteStream );
void OnFloorSound( BYTESTREAM_s *pByteStream );
void OnMoverSound( BYTESTREAM_s *pByteStream );
void OnSoundTable( BYTESTREAM_s *pByteStream );
void OnSnapSound( BYTESTREAM_s *pByteStream );
// [rc4l] From CLIENT_SpawnMissile: the sound pMissile makes as it spawns, where the server sends none.
void PlayLaunchSound( AActor *pMissile );

// [MGOOOOOO] Once a tic, before the client's commands go: tells the server where this client looks from while that isn't its own living body, and once when it is again.
void TellView( );

// Datagrams refused as too late to count (ComputeAckTooLate), since the last
// reset; for the frame order line.
unsigned int TooLate( bool reset );

// Datagrams refused for arriving past the ack history, apart from the too-late
// count, and the SnapJoins that reset the ack state; for the frame order line.
unsigned int PastHistory( bool reset );
unsigned int AckResets( bool reset );
// Times a run of SNAP_ACK_HISTORY refusals past the history, nothing accepted,
// started the ack state again, which only another stream's sequence causes.
unsigned int AckRecoveries( bool reset );

}} // namespace zx::netsnapshot

// cl_main.cpp's: a snapshot's newest reliable sequence, against its packet
// sequence state.
void CLIENT_NoteReliableSequence( WORD low );

#endif
