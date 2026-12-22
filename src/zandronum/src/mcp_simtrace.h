//
// mcp_simtrace.h -- sim event tracer for the native MCP bridge (features/mcp-bridge). Records
// every damage, kill and spawn with (tic, class, position) while armed, then writes a plain-text
// trace file. Diffing two runs' traces names the exact event that shifts between them -- built to
// corner the Complex Doom kill-storm nondeterminism, where a whole death event moves by a tic
// depending on how many frames ran between sim tics. Compiled only when FUA_MCP_BRIDGE is ON;
// when OFF every anchor is an inline no-op (same pattern as mcp_ticprof.h), and
// even when ON each anchor is one bool test while disarmed.
//
#ifndef MCP_SIMTRACE_H
#define MCP_SIMTRACE_H

class AActor;

#ifdef FUA_MCP_BRIDGE

#include <string>

// [MGOOOOOO] With journal, the trace also writes each actor's look as it changes, each actor's end, and each hit's outcome (features/mcp-bridge/computation/simjournal_compute.h).
void MCP_SimTrace_Arm( int tics, const char *path, bool journal = false );
// [rc4l] The sim's fingerprint: level clock, optionally every RNG stream, each actor's transform, motion, health and animation, and each sector's planes and light; lights are left out, their population following the renderer.
unsigned long long MCP_StateHash( bool withRng );
void MCP_SimTrace_TicDone();                       // advances/finishes the capture window
void MCP_SimTrace_Damage( AActor *target, AActor *inflictor, int damage );
// [MGOOOOOO] What P_DamageMobj did with a hit: dealt is its result, -1 when it refused the hit.
void MCP_SimTrace_DamageDone( AActor *target, AActor *inflictor, AActor *source, int asked, const char *mod, int flags, int dealt );
void MCP_SimTrace_Kill( AActor *victim, AActor *source );
void MCP_SimTrace_Spawn( AActor *spawned );
bool MCP_SimTrace_ReportReady( std::string &json ); // true once when the file is written

#else

inline void MCP_SimTrace_Damage( AActor *, AActor *, int ) {}
inline void MCP_SimTrace_DamageDone( AActor *, AActor *, AActor *, int, const char *, int, int ) {}
inline void MCP_SimTrace_Kill( AActor *, AActor * ) {}
inline void MCP_SimTrace_Spawn( AActor * ) {}
inline void MCP_SimTrace_TicDone() {}

#endif

#endif
