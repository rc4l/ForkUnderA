// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/framedriver.h"
#include "features/frame/levelrenderer.h"
#include "features/frame/playerview.h"
#include "features/hwrender/backendonly.h"
#include "features/viewsetup/viewsetup.h"   // [rc4l] InstallSpriteView

#include "textures/textures.h"
#include "d_player.h"   // [rc4l] players, whose number a frame is drawn for

namespace zx { namespace frame {

namespace {

struct FFrameDriver : public FLevelRenderer
{
	FRenderer *inner;

	explicit FFrameDriver(FRenderer *r) : inner(r) {}
	~FFrameDriver() { delete inner; }

	void PrecacheTexture(FTexture *tex, int cache) { inner->PrecacheTexture(tex, cache); }

	void RenderView(player_t *player)
	{
		inner->BeginFrame(player);
		BeginPlayerFrame(int(player - players));
		inner->RenderView(player);
	}

	void WriteSavePic(player_t *player, FILE *file, int width, int height) { inner->WriteSavePic(player, file, width, height); }
	void SaveWritten(const char *path) { inner->SaveWritten(path); }
	void RenderTextureView(FCanvasTexture *tex, AActor *viewpoint, int fov) { inner->RenderTextureView(tex, viewpoint, fov); }
	void RenderCameraRecord(FCanvasTexture *tex, int record, int fov) { inner->RenderCameraRecord(tex, record, fov); }
	void ClearBuffer(int color) { inner->ClearBuffer(color); }

	void Init()
	{
		zx::hwrender::ForgetBackendTextures();
		FLevelRenderer::Init();
		zx::viewsetup::InstallSpriteView();
	}

	void RemapVoxels() { inner->RemapVoxels(); }
	void DrawRemainingPlayerSprites() { inner->DrawRemainingPlayerSprites(); }
	void OnModeSet() { inner->OnModeSet(); }
	void ErrorCleanup() { inner->ErrorCleanup(); }
	void SetWindow(int windowSize, int fullWidth, int fullHeight, int stHeight, int trueratio)
	{
		inner->SetWindow(windowSize, fullWidth, fullHeight, stHeight, trueratio);
	}
	void SetupFrame(player_t *player) { inner->SetupFrame(player); }
	void CopyStackedViewParameters() { inner->CopyStackedViewParameters(); }
};

} // namespace

FRenderer *CreateFrameDriver(FRenderer *renderer) { return new FFrameDriver(renderer); }

}} // namespace zx::frame
