// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's entry points for a build without it (the dedicated server): each answers that there is no backend.

#include "features/hwrender/backendonly.h"

#include "c_cvars.h"
#include "c_dispatch.h"
#include "c_console.h"

DIAG_ONLY_CCMD( fua_diligent_scene ) { Printf( "This build has no Diligent backend (-DFUA_DILIGENT=ON).\n" ); }
DIAG_ONLY_CCMD( fua_diligent_bench ) { Printf( "This build has no Diligent backend (-DFUA_DILIGENT=ON).\n" ); }
DIAG_ONLY_CCMD( fua_diligent_scale ) { Printf( "This build has no Diligent backend (-DFUA_DILIGENT=ON).\n" ); }
DIAG_ONLY_CCMD( fua_projdecals_stats ) { Printf( "This build has no Diligent backend (-DFUA_DILIGENT=ON).\n" ); }

class DFrameBuffer;

namespace zx { namespace hwrender {

bool BackendDeviceStarts() { return false; }
bool StandaloneActive() { return false; }
bool TicSpritesSupported() { return false; }
const float *SceneMVP() { return NULL; }
bool ViewMVPNow(float *) { return false; }
bool RenderCameraTexture(const void *, int, int, float, fixed_t, fixed_t, fixed_t, unsigned int, int, float) { return false; }

DFrameBuffer *CreateBackendFrameBuffer(void *, int, int, int, int, bool) { return NULL; }
int BackendPaletteBrightness() { return 0; }
bool OpenBackendOutput(int, int) { return false; }
void ForgetBackendWindow(void *) {}
bool BackendKeepsWindow(void *) { return false; }
bool RunAsGLHelper(int &) { return false; }
void PrecompileUserShaders() {}
int BackendMaxTextureSize() { return 0; }
const char *BackendApiName() { return ""; }
void NoteWorldView() {}
void ForgetBackendTextures() {}
void SettleLevelScene() {}
void QueueMaterialPrecache(const void *, int) {}
void PresentBackendOnly(bool) {}
void PrintDiligentMessages() {}
unsigned char *ReadBackendFrame(int &, int &) { return NULL; }
unsigned char *RenderSavePicture(int, int, float) { return NULL; }
bool RenderSavePictureLater(int, int, float, std::function<void(const unsigned char *, int, int)>) { return false; }

}} // namespace zx::hwrender
