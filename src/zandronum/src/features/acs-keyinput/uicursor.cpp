// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-keyinput/uicursor.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "doomtype.h"
#include "c_dispatch.h"
#include "i_system.h"
#include "textures/bitmap.h"
#include "textures/textures.h"
#include "v_video.h"
#include "features/acs-keyinput/keyinput.h"

namespace zx { namespace keyinput {

namespace {

// [Doruk-Aksoy] The OS cursors built from the script's frames, on the main thread only.
struct Built
{
	int generation = 0;
	int screenH = 0;
	std::vector<void *> cursors;
	std::vector<int> tics;
	int64_t startMs = 0;
	int width = 0, height = 0;
};
Built g_built;
void *g_shown = nullptr;
int g_frame = -1;

void ShowCursor(void *cursor, int frame)
{
	g_frame = frame;
	if (cursor == g_shown)
		return;
	I_ShowUiCursor(cursor);
	g_shown = cursor;
}

void DestroyBuilt()
{
	// [Doruk-Aksoy] The engine's pointer first, since a cursor showing must not be freed.
	ShowCursor(nullptr, -1);
	for (void *cursor : g_built.cursors)
		I_DestroyUiCursor(cursor);
	g_built.cursors.clear();
	g_built.tics.clear();
	g_built.width = g_built.height = 0;
}

// [Doruk-Aksoy] Every frame's cursor at its size on screen, or none with one warning when a texture is missing or the platform has no such cursors.
void Build(const UiCursorState &state, int screenH)
{
	for (int i = 0; i < state.Count(); i++)
	{
		FTexture *tex = TexMan.FindTexture(state.Texture(i).c_str(), FTexture::TEX_MiscPatch, FTextureManager::TEXMAN_TryAny);
		if (tex == nullptr || tex->UseType == FTexture::TEX_Null)
		{
			Printf("fua_SetUiCursor: no texture \"%s\"; the engine's pointer stays.\n", state.Texture(i).c_str());
			DestroyBuilt();
			return;
		}
		const int w = tex->GetWidth(), h = tex->GetHeight();
		FBitmap image;
		image.Create(w, h);
		tex->CopyTrueColorPixels(&image, 0, 0);
		const UiCursorSize size = ComputeUiCursorSize(w, h, screenH, state.Height());
		std::vector<uint8_t> pixels(static_cast<size_t>(size.w) * size.h * 4);
		ComputeScaleNearest(image.GetPixels(), w, h, image.GetPitch(), pixels.data(), size.w, size.h);
		void *cursor = I_CreateUiCursor(pixels.data(), size.w, size.h, ComputeUiCursorHot(state.HotX(), w, size.w), ComputeUiCursorHot(state.HotY(), h, size.h));
		if (cursor == nullptr)
		{
			DestroyBuilt();
			return;
		}
		g_built.cursors.push_back(cursor);
		g_built.tics.push_back(state.Tics()[i]);
		if (i == 0)
		{
			g_built.width = size.w;
			g_built.height = size.h;
		}
	}
}

} // namespace

void UpdateUiCursor()
{
	UiCursorState state;
	bool changed = false;
	const bool scriptCursor = ReadUiCursor(g_built.generation, &state, &changed);
	const int screenH = screen != nullptr ? screen->GetHeight() : 0;
	// [Doruk-Aksoy] A new pointer starts its animation over; a new screen size only builds its images again.
	if (changed || (!g_built.cursors.empty() && screenH != g_built.screenH))
	{
		if (!changed)
			ReadUiCursor(-1, &state, &changed);
		else
			g_built.startMs = I_FPSTime();
		DestroyBuilt();
		Build(state, screenH);
		g_built.generation = state.Generation();
		g_built.screenH = screenH;
	}
	if (!ComputeUiCursorShown(!g_built.cursors.empty(), scriptCursor, I_WindowIsActive()))
	{
		ShowCursor(nullptr, -1);
		return;
	}
	const int frame = ComputeUiCursorFrameAt(g_built.tics.data(), static_cast<int>(g_built.tics.size()), ComputeUiCursorTic(I_FPSTime(), g_built.startMs));
	ShowCursor(g_built.cursors[frame], frame);
}

}} // namespace zx::keyinput

// [Doruk-Aksoy] What the script's pointer is doing, for tests: "uicursor shown frame frames width height".
DIAG_ONLY_CCMD(fua_uicursor)
{
	Printf("uicursor %d %d %d %d %d\n", zx::keyinput::g_shown != nullptr ? 1 : 0, zx::keyinput::g_frame,
		static_cast<int>(zx::keyinput::g_built.cursors.size()), zx::keyinput::g_built.width, zx::keyinput::g_built.height);
}
