//
// mcp_simtrace.cpp -- sim event tracer for the native MCP bridge. See mcp_simtrace.h.
//
// Trace lines are plain text, one event per line, stable across runs of a deterministic sim:
//   <tic> D <targetclass> <x> <y> <z> <damage> <inflictorclass>
//   <tic> K <victimclass> <x> <y> <z> <sourceclass>
//   <tic> S <class> <x> <y> <z>
//   <tic> H <hash>                     the sim's fingerprint once the tic has run (MCP_StateHash, world scope)
//   <tic> R|A|P|L|T <hash>             [rc4l] the game's random streams, ACS variables, players, seen bits, and lights, sequences and quakes
//   <tic> r <crc>:<index> ...          [Doruk-Aksoy] each stream the R hash folds that moved since the last traced tic
// [MGOOOOOO] Armed with journal, also (features/mcp-bridge/computation/simjournal_compute.h), actors numbered in the order the trace first meets them:
//   <tic> J <serial> <class> <sprite> <frame> <translation> <style> <alpha> <x> <y> <z>   an actor new or shown differently once the tic has run
//   <tic> X <serial>                   an actor gone
//   <tic> d <class>#<serial> <x> <y> <z> <asked> <dealt> <health> <type> <flags> <inflictor>#<serial> <source>#<serial>   a hit's outcome
// Coordinates are whole map units. The first differing H line names the tic two runs diverged at,
// and the first differing event line the event that shifted.
//

#ifdef FUA_MCP_BRIDGE

#include "mcp_simtrace.h"
#include "actor.h"
#include "doomstat.h"
#include "g_level.h"
#include "c_dispatch.h"
#include "dthinker.h"
#include "m_random.h"
#include "r_defs.h"
#include "r_state.h"
#include "features/mcp-bridge/computation/mcprpc_compute.h"
#include "features/mcp-bridge/computation/streammoves_compute.h"
#include "features/mcp-bridge/computation/simjournal_compute.h"
#include "d_player.h"
#include "m_crc32.h"
#include "p_pspr.h"
#include "s_sndseq.h"
#include "statnums.h"
#include "g_shared/a_sharedglobal.h"
#include "g_shared/a_pickups.h"
#include "features/dynlights/dynlight.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>

namespace
{
	bool g_armed;
	int g_ticsLeft;
	std::string g_path;
	std::vector<std::string> g_lines;
	std::string g_report;
	bool g_reportReady;
	// [MGOOOOOO] The journal: whether it is on, each actor's serial, the last serial given and the looks last written.
	bool g_journal;
	std::unordered_map<const AActor *, uint32_t> g_serials;
	uint32_t g_lastSerial;
	zx::mcp::JournalLooks g_looks;

	// [MGOOOOOO] An actor's journal serial, given the first time the trace meets it; 0 for none.
	uint32_t SerialOf( const AActor *a )
	{
		if ( a == NULL )
			return 0;
		const std::unordered_map<const AActor *, uint32_t>::const_iterator it = g_serials.find( a );
		return it != g_serials.end() ? it->second : ( g_serials[a] = ++g_lastSerial );
	}

	// [MGOOOOOO] An actor's class name, empty for none.
	std::string ClassOf( const AActor *a )
	{
		return ( a != NULL && a->GetClass() ) ? a->GetClass()->TypeName.GetChars() : "";
	}

	void Append( const char *kind, AActor *a, AActor *other, int damage, bool withDamage )
	{
		if ( !g_armed || a == NULL )
			return;
		char buf[256];
		const char *acls = a->GetClass() ? a->GetClass()->TypeName.GetChars() : "?";
		const char *ocls = ( other != NULL && other->GetClass() ) ? other->GetClass()->TypeName.GetChars() : "-";
		if ( withDamage )
			snprintf( buf, sizeof buf, "%d %s %s %d %d %d %d %s", level.time, kind, acls,
				a->x >> FRACBITS, a->y >> FRACBITS, a->z >> FRACBITS, damage, ocls );
		else
			snprintf( buf, sizeof buf, "%d %s %s %d %d %d %s", level.time, kind, acls,
				a->x >> FRACBITS, a->y >> FRACBITS, a->z >> FRACBITS, ocls );
		g_lines.push_back( buf );
	}
}

unsigned long long ACS_StateHash ();

namespace
{
	uint64_t MixFloat( uint64_t h, float f )
	{
		uint32_t bits;
		memcpy( &bits, &f, sizeof bits );
		return zx::mcp::FnvMixU64( h, bits );
	}

	// [Doruk-Aksoy] The name CRCs of the streams the frames and the audio advance (ComputeFrameRandomStreams).
	const std::vector<uint32_t> &FrameStreamCrcs()
	{
		static std::vector<uint32_t> crcs;
		if ( crcs.empty() )
			for ( const std::string &name : zx::mcp::ComputeFrameRandomStreams() )
				crcs.push_back( CalcCRC32( (const BYTE *)name.c_str(), (unsigned int)name.size() ) );
		return crcs;
	}

