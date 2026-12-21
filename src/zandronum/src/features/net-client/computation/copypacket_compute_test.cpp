// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-client/computation/copypacket_compute.h"
#include "network_enums.h"

#include <gtest/gtest.h>

using zx::netclient::ComputeCommandChangesCopy;

namespace {
// [Doruk-Aksoy] Whether an extended command with this byte after SVC_EXTENDEDCOMMAND may change the copy.
bool Extended(int ext)
{
	const unsigned char next[] = { static_cast<unsigned char>(ext), 0 };
	return ComputeCommandChangesCopy(SVC_EXTENDEDCOMMAND, next, next + sizeof(next));
}
}

TEST(CommandChangesCopy, SoundsAndPingsChangeNothingTheCopyHolds)
{
	for (int command : { SVC_PING, SVC_SOUND, SVC_SOUNDACTOR, SVC_SOUNDACTORIFNOTPLAYING, SVC_SOUNDPOINT, SVC_ANNOUNCERSOUND })
		EXPECT_FALSE(ComputeCommandChangesCopy(command, nullptr, nullptr)) << command;
}

TEST(CommandChangesCopy, ExtendedSoundsChangeNothingTheCopyHolds)
{
	// [Doruk-Aksoy] SVC2_SNAPSOUND is almost all of the small reliable packet a snapshot server sends ahead of each tic's chunks.
	for (int ext : { SVC2_SOUNDSECTOR, SVC2_STOPSOUND, SVC2_STOPORIGINLESSSOUND, SVC2_SNAPSOUNDTABLE, SVC2_SNAPSOUND, SVC2_FUASOUNDVOLUME,
		SVC2_FUASOUNDPITCH, SVC2_FUASOUNDACTORAT })
		EXPECT_FALSE(Extended(ext)) << ext;
}

TEST(CommandChangesCopy, EveryOtherCommandMay)
{
	for (int command : { SVC_SPAWNTHING, SVC_MOVETHING, SVC_SETTHINGSTATE, SVC_PRINT, SVC_SETSECTORFLAT })
		EXPECT_TRUE(ComputeCommandChangesCopy(command, nullptr, nullptr)) << command;
	for (int ext : { SVC2_SNAPSHOT, SVC2_SNAPCOSMETIC, SVC2_DOORSOUND, SVC2_FLOORSOUND, SVC2_MOVERSOUND, SVC2_SETINVENTORYICON })
		EXPECT_TRUE(Extended(ext)) << ext;
}

TEST(CommandChangesCopy, AnExtendedCommandCutOffBeforeItsByteMay)
{
	const unsigned char next[] = { static_cast<unsigned char>(SVC2_SNAPSOUND) };
	EXPECT_TRUE(ComputeCommandChangesCopy(SVC_EXTENDEDCOMMAND, nullptr, nullptr));
	EXPECT_TRUE(ComputeCommandChangesCopy(SVC_EXTENDEDCOMMAND, next, next));
	EXPECT_FALSE(ComputeCommandChangesCopy(SVC_EXTENDEDCOMMAND, next, next + 1));
}
