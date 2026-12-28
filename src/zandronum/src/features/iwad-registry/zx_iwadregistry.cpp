// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/iwad-registry/zx_iwadregistry.h"

#include "c_dispatch.h"
#include "cmdlib.h"
#include "doomtype.h"
#include "m_misc.h"
#include "v_text.h"
#include "version.h"

#include "features/fileio/computation/diskfile_compute.h"
#include "features/fileio/computation/readfile_compute.h"
#include "features/iwad-registry/computation/iwadregistry_compute.h"
#include "features/wad-download/zx_filehash.h"

#include <cstddef>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif

namespace
{

// [rc4l] Copied in fixed-size pieces rather than read whole, since a copy that allocates the file's
// own size is a copy that fails on exactly the files most worth keeping.
bool CopyFileBytes( const char *from, const char *to )
{
	FILE *in = fopen( from, "rb" );
	if ( in == NULL )
		return false;

	FILE *out = fopen( to, "wb" );
	if ( out == NULL )
	{
		fclose( in );
		return false;
	}

	char buffer[64 * 1024];
	bool bOk = true;

	for ( ;; )
	{
		const size_t got = fread( buffer, 1, sizeof( buffer ), in );
		if ( got == 0 )
		{
			bOk = ( ferror( in ) == 0 );
			break;
		}

		if ( fwrite( buffer, 1, got, out ) != got )
		{
			bOk = false;
			break;
		}
	}

	fclose( in );

	// Checked rather than assumed, because a buffered write fails at close as readily as at write
	// and a truncated copy filed under a whole file's digest is the one outcome to never produce.
	if ( fclose( out ) != 0 )
		bOk = false;

	if ( !bOk )
		remove( to );

	return bOk;
}

// [Doruk-Aksoy] The path from the disk's root, so a copy found as "./doom2.wad" is not taken for another folder's next launch.
std::string AbsolutePath( const char *path )
{
#ifdef _WIN32
	char *full = _fullpath( NULL, path, 0 );
#else
	char *full = realpath( path, NULL );
#endif
	const std::string out( full != NULL ? full : path );
	free( full );
	return out;
}

// [Doruk-Aksoy] More copies than anyone keeps, so a list that only ever grew stays small.
const size_t kMaxRecords = 256;

// [Doruk-Aksoy] What the store's list says, read once a launch.
std::vector<zx::IwadRecord> &Records( const std::string &root )
{
	static std::vector<zx::IwadRecord> records = zx::ComputeIwadRecords( zx::ComputeFileText(( root + "/iwads/known.txt" ).c_str( )));
	return records;
}

// [Doruk-Aksoy] The leaf keeps the file's own name, since the engine knows IWADs partly by it.
std::string LeafOf( const char *path )
{
	FString leaf = path;
	FixPathSeperator( leaf );
	const long slash = leaf.LastIndexOf( '/' );
	return std::string(( slash >= 0 ) ? leaf.Mid( slash + 1 ).GetChars( ) : leaf.GetChars( ));
}

// [Doruk-Aksoy] The stored copy the list names for this file, or "" when the file is new, changed, or its copy is gone.
std::string RecordedCopy( const std::string &root, const char *path )
{
	long long size = 0, mtime = 0;
	if ( root.empty( ) || !zx::ComputeFileStamp( path, size, mtime ))
		return std::string( );
	const std::string digest = zx::ComputeIwadRecordedDigest( Records( root ), AbsolutePath( path ), size, mtime );
	const std::string stored = zx::IwadStorePath( root, digest, LeafOf( path ));
	return ( !stored.empty( ) && FileExists( stored.c_str( ))) ? stored : std::string( );
}

} // namespace

