//
// mcp_acsprofile.h -- the native MCP bridge's perf.acsprofile (features/mcp-bridge): acsprofile's script and function
// counts as JSON, with names whole, and while its split is on, each script's runs credited to the class of the actor
// each run started with. Compiled only when FUA_MCP_BRIDGE is ON; when OFF every hook below is an inline no-op.
//
#ifndef MCP_ACSPROFILE_H
#define MCP_ACSPROFILE_H

#include <cstddef>
#include <string>

class FBehavior;
struct PClass;

#ifdef FUA_MCP_BRIDGE

// [MGOOOOOO] Whether script runs are split by caller, so a run reads its activator's class only then.
bool MCP_AcsCaller_On();
// [MGOOOOOO] One run of a module's script, of instr instructions, started with an actor of class caller (null for none).
void MCP_AcsCaller_AddRun( FBehavior *module, int script, const PClass *caller, unsigned int instr );
// [MGOOOOOO] Drops the split's rows, whose modules are being unloaded.
void MCP_AcsCaller_Forget();
// [MGOOOOOO] The reply to perf.acsprofile: reset clears every count first, callers turns the split on (1), off (0) or leaves it (-1), limit keeps each list's top rows (0 for all).
std::string MCP_AcsProfile_Report( bool reset, int callers, size_t limit );

#else

inline bool MCP_AcsCaller_On() { return false; }
inline void MCP_AcsCaller_AddRun( FBehavior *, int, const PClass *, unsigned int ) {}
inline void MCP_AcsCaller_Forget() {}

#endif

#endif
