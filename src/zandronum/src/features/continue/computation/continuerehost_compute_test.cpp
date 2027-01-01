// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "gtest/gtest.h"
#include "features/continue/computation/continuerehost_compute.h"

using namespace zx;

TEST( ContinueRehost, TheOrdinaryCaseStartsItWhereWeStand )
{
	// Host something, leave it, press Continue in the same session: our files are already the
	// server's files, so there is nothing to do but start it.
	ContinueRehostInputs in;
	in.filesFound = true;
	in.filesMatchOurs = true;

	EXPECT_EQ( ContinueRehostStep::Host, DecideContinueRehost( in ));
}

TEST( ContinueRehost, DifferentFilesMeanTheEngineReloadsFirst )
{
	// Host a mod, quit, relaunch plain, press Continue. Starting the server as we are produces one
	// we are refused from with a page of hashes -- the shape of the reported bug.
	ContinueRehostInputs in;
	in.filesFound = true;
	in.filesMatchOurs = false;

	EXPECT_EQ( ContinueRehostStep::ReloadThenHost, DecideContinueRehost( in ));
}

TEST( ContinueRehost, MissingFilesAreRefusedRatherThanRestartedInto )
{
	ContinueRehostInputs in;
	in.filesFound = false;
	in.filesMatchOurs = false;

	EXPECT_EQ( ContinueRehostStep::RefuseMissing, DecideContinueRehost( in ));
}

TEST( ContinueRehost, MissingBeatsMatching )
{
	// The set can only "match" vacuously once the files are gone. Restarting would still find
	// nothing, so the answer must not depend on which of the two we noticed first.
	ContinueRehostInputs in;
	in.filesFound = false;
	in.filesMatchOurs = true;

	EXPECT_EQ( ContinueRehostStep::RefuseMissing, DecideContinueRehost( in ));
}

namespace
{

bool Everywhere( const std::string & )
{
	return true;
}

bool Nowhere( const std::string & )
{
	return false;
}

bool SameText( const std::string &a, const std::string &b )
{
	return a == b;
}

} // namespace

TEST( ContinueRehost, AServersOwnFilesAreTheOnesToJoinItOn )
{
	// [MGOOOOOO] A catalogue entry started from a plain game: what that game had open says nothing about it.
	ContinueRecord hosted;
	hosted.iwad = "freedoom2.wad";
	hosted.iwadHash = "11";
	hosted.wads.push_back({ "mine.pk3", "22", "C:/mods/mine.pk3" });
	hosted.host.iwad = "D:\\iwads\\doom2.wad";
	hosted.host.pwads = { "D:/room/entry.wad", "plain.wad" };

	const ContinueRecord files = ComputeRehostFiles( hosted, Everywhere, SameText );
	EXPECT_EQ( "doom2.wad", files.iwad );
	EXPECT_EQ( "", files.iwadHash );
	EXPECT_EQ( "D:\\iwads\\doom2.wad", files.iwadPath );
	ASSERT_EQ( 2u, files.wads.size( ));
	EXPECT_EQ( "entry.wad", files.wads[0].name );
	EXPECT_EQ( "", files.wads[0].hash );
	EXPECT_EQ( "D:/room/entry.wad", files.wads[0].path );
	EXPECT_EQ( "plain.wad", files.wads[1].name );
}

TEST( ContinueRehost, AServerOnOurOwnFilesKeepsTheirDigests )
{
	ContinueRecord hosted;
	hosted.iwad = "freedoom2.wad";
	hosted.iwadHash = "11";
	hosted.wads.push_back({ "other.pk3", "33", "C:/mods/other.pk3" });
	hosted.wads.push_back({ "mine.pk3", "22", "C:/mods/mine.pk3" });
	hosted.host.pwads = { "mine.pk3" };

	const ContinueRecord files = ComputeRehostFiles( hosted, Nowhere, SameText );
	EXPECT_EQ( "freedoom2.wad", files.iwad );
	EXPECT_EQ( "11", files.iwadHash );
	ASSERT_EQ( 1u, files.wads.size( ));
	EXPECT_EQ( "22", files.wads[0].hash );
	EXPECT_EQ( "C:/mods/mine.pk3", files.wads[0].path );

	// [MGOOOOOO] Where it still lies, it is that very file, whatever else of its name is open by then.
	const ContinueRecord there = ComputeRehostFiles( hosted, Everywhere, SameText );
	ASSERT_EQ( 1u, there.wads.size( ));
	EXPECT_EQ( "", there.wads[0].hash );
	EXPECT_EQ( "C:/mods/mine.pk3", there.wads[0].path );
}