namespace zx
{

// [rc4l] Move a store written when the root was the shared ZDoom node cache.
//
// Renamed rather than re-registered, because re-registering means hashing and copying every IWAD
// again and leaving the originals behind as tens of megabytes of orphans nobody will ever find.
//
// One rename of the whole folder, since both roots are under the same per-user directory and so on
// the same volume.
void MigrateLegacyStore( const std::string &currentRoot )
{
	FString legacy = M_GetCachePath( false );
	if ( legacy.IsEmpty( ))
		return;

	FixPathSeperator( legacy );

	const std::string from = std::string( legacy.GetChars( )) + "/" GAMENAME "/core/iwads";
	const std::string to = currentRoot + "/iwads";

	if ( !DirEntryExists( from.c_str( )) || DirEntryExists( to.c_str( )))
		return;

	CreatePath( currentRoot.c_str( ));

	if ( rename( from.c_str( ), to.c_str( )) != 0 )
		return;

	Printf( "IWADs: moved the registered copies into %s\n", to.c_str( ));

	// [rc4l] And the folders the move emptied, so nothing is left looking like a second store.
	// Not remove(), which will not take a directory on Windows.
	const std::string owner = std::string( legacy.GetChars( )) + "/" GAMENAME;
#ifdef _WIN32
	_rmdir(( owner + "/core" ).c_str( ));
	_rmdir( owner.c_str( ));
#else
	rmdir(( owner + "/core" ).c_str( ));
	rmdir( owner.c_str( ));
#endif
}

std::string IwadRegistryRoot( void )
{
	// [rc4l] The same folder the identity keys live in, machine-local rather than the roaming
	// profile that would sync tens of megabytes onto every machine an account touches.
	FString dir = M_GetFuaUserPath( );
	if ( dir.IsEmpty( ))
		return std::string( );

	CreatePath( dir.GetChars( ));

	const std::string root( dir.GetChars( ));

	// [rc4l] Once, on the first ask, so a store written by an earlier build is found rather than
	// rebuilt beside itself.
	static bool bMigrated = false;
	if ( !bMigrated )
	{
		bMigrated = true;
		MigrateLegacyStore( root );
	}

	return root;
}

std::string RegisterIwad( const char *path )
{
	if (( path == NULL ) || ( *path == '\0' ) || !FileExists( path ))
		return std::string( );

	const std::string root = IwadRegistryRoot( );
	if ( root.empty( ))
		return std::string( );

	const std::string recorded = RecordedCopy( root, path );
	if ( !recorded.empty( ))
		return recorded;

	// [Doruk-Aksoy] The stamp before the bytes, so a file changed while it was read is read again next time.
	zx::IwadRecord record = { AbsolutePath( path ), 0, 0, std::string( ) };
	if ( !ComputeFileStamp( path, record.size, record.mtime ))
		return std::string( );

	Printf( "IWADs: reading %s, new or changed since the last launch.\n", path );
	char hex[80];
	if ( !Sha256OfFile( path, hex, sizeof( hex )))
		return std::string( );

	const std::string dest = IwadStorePath( root, hex, LeafOf( path ));
	if ( dest.empty( ))
		return std::string( );

	// Already registered when the destination is there, since it IS the digest.
	if ( !FileExists( dest.c_str( )))
	{
		const std::string dir = IwadStoreDir( root, hex );
		CreatePath( dir.c_str( ));

		if ( !CopyFileBytes( path, dest.c_str( )))
			return std::string( );
	}

	// [Doruk-Aksoy] A list that cannot be saved only costs the next launch this read again.
	record.digest = hex;
	ComputeIwadRecordAdd( Records( root ), record, kMaxRecords );
	ComputeWriteWholeFile( root + "/iwads/known.txt", ComputeIwadRecordsText( Records( root )));
	return dest;
}

bool IwadIsRegistered( const char *path )
{
	return ( path != NULL ) && !RecordedCopy( IwadRegistryRoot( ), path ).empty( );
}

} // namespace zx

// [rc4l] Registering a file by hand, which is how somebody points us at a copy they already own
// rather than waiting for the engine to happen across it.
CCMD( fua_iwadregister )
{
	if ( argv.argc( ) < 2 )
	{
		Printf( "fua_iwadregister <path>: copy an IWAD into the shared store.\n" );
		Printf( "Store: %s/iwads/\n", zx::IwadRegistryRoot( ).c_str( ));
		return;
	}

	const std::string at = zx::RegisterIwad( argv[1] );

	if ( at.empty( ))
		Printf( TEXTCOLOR_RED "Could not register %s\n", argv[1] );
	else
		Printf( "Registered: %s\n", at.c_str( ));
}