	// [Doruk-Aksoy] Every random stream's place, in the list's order.
	std::vector<zx::mcp::StreamPlace> StreamPlacesNow()
	{
		std::vector<zx::mcp::StreamPlace> now;
		FRandom::StaticEnumStates( []( DWORD crc, unsigned int idx, DWORD u0, void *ctx )
		{
			const zx::mcp::StreamPlace place = { (uint32_t)crc, (uint32_t)idx, (uint32_t)u0 };
			static_cast<std::vector<zx::mcp::StreamPlace> *>( ctx )->push_back( place );
		}, &now );
		return now;
	}

	// [rc4l] Every random stream's place but those the frames advance, which vary with the frame rate: M_Random and every stream the sim and the HUD draw from.
	uint64_t RandomHash()
	{
		uint64_t h = zx::mcp::FnvInit();
		for ( const zx::mcp::StreamPlace &s : StreamPlacesNow() )
		{
			if ( zx::mcp::ComputeFrameStream( s.crc, FrameStreamCrcs() ) )
				continue;
			h = zx::mcp::FnvMixU64( h, s.crc );
			h = zx::mcp::FnvMixU64( h, s.idx );
			h = zx::mcp::FnvMixU64( h, s.u0 );
		}
		return h;
	}

	// [Doruk-Aksoy] Each stream's place at the end of the last traced tic.
	zx::mcp::StreamPlaces g_lastStreams;

	// [rc4l] What the game holds of each player that a mod or the view reads: its camera, field of view, light and colormap, blends and counters, cheats and its weapon's layers.
	uint64_t PlayerHash()
	{
		uint64_t h = zx::mcp::FnvInit();
		for ( int i = 0; i < MAXPLAYERS; i++ )
		{
			if ( !playeringame[i] )
				continue;
			player_t &p = players[i];
			AActor *camera = p.camera;
			h = zx::mcp::FnvMixU64( h, (uint64_t)i );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)( camera == NULL ? -2 : camera == p.mo ? -1 : camera->tid ) );
			h = MixFloat( h, p.FOV );
			h = MixFloat( h, p.DesiredFOV );
			h = zx::mcp::FnvMixU64( h, (uint64_t)p.viewz );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.extralight );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.fixedcolormap );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.fixedlightlevel );
			h = MixFloat( h, p.BlendR );
			h = MixFloat( h, p.BlendG );
			h = MixFloat( h, p.BlendB );
			h = MixFloat( h, p.BlendA );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.damagecount );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.bonuscount );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.poisoncount );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.hazardcount );
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)p.cheats );
			h = zx::mcp::FnvMixU64( h, (uint64_t)p.playerstate );
			h = zx::mcp::FnvMixU64( h, (uint64_t)p.bob );
			h = zx::mcp::FnvMixU64( h, (uint64_t)p.WeaponState );
			const char *weapon = p.ReadyWeapon != NULL ? p.ReadyWeapon->GetClass()->TypeName.GetChars() : "";
			h = zx::mcp::FnvMixU64( h, CalcCRC32( (const BYTE *)weapon, (unsigned int)strlen( weapon ) ) );
			for ( unsigned int l = 0; l < p.psprites.Size(); l++ )
			{
				const pspdef_t &psp = p.psprites.Element( l );
				h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)psp.layer );
				h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)( psp.state != NULL ? psp.sprite : -1 ) );
				h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)psp.frame );
				h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)psp.tics );
				h = zx::mcp::FnvMixU64( h, (uint64_t)psp.sx );
				h = zx::mcp::FnvMixU64( h, (uint64_t)psp.sy );
			}
		}
		return h;
	}

	// [rc4l] The seen bits on the live map, which the walks set between tics and the automap, saves and bots read.
	uint64_t SeenHash()
	{
		uint64_t h = zx::mcp::FnvInit();
		for ( int i = 0; i < numlines; i++ ) h = zx::mcp::FnvMixU64( h, (uint64_t)lines[i].flags );
		for ( int i = 0; i < numsectors; i++ ) h = zx::mcp::FnvMixU64( h, (uint64_t)sectors[i].MoreFlags );
		for ( int i = 0; i < numsubsectors; i++ ) h = zx::mcp::FnvMixU64( h, (uint64_t)subsectors[i].flags );
		return h;
	}

	// [rc4l] The thinkers the world hash leaves out: dynamic lights, which attach as actors change state, sound sequences and quakes.
	uint64_t OtherThinkersHash()
	{
		uint64_t h = zx::mcp::FnvInit();
		TThinkerIterator<AActor> lights( STAT_DLIGHT );
		AActor *light;
		while ( ( light = lights.Next() ) != NULL )
		{
			h = zx::mcp::FnvMixU64( h, (uint64_t)light->x );
			h = zx::mcp::FnvMixU64( h, (uint64_t)light->y );
			h = zx::mcp::FnvMixU64( h, (uint64_t)light->z );
			for ( int a = 0; a < 5; a++ ) h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)light->args[a] );
		}
		for ( DSeqNode *node = DSeqNode::FirstSequence(); node != NULL; node = node->NextSequence() )
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)node->GetModeNum() );
		TThinkerIterator<DEarthquake> quakes( STAT_EARTHQUAKE );
		DEarthquake *quake;
		while ( ( quake = quakes.Next() ) != NULL )
		{
			h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)quake->m_Countdown );
			// [Doruk-Aksoy] The intensities as the wire's 256ths, whole numbers a trace compares exactly.
			for ( int k = 0; k < 3; k++ )
				h = zx::mcp::FnvMixU64( h, (uint64_t)(int64_t)zx::quake::ComputeWireIntensity( quake->m_Intensity[k] ));
		}
		return h;
	}
}

