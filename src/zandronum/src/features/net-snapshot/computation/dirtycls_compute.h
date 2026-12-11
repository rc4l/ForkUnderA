// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: dirtycls_compute.h
//
// Description: The dirty census by class: which classes' dirty records the
// capture writes, and which of their groups the bytes go to, where the
// census by group alone cannot say whose they are. Pure: capture.cpp keeps
// the tallies, and report.cpp prints them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_DIRTYCLS_COMPUTE_H__
#define __SNAP_DIRTYCLS_COMPUTE_H__

// [Kaori-Chani] The groups a record's mask names, as SNAP_GROUP_COUNT, which capture.cpp asserts.
#define SNAPDC_GROUPS		11

// [Kaori-Chani] One class's dirty records over a window, and each group's records and bytes.
struct SnapDirtyClassTally
{
	unsigned int	records;
	unsigned int	bytes;
	unsigned int	grpRecs[SNAPDC_GROUPS];
	unsigned int	grpBytes[SNAPDC_GROUPS];
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] One dirty record of a class: its groups (grpMask's bit g for group g) and each
// one's bytes from grpBytes.
void ComputeDirtyClassNote( SnapDirtyClassTally & t, unsigned int grpMask,
	const unsigned int * grpBytes );

// [Kaori-Chani] Group g's name, in snap_TallyGroups' order, or "?" past the groups.
const char * ComputeDirtyGroupName( int g );

// [Kaori-Chani] The group a class's dirty bytes go to most, the first on a tie, or -1 for none.
int ComputeDirtyClassTopGroup( const SnapDirtyClassTally & t );

// [Kaori-Chani] The classes with a dirty record, most bytes first, then the lower class id: at
// most outMax ids, outCount what it wrote.
void ComputeDirtyClassTop( const SnapDirtyClassTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_DIRTYCLS_COMPUTE_H__
