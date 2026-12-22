//
// mcp_acsprofile.cpp -- the native MCP bridge's perf.acsprofile. See mcp_acsprofile.h.
//
// [MGOOOOOO] The split costs nothing until it is turned on; acsprofile_compute keeps the tallies, orders the rows and writes the JSON.
//

#ifdef FUA_MCP_BRIDGE

#include "mcp_acsprofile.h"
#include "features/mcp-bridge/computation/acsprofile_compute.h"
#include "doomdef.h"
#include "dobject.h"
#include "m_swap.h"
#include "p_acs.h"

namespace
{
	bool g_callersOn;
	zx::mcp::AcsCallerTable g_callers;

	// [MGOOOOOO] A script as acsprofile names it: its number, or its name in quotes.
	std::string ScriptName( const FBehavior *module, int index )
	{
		const ScriptPtr *ptr = module->GetScriptPtr( index );
		return ptr != NULL ? std::string( FBehavior::RepresentScript( ptr->Number ).GetChars() ) : std::to_string( index );
	}

	// [MGOOOOOO] A function's name from its module's FNAM chunk, as acsprofile prints it.
	std::string FunctionName( const FBehavior *module, int index )
	{
		const DWORD *fnames = (const DWORD *)module->FindChunk( MAKE_ID( 'F', 'N', 'A', 'M' ) );
		if ( fnames != NULL && index >= 0 && index < (int)LittleLong( fnames[2] ) )
			return (const char *)( fnames + 2 ) + LittleLong( fnames[3 + index] );
		return "Function " + std::to_string( index );
	}

	// [MGOOOOOO] Every profile as a named row, its top rows by instructions.
	std::vector<zx::mcp::AcsProfileRow> Top( TArray<ProfileCollector> &profiles, bool functions, size_t limit )
	{
		std::vector<zx::mcp::AcsProfileRow> rows;
		for ( unsigned int i = 0; i < profiles.Size(); ++i )
		{
			const ProfileCollector &p = profiles[i];
			zx::mcp::AcsTally tally;
			tally.total = p.ProfileData->TotalInstr;
			tally.runs = p.ProfileData->NumRuns;
			tally.min = p.ProfileData->MinInstrPerRun;
			tally.max = p.ProfileData->MaxInstrPerRun;
			rows.push_back( { p.Module->GetModuleName(), functions ? FunctionName( p.Module, p.Index ) : ScriptName( p.Module, p.Index ), "", tally } );
		}
		return zx::mcp::ComputeAcsProfileTop( rows, limit );
	}
}

bool MCP_AcsCaller_On()
{
	return g_callersOn;
}

void MCP_AcsCaller_AddRun( FBehavior *module, int script, const PClass *caller, unsigned int instr )
{
	if ( g_callersOn )
		zx::mcp::ComputeAcsTallyAdd( g_callers[zx::mcp::AcsCallerKey{ module, script, caller }], instr );
}

void MCP_AcsCaller_Forget()
{
	g_callers.clear();
}

std::string MCP_AcsProfile_Report( bool reset, int callers, size_t limit )
{
	TArray<ProfileCollector> scripts, functions;
	ArrangeScriptProfiles( scripts );
	ArrangeFunctionProfiles( functions );
	if ( reset )
	{
		ClearProfiles( scripts );
		ClearProfiles( functions );
		g_callers.clear();
	}
	if ( callers >= 0 )
		g_callersOn = callers != 0;
	std::vector<zx::mcp::AcsProfileRow> split;
	for ( const auto &entry : g_callers )
	{
		const FBehavior *module = static_cast<const FBehavior *>( entry.first.module );
		const PClass *cls = static_cast<const PClass *>( entry.first.caller );
		split.push_back( { module->GetModuleName(), ScriptName( module, entry.first.script ), cls != NULL ? cls->TypeName.GetChars() : "", entry.second } );
	}
	return zx::mcp::ComputeAcsProfileJson( g_callersOn, Top( scripts, false, limit ), Top( functions, true, limit ),
		zx::mcp::ComputeAcsProfileTop( split, limit ) );
}

#endif
