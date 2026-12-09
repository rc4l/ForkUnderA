// [rc4l] Null renderer for the dedicated server.
//
// The software renderer (FSoftwareRenderer) has been removed to shed the
// BUILD-engine licensed code, so a client renders through the backend's
// FRenderer. The dedicated server (SERVERONLY) never renders anything, but it
// still needs *a* concrete FRenderer. This header-only class provides trivial no-op
// implementations of the pure virtuals so the server links and runs.

#ifndef __R_NULLRENDERER_H
#define __R_NULLRENDERER_H

#include "r_renderer.h"
#include "features/postprocess/postprocess.h"   // [Doruk-Aksoy] ReadPostProcessDeclarations
#include "features/gldefs/gldefs.h"   // [Doruk-Aksoy] gl_GameDefsLump
#include "features/actormaterials/actormaterials.h"   // [Doruk-Aksoy] ReadDeclarations
#include "features/attach-light/attachlight.h"   // [Doruk-Aksoy] ReadLightNames

struct FNullRenderer : public FRenderer
{
	bool UsesColormap() const { return false; }
	void PrecacheTexture(FTexture *tex, int cache) {}
	void RenderView(player_t *player) {}
	void WriteSavePic(player_t *player, FILE *file, int width, int height) {}
	int GetMaxViewPitch(bool down) { return 56; }
	void ClearBuffer(int color) {}
	// [Doruk-Aksoy] A dedicated server reads GLDEFS's post-process shaders alone, so it ignores a script's undeclared names as a client does.
	// [Doruk-Aksoy] ...and its fua_Material declarations, so it refuses the same actor material names.
	// [Doruk-Aksoy] ...and its light names, so A_AttachLightDef answers as a client's does.
	void Init()
	{
		zx::postprocess::ReadPostProcessDeclarations(gl_GameDefsLump());
		zx::actormaterials::ReadDeclarations(gl_GameDefsLump());
		zx::attachlight::ReadLightNames(gl_GameDefsLump());
	}
	void RenderTextureView(FCanvasTexture *tex, AActor *viewpoint, int fov) {}
	sector_t *FakeFlat(sector_t *sec, sector_t *tempsec, int *floorlightlevel, int *ceilinglightlevel, bool back)
	{
		return sec;
	}
};

#endif
