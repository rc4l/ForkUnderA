// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The renderer of a launch without GL: the engine's view through features/frame, on the level, light and fog half both renderers share.

#include "features/hwrender/backendonly.h"
#include "features/gamecopy/gamecopy.h"   // [rc4l] FillNow
#include "features/gamecopy/players.h"    // [rc4l] the camera a save picture is taken from
#include "features/frame/framedriver.h"
#include "features/frame/levelrenderer.h"
#include "features/frame/playerview.h"
#include "features/frame/standaloneframe.h"   // [rc4l] the camera's own scene
#include "features/levelmesh/flatmesh.h"      // [rc4l] EnterScene, LeaveScene
#include "features/viewsetup/viewsetup.h"   // [rc4l] InstallSpriteView
#include "features/draw2d/screenblend.h"     // [rc4l] the screen's tint over the save picture
#include "features/draw2d/computation/screenblend_compute.h"
#include "templates.h"                       // [rc4l] clamp, which gl_lightdata.h uses without including
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "r_utility.h"                       // [rc4l] viewsector, FieldOfView

#include "d_player.h"
#include "m_png.h"
#include "m_misc.h"                          // [rc4l] M_WriteFile
#include "features/hwrender/computation/savepicture_compute.h"
#include "features/fileio/computation/readfile_compute.h"
#include "features/net-session/netrole.h"    // [Doruk-Aksoy] IsServer, a -host server drawing nothing
#include "r_nullrenderer.h"                  // [Doruk-Aksoy] FNullRenderer
#include <string>
#include <vector>
#include "textures/textures.h"
#include "features/materials/materials.h"

namespace {

// [rc4l] The screen's tint over a picture, as GL's WriteSavePic puts it there.
static void TintPicture(const std::vector<zx::draw2d::ScreenFill> &fills, unsigned char *rgb, int pixels)
{
	for (const zx::draw2d::ScreenFill &f : fills)
		zx::draw2d::ComputeApplyScreenFill(f.r, f.g, f.b, f.a, f.multiply, rgb, pixels);
}

// [rc4l] The save picture a device reads back only after its save is written: the request's number, the save it goes in once G_DoSaveGame names it, and the screen's tint at the save.
struct LaterSavePicture
{
	unsigned serial = 0;
	bool pending = false;
	std::string path;
	std::vector<zx::draw2d::ScreenFill> fills;
};
static LaterSavePicture g_laterPicture;

// [rc4l] The picture is back: tinted, made a PNG and put in place of the save's placeholder, unless a newer save asked since or this one was never written.
static void FinishLaterPicture(unsigned serial, const unsigned char *rgb, int w, int h)
{
	if (!g_laterPicture.pending || g_laterPicture.serial != serial || g_laterPicture.path.empty()) return;
	g_laterPicture.pending = false;
	std::vector<unsigned char> pixels(rgb, rgb + (size_t)w * h * 3);
	std::string picture, save, out;
	TintPicture(g_laterPicture.fills, pixels.data(), w * h);
	FILE *png = tmpfile();
	const bool made = png != NULL && M_CreatePNG(png, pixels.data(), NULL, SS_RGB, w, h, w * 3) && fseek(png, 0, SEEK_SET) == 0 && zx::ComputeReadWhole(png, picture);
	if (png != NULL) fclose(png);
	const bool read = made && zx::ComputeReadWholeFile(g_laterPicture.path.c_str(), save);
	if (!read || !zx::ComputeSpliceSavePicture(save, picture, out) || !M_WriteFile(g_laterPicture.path.c_str(), &out[0], (int)out.size()))
		Printf("save picture: could not put it in %s\n", g_laterPicture.path.c_str());
}

struct FBackendRenderer : public zx::frame::FLevelRenderer
{
	// [rc4l] The level's marked textures, made when the backend sets the level up rather than by the frame that first draws each.
	void PrecacheTexture(FTexture *tex, int cache) { zx::hwrender::QueueMaterialPrecache(tex, cache); }

	void RenderView(player_t *player)
	{
		zx::hwrender::SettleLevelScene();
		zx::frame::RenderPlayerView(int(player - players), zx::hwrender::BackendPaletteBrightness());
	}

	// [rc4l] The player's view drawn at the picture's size with the screen's tint over it, as GL's WriteSavePic draws it; the placeholder when there is no scene, and for now on a device that reads it back only later.
	void WriteSavePic(player_t *player, FILE *file, int width, int height)
	{
		// [rc4l] A save can come before this level's first fill, which it takes then.
		const zx::gamecopy::ActorRecord *cam = player != NULL ? zx::gamecopy::CameraOf(int(player - players)) : NULL;
		if (player != NULL && cam == NULL)
		{
			zx::gamecopy::FillNow();
			cam = zx::gamecopy::CameraOf(int(player - players));
		}
		if (cam == NULL)
		{
			M_CreateDummyPNG(file);
			return;
		}
		// [rc4l] The view set up from the player's camera first, as GL's RenderViewpoint does, since a save can come before any frame has set it, as quitting straight after a level loads does.
		const float fov = FieldOfView * 360.0f / FINEANGLES;
		// [rc4l] A 1.6 ratio both ways, as GL's WriteSavePic hands RenderViewpoint.
		const FViewLens lens = { fov, 1.6f, 1.6f };
		const bool savedMain = zx::frame::BeginRecordViewpoint(zx::gamecopy::IndexOf(cam), lens, false, false);
		WriteSavePicFromView(file, width, height, fov);
		zx::frame::EndViewpoint(savedMain);
	}

