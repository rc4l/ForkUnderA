#ifndef __R_UTIL_H
#define __R_UTIL_H

#include "r_state.h"
//
// Stuff from r_main.h that's needed outside the rendering code.

// Number of diminishing brightness levels.
// There a 0-31, i.e. 32 LUT in the COLORMAP lump.
#define NUMCOLORMAPS			32

extern DCanvas			*RenderTarget;

extern fixed_t			viewx;
extern fixed_t			viewy;
extern fixed_t			viewz;
extern int				viewpitch;
extern float			viewquakeroll;   // [Doruk-Aksoy] degrees the view's quakes roll it by (features/quake)
extern angle_t			viewroll;   // [Doruk-Aksoy] the camera's roll and its view roll (A_SetViewRoll), which features/viewsetup turns the view by

extern "C" int			centerx, centerxwide;
extern "C" int			centery;

extern int				setblocks;

extern fixed_t			viewtancos;
extern fixed_t			viewtansin;
extern fixed_t			FocalTangent;

extern bool				r_NoInterpolate;
extern int				validcount;

extern angle_t			LocalViewAngle;			// [RH] Added to consoleplayer's angle
extern int				LocalViewPitch;			// [RH] Used directly instead of consoleplayer's pitch
extern bool				LocalKeyboardTurner;	// [RH] The local player used the keyboard to turn, so interpolate
extern float			WidescreenRatio;

extern fixed_t			r_TicFrac;
// [rc4l] The blend actors are drawn at this frame, r_TicFrac or a whole tic while the console forces it, worked out once on the main thread since the sprite build runs on the job threads.
extern fixed_t			r_ActorFrac;
extern DWORD			r_FrameTime;
// [rc4l] The lens the frame's player view is drawn with, worked out once a frame before any renderer draws it.
struct FViewLens { float fov, ratio, fovRatio; };
extern FViewLens		r_viewLens;
// [rc4l] Counts frames, so what steps once a frame (the weapon bob's smoothing) steps once however many renderers ask.
extern unsigned			r_frameSerial;
extern int				extralight;
extern unsigned int		R_OldBlend;

const int				r_Yaspect = 200;	// Why did I make this a variable? It's never set anywhere.

//==========================================================================
//
// R_PointOnSide
//
// Traverse BSP (sub) tree, check point against partition plane.
// Returns side 0 (front/on) or 1 (back).
//
// [RH] inlined, stripped down, and made more precise
//
//==========================================================================

// [Doruk-Aksoy] R_PointOnSide's test on a partition given by its fields, so features/bspgrid's compact copy of a tree answers the same.
inline int R_PointOnPartition (fixed_t x, fixed_t y, fixed_t nx, fixed_t ny, fixed_t ndx, fixed_t ndy)
{
	return DMulScale32 (y-ny, ndx, nx-x, ndy) > 0;
}

inline int R_PointOnSide (fixed_t x, fixed_t y, const node_t *node)
{
	return R_PointOnPartition (x, y, node->x, node->y, node->dx, node->dy);
}

angle_t R_PointToAngle2 (fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2);
inline angle_t R_PointToAngle (fixed_t x, fixed_t y) { return R_PointToAngle2 (viewx, viewy, x, y); }
subsector_t *R_PointInSubsector (fixed_t x, fixed_t y);
fixed_t R_PointToDist2 (fixed_t dx, fixed_t dy);
void R_ResetViewInterpolation ();
void R_SetViewSize (int blocks);
void R_SetFOV (float fov);
float R_GetFOV ();
void R_SetupFrame (AActor * camera);
void R_SetupFrameFromRecord (int record, bool interpolateLive);
extern bool r_liveInterpolated;   // [rc4l] whether the last R_SetupFrame moved the live game
void R_RestoreLiveInterpolation ();   // [rc4l] puts back what it moved   // [rc4l] features/gamecopy: from the render copy's record of the camera, the live game moved too for GL
void R_SetViewAngle ();

// Called by startup code.
void R_Init (void);
void R_ExecuteSetViewSize (void);

// Called by M_Responder.
void R_SetViewSize (int blocks);
void R_SetWindow (int windowSize, int fullWidth, int fullHeight, int stHeight);


extern void R_FreePastViewers ();
extern void R_ClearPastViewer (AActor *actor);
extern void R_ClearPastViewerId (unsigned int id);   // [rc4l] by the render copy id
namespace zx { namespace portaltable { struct PortalViewCrossing; } }
extern void R_AddViewCrossing (unsigned int id, const zx::portaltable::PortalViewCrossing &crossing);	// [Doruk-Aksoy] the camera with this render copy id went through a line portal
extern unsigned int R_CrossingViewer ();	// [Doruk-Aksoy] the render copy id of the camera this frame's view follows through a portal, whose body is not drawn, 0 none

// This list keeps track of the cameras that draw into canvas textures.
struct FCanvasTextureInfo
{
	FCanvasTextureInfo *Next;
	TObjPtr<AActor> Viewpoint;
	FCanvasTexture *Texture;
	FTextureID PicNum;
	int FOV;

	static void Add (AActor *viewpoint, FTextureID picnum, int fov);
	static void UpdateAll ();
	static void EmptyList ();
	static void Serialize (FArchive &arc);
	static void Mark();
	// [rc4l] Read-only access to the camera textures, which the render copy takes (features/gamecopy).
	static FCanvasTextureInfo *GetList() { return List; }

	// [BC]
	static void UpdateToClient( ULONG ulClient );

private:
	static FCanvasTextureInfo *List;
};


#endif