unsigned long long MCP_StateHash( bool withRng )
{
	using namespace zx::mcp;
	uint64_t h = FnvInit();
	h = FnvMixU64( h, (uint64_t)level.time );
	if ( withRng )
		h = FnvMixU64( h, (uint64_t)FRandom::StaticSumSeeds() );
	if ( gamestate != GS_LEVEL )
		return h;
	const PClass *lightcls = PClass::FindClass( "DynamicLight" );
	TThinkerIterator<AActor> it;
	AActor *mo;
	while ( ( mo = it.Next() ) != NULL )
	{
		if ( lightcls != NULL && mo->IsKindOf( lightcls ) )
			continue;
		h = FnvMixU64( h, (uint64_t)mo->x );
		h = FnvMixU64( h, (uint64_t)mo->y );
		h = FnvMixU64( h, (uint64_t)mo->z );
		h = FnvMixU64( h, (uint64_t)mo->angle );
		h = FnvMixU64( h, (uint64_t)mo->health );
		h = FnvMixU64( h, (uint64_t)mo->velx );
		h = FnvMixU64( h, (uint64_t)mo->vely );
		h = FnvMixU64( h, (uint64_t)mo->velz );
		h = FnvMixU64( h, (uint64_t)mo->tics );
		h = FnvMixU64( h, (uint64_t)mo->sprite );
		h = FnvMixU64( h, (uint64_t)mo->frame );
	}
	for ( int i = 0; i < numsectors; i++ )
	{
		h = FnvMixU64( h, (uint64_t)sectors[i].floorplane.d );
		h = FnvMixU64( h, (uint64_t)sectors[i].ceilingplane.d );
		h = FnvMixU64( h, (uint64_t)sectors[i].lightlevel );
	}
	return h;
}

// [MGOOOOOO] Every actor the renderer could draw once the tic has run, lights and carried items left out, with its look and position.
static std::vector<zx::mcp::JournalActor> JournalActorsNow()
{
	std::vector<zx::mcp::JournalActor> now;
	const PClass *lightcls = PClass::FindClass( "DynamicLight" );
	TThinkerIterator<AActor> it;
	AActor *mo;
	while ( ( mo = it.Next() ) != NULL )
	{
		if ( lightcls != NULL && mo->IsKindOf( lightcls ) )
			continue;
		if ( mo->IsKindOf( RUNTIME_CLASS( AInventory ) ) && static_cast<AInventory *>( mo )->Owner != NULL )
			continue;
		zx::mcp::JournalActor a;
		a.serial = SerialOf( mo );
		a.look.cls = ClassOf( mo );
		a.look.sprite = ( mo->sprite >= 0 && (unsigned)mo->sprite < sprites.Size() ) ? std::string( sprites[mo->sprite].name, strnlen( sprites[mo->sprite].name, 4 ) ) : std::string( "?" );
		a.look.frame = mo->frame;
		a.look.translation = mo->Translation;
		a.look.style = mo->RenderStyle.AsDWORD;
		a.look.alpha = static_cast<int>( mo->alpha );
		a.x = static_cast<int>( mo->x >> FRACBITS );
		a.y = static_cast<int>( mo->y >> FRACBITS );
		a.z = static_cast<int>( mo->z >> FRACBITS );
		now.push_back( a );
	}
	return now;
}

void MCP_SimTrace_Arm( int tics, const char *path, bool journal )
{
	g_journal = journal;
	g_serials.clear();
	g_lastSerial = 0;
	g_looks.clear();
	g_ticsLeft = tics < 1 ? 1 : tics;
	g_path = path ? path : "";
	g_lines.clear();
	g_lastStreams.clear();
	g_reportReady = false;
	g_armed = true;
}