	static void WriteSavePicFromView(FILE *file, int width, int height, float fov)
	{
		const unsigned serial = g_laterPicture.serial + 1;
		if (zx::hwrender::RenderSavePictureLater(width, height, fov, [serial](const unsigned char *rgb, int w, int h) { FinishLaterPicture(serial, rgb, w, h); }))
		{
			g_laterPicture.serial = serial;
			g_laterPicture.pending = true;
			g_laterPicture.path.clear();
			g_laterPicture.fills = ScreenFills();
			M_CreateDummyPNG(file);
			return;
		}
		unsigned char *rgb = zx::hwrender::RenderSavePicture(width, height, fov);
		if (rgb == NULL)
		{
			M_CreateDummyPNG(file);
			return;
		}
		TintPicture(ScreenFills(), rgb, width * height);
		M_CreatePNG(file, rgb, NULL, SS_RGB, width, height, width * 3);
		delete[] rgb;
	}

	// [rc4l] The screen's tint where the view stands, which only a view set up for the picture can say.
	static std::vector<zx::draw2d::ScreenFill> ScreenFills()
	{
		std::vector<zx::draw2d::ScreenFill> fills(2);
		fills.resize(zx::draw2d::ScreenBlends(viewsector, in_area, gl_fixedcolormap != 0, zx::hwrender::BackendPaletteBrightness(), fills.data()));
		return fills;
	}

	// [rc4l] The save a picture still being read back belongs in.
	void SaveWritten(const char *path)
	{
		if (g_laterPicture.pending && g_laterPicture.path.empty()) g_laterPicture.path = path;
	}

	// [rc4l] A camera texture is the backend's own view into its own target: the camera's viewpoint set up and its scene swept, as GL's RenderViewpoint does for it, then drawn.
	void RenderTextureView(FCanvasTexture *tex, AActor *viewpoint, int fov)
	{
		RenderCameraRecord(tex, zx::gamecopy::IndexOf(zx::gamecopy::RecordOf(viewpoint)), fov);
	}

	// [rc4l] From the render copy's record of the viewpoint, so a frame drawn beside a running tic reads no live actor.
	void RenderCameraRecord(FCanvasTexture *tex, int record, int fov)
	{
		const void *mat = zx::materials::MaterialForTexture(tex, false);
		bool drawn = true;
		if (mat != NULL && record >= 0)
		{
			int w, h;
			zx::materials::MaterialRenderSize(mat, w, h);
			const float ratio = (float)w / h;
			// [MobiusU9B] The texture's own shape for both ratios, as GL's RenderTextureView hands RenderViewpoint.
			const FViewLens lens = { (float)fov, ratio, ratio };
			const bool savedMain = zx::frame::BeginRecordViewpoint(record, lens, false, false);
			zx::frame::StandaloneScene();
			drawn = zx::frame::RenderBackendCamera(mat, record, fov);
			zx::frame::EndViewpoint(savedMain);
		}
		// [Doruk-Aksoy] Asked for before the level reached the GPU it stays wanted, or a camera only the HUD shows kept its white stand-in for good.
		if (drawn) tex->SetUpdated();
	}

	// [rc4l] The backend clears its own target every frame.
	void ClearBuffer(int) {}

	// [rc4l] GLDEFS, and the sprite derivation answered from features/viewsetup as GL's interface answers it from itself.
	void Init()
	{
		FLevelRenderer::Init();
		zx::viewsetup::InstallSpriteView();
		// [Doruk-Aksoy] GLDEFS is read and the device is up, so the mod's shaders compile at launch rather than when a piece first shows one.
		zx::hwrender::PrecompileUserShaders();
	}
};

} // namespace

namespace zx { namespace frame {

FRenderer *CreateBackendRenderer() { return new FBackendRenderer; }

FRenderer *CreateLaunchRenderer()
{
	// [Doruk-Aksoy] A server (the client binary given -host) never draws, so it takes the dedicated server's null renderer and no device, which a machine without a GPU could not start.
	if (zx::net::IsServer()) return new FNullRenderer;
	if (zx::hwrender::BackendOnly()) zx::hwrender::BeginBackendOnly();
	return CreateFrameDriver(CreateBackendRenderer());
}

}} // namespace zx::frame
