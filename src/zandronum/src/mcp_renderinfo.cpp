//
// mcp_renderinfo.cpp -- console command dumping renderer / video / HUD state
// (overlay file). Read-only inspection: active backend, screen size,
// 3D viewport rect, status bar Y, plus a few render/HUD cvars. Output is one
// key=value per line (values may contain spaces), captured by the MCP bridge.
//
// Groundwork for renderer/UI inspection and splitscreen development -- the
// renderer is already per-player (Renderer->RenderView(player)), so observing
// the viewport rect + backend is what a future split-view loop needs to verify.
//
#include "doomtype.h"
#include "c_dispatch.h"
#include "c_cvars.h"
#include "v_video.h"
#include "r_main.h"
#include "r_state.h"
#include "st_stuff.h"
#include "features/hwrender/backendonly.h"   // [rc4l] BackendOnly
#include "features/levelmesh/staticmesh.h"   // [Doruk-Aksoy] DynVertexCeiling
#include "features/mcp-bridge/computation/renderinfo_compute.h"   // [rc4l] ComputeRendererName

extern int currentrenderer;

static void PrintCVar( const char *name )
{
	FBaseCVar *cvar = FindCVar( name, NULL );
	if ( cvar != NULL )
		Printf( "%s=%s\n", name, cvar->GetGenericRep( CVAR_String ).String );
}

CCMD( dumprenderer )
{
	Printf( "MCP_RENDERER\n" );
	Printf( "renderer=%s\n", zx::mcp::ComputeRendererName( zx::hwrender::BackendOnly( ), currentrenderer ) );
	// [rc4l] Which API that backend's device runs on, so a -webgpu launch that came up on Vulkan says so.
	Printf( "backend_api=%s\n", zx::hwrender::BackendApiName( ) );
	// [Doruk-Aksoy] Every API this build has, so a test knows which fallbacks it can walk.
	Printf( "backend_apis_built=%s\n", zx::hwrender::ComputeBuiltApiList( zx::hwrender::BuiltBackendApis( ) ).c_str( ) );
	// [Doruk-Aksoy] The most vertices the backend's per-frame stream holds, set from the device's storage buffers; models past it are counted in levelmesh/dyn_dropped.
	Printf( "dyn_vertex_ceiling=%u\n", zx::levelmesh::DynVertexCeiling( ) );

	if ( screen != NULL )
	{
		Printf( "screen_width=%d\n", screen->GetWidth() );
		Printf( "screen_height=%d\n", screen->GetHeight() );
	}

	Printf( "view_x=%d\n", viewwindowx );
	Printf( "view_y=%d\n", viewwindowy );
	Printf( "view_width=%d\n", viewwidth );
	Printf( "view_height=%d\n", viewheight );
	Printf( "statusbar_y=%d\n", ST_Y );

	static const char *const cvars[] = {
		"vid_renderer", "fullscreen", "vid_vsync", "vid_defwidth", "vid_defheight",
		"screenblocks", "st_scale", "hud_scale", "hud_althud", "crosshair", NULL
	};
	for ( int i = 0; cvars[i] != NULL; i++ )
		PrintCVar( cvars[i] );
}