void MCP_SimTrace_Damage( AActor *target, AActor *inflictor, int damage )
{
	Append( "D", target, inflictor, damage, true );
}

void MCP_SimTrace_DamageDone( AActor *target, AActor *inflictor, AActor *source, int asked, const char *mod, int flags, int dealt )
{
	if ( !g_armed || !g_journal || target == NULL )
		return;
	zx::mcp::DamageOutcome d;
	d.target = ClassOf( target );
	d.inflictor = ClassOf( inflictor );
	d.source = ClassOf( source );
	d.mod = mod != NULL ? mod : "";
	d.targetSerial = SerialOf( target );
	d.inflictorSerial = SerialOf( inflictor );
	d.sourceSerial = SerialOf( source );
	d.x = static_cast<int>( target->x >> FRACBITS );
	d.y = static_cast<int>( target->y >> FRACBITS );
	d.z = static_cast<int>( target->z >> FRACBITS );
	d.asked = asked;
	d.dealt = dealt;
	d.health = target->health;
	d.flags = (uint32_t)flags;
	g_lines.push_back( zx::mcp::ComputeDamageLine( level.time, d ) );
}

void MCP_SimTrace_Kill( AActor *victim, AActor *source )
{
	Append( "K", victim, source, 0, false );
}

void MCP_SimTrace_Spawn( AActor *spawned )
{
	// [MGOOOOOO] A new actor takes a new serial, even where it reuses a gone actor's memory.
	if ( g_armed && g_journal && spawned != NULL )
		g_serials[spawned] = ++g_lastSerial;
	Append( "S", spawned, NULL, 0, false );
}

void MCP_SimTrace_TicDone()
{
	if ( !g_armed )
		return;
	// Only count tics where the sim actually advanced -- gametic keeps running
	// while paused (menus, stepped-mode gaps) and must not burn the window.
	static int lastLevelTime = -1;
	if ( level.time == lastLevelTime )
		return;
	lastLevelTime = level.time;
	char hash[64];
	snprintf( hash, sizeof hash, "%d H %llu", level.time, MCP_StateHash( false ) );
	g_lines.push_back( hash );
	if ( gamestate == GS_LEVEL )
	{
		const struct { char kind; unsigned long long value; } more[] = {
			{ 'R', RandomHash() }, { 'A', ACS_StateHash() }, { 'P', PlayerHash() }, { 'L', SeenHash() }, { 'T', OtherThinkersHash() } };
		for ( const auto &m : more )
		{
			snprintf( hash, sizeof hash, "%d %c %llu", level.time, m.kind, m.value );
			g_lines.push_back( hash );
		}
		snprintf( hash, sizeof hash, "%d r", level.time );
		g_lines.push_back( hash + zx::mcp::ComputeStreamMoves( StreamPlacesNow(), FrameStreamCrcs(), g_lastStreams ) );
		if ( g_journal )
			for ( const std::string &line : zx::mcp::ComputeJournalLines( level.time, JournalActorsNow(), g_looks ) )
				g_lines.push_back( line );
	}
	if ( --g_ticsLeft > 0 )
		return;

	g_armed = false;
	unsigned int written = 0;
	FILE *f = g_path.empty() ? NULL : fopen( g_path.c_str(), "w" );
	if ( f != NULL )
	{
		for ( size_t i = 0; i < g_lines.size(); ++i )
		{
			fputs( g_lines[i].c_str(), f );
			fputc( '\n', f );
		}
		written = (unsigned int)g_lines.size();
		fclose( f );
	}
	char buf[512];
	snprintf( buf, sizeof buf, "{\"events\":%u,\"path\":\"%s\",\"written\":%s}",
		(unsigned int)g_lines.size(), g_path.c_str(), f != NULL ? "true" : "false" );
	g_report = buf;
	g_reportReady = true;
	g_lines.clear();
}

// [rc4l] Arms the trace from the console or the command line, so a run started with +fua_simtrace is traced from its first tic.
// [rc4l] Unsafe, since it writes wherever it is told (features/command-safety).
UNSAFE_CCMD( fua_simtrace )
{
	if ( argv.argc() < 3 )
	{
		Printf( "fua_simtrace <tics> <file> [journal]: every damage, kill and spawn and each tic's fingerprint for that many tics; journal adds each actor's looks and end and each hit's outcome\n" );
		return;
	}
	MCP_SimTrace_Arm( atoi( argv[1] ), argv[2], argv.argc() > 3 && stricmp( argv[3], "journal" ) == 0 );
}

bool MCP_SimTrace_ReportReady( std::string &json )
{
	if ( !g_reportReady )
		return false;
	json = g_report;
	g_reportReady = false;
	return true;
}

#endif // FUA_MCP_BRIDGE