TEST( ContinueRehost, AnotherIwadByNameAloneHasNoDigestOfOurs )
{
	ContinueRecord hosted;
	hosted.iwad = "freedoom2.wad";
	hosted.iwadHash = "11";
	hosted.wads.push_back({ "mine.pk3", "22", "mine.pk3" });
	hosted.host.iwad = "doom2.wad";
	hosted.host.pwads = { "mine.pk3" };

	const ContinueRecord files = ComputeRehostFiles( hosted, Everywhere, SameText );
	EXPECT_EQ( "doom2.wad", files.iwad );
	EXPECT_EQ( "", files.iwadPath );
	EXPECT_EQ( "", files.iwadHash );
	// [MGOOOOOO] Nor is one we have by its name alone sure to be that very file, so its digest stays.
	ASSERT_EQ( 1u, files.wads.size( ));
	EXPECT_EQ( "22", files.wads[0].hash );
}

TEST( ContinueRehost, AFileOfTheSameNameElsewhereIsntTheServers )
{
	// [MGOOOOOO] The game has a mod of the entry's name open from another folder, so its digest says nothing of the server's.
	ContinueRecord hosted;
	hosted.iwad = "doom2.wad";
	hosted.iwadHash = "11";
	hosted.wads.push_back({ "mine.pk3", "22", "C:/mods/mine.pk3" });
	hosted.host.iwad = "D:/iwads/doom2.wad";
	hosted.host.pwads = { "D:/room/mine.pk3" };

	const ContinueRecord files = ComputeRehostFiles( hosted, Everywhere, SameText );
	EXPECT_EQ( "D:/iwads/doom2.wad", files.iwadPath );
	EXPECT_EQ( "", files.iwadHash );
	ASSERT_EQ( 1u, files.wads.size( ));
	EXPECT_EQ( "D:/room/mine.pk3", files.wads[0].path );
	EXPECT_EQ( "", files.wads[0].hash );

	// [MGOOOOOO] Nor does the game's own stand in for it once it is gone.
	const ContinueRecord gone = ComputeRehostFiles( hosted, Nowhere, SameText );
	ASSERT_EQ( 1u, gone.wads.size( ));
	EXPECT_EQ( "D:/room/mine.pk3", gone.wads[0].name );
	EXPECT_EQ( "", gone.wads[0].hash );
}

TEST( ContinueRehost, AFileThatMovedGoesByItsNameAndDigest )
{
	ContinueRecord hosted;
	hosted.iwad = "doom2.wad";
	hosted.iwadHash = "11";
	hosted.wads.push_back({ "mine.pk3", "22", "C:/mods/mine.pk3" });
	hosted.host.iwad = "D:/iwads/doom2.wad";
	hosted.host.pwads = { "C:/mods/mine.pk3", "C:/mods/unknown.wad" };

	const ContinueRecord files = ComputeRehostFiles( hosted, Nowhere, SameText );
	EXPECT_EQ( "", files.iwadPath );
	EXPECT_EQ( "11", files.iwadHash );
	ASSERT_EQ( 2u, files.wads.size( ));
	EXPECT_EQ( "22", files.wads[0].hash );
	EXPECT_EQ( "unknown.wad", files.wads[1].name );
	EXPECT_EQ( "", files.wads[1].hash );
}

TEST( ContinueRehost, NothingKnownStartsNothing )
{
	EXPECT_EQ( ContinueRehostStep::RefuseMissing, DecideContinueRehost( ContinueRehostInputs( )));
}
