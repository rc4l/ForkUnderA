#include "r_defs.h"
#include "r_state.h"
#include "v_video.h"

#include "features/materials/textureinfo.h"

#ifdef NO_GL
// [Doruk-Aksoy] Brightness, contrast, the light, filter and night vision settings, the savegame's fog values and UncacheGL live in shared code now (v_palette.cpp, features/rendersettings, features/materials).

void gl_CleanLevelData()
{
}

void gl_PreprocessLevel()
{
}

// [rc4l] Takes the cache layer that c74fcda (staircase flight 17) added to the declaration. The stub
// kept the old nullary signature for weeks because NO_GL is only reached by a SERVERONLY build and
// nothing in CI made one.
void FTexture::PrecacheGL(int cache)
{
}

// [rc4l] A build without GL has no GL frame buffer, so only the backend's draws the screen.
class DFrameBuffer;
DFrameBuffer *I_CreateGLFrameBuffer(int, int, bool)
{
	return NULL;
}

#endif
