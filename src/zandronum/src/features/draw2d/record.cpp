// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/draw2d/record.h"

#include "tarray.h"
#include "v_video.h"
#include "c_dispatch.h"
#include "features/materials/materials.h"   // [rc4l] fua_2d_list names a quad's texture

namespace zx { namespace draw2d {


static TArray<Quad2D> g_quads;
static unsigned int   g_gen = 1;
static int            g_screenW = 0, g_screenH = 0;
static std::vector<Quad2D> *g_capture = NULL;   // [rc4l] where quads go while a capture runs
static int            g_viewQuads = 0;   // [Doruk-Aksoy] how many of the first quads are the view's own
static int            g_scriptDraws = 0;   // [rc4l] how deep in script ui calls the drawing is


void Clear2D()
{
	// Clear, not free: the list settles at the frame's high-water mark and stops allocating.
	g_quads.Clear();
	g_gen++;
	g_screenW = g_screenH = 0;
	g_viewQuads = 0;
}

void MarkViewQuads() { g_viewQuads = (int)g_quads.Size(); }
int ViewQuads() { return g_viewQuads; }

void BeginCapture2D(std::vector<Quad2D> &into)
{
	into.clear();
	g_capture = &into;
}

void EndCapture2D()
{
	g_capture = NULL;
}

void Replay2D(const std::vector<Quad2D> &quads)
{
	for (const Quad2D &q : quads) Record2D(q);
}

static bool           g_scriptClipSet = false;   // [rc4l] whether a script set a clip rectangle
static int            g_scriptClip[4] = {};      // [rc4l] its left, top, width and height

void BeginScriptDraws()
{
	if (g_scriptDraws++ == 0) g_scriptClipSet = false;
}
void EndScriptDraws() { if (g_scriptDraws > 0) g_scriptDraws--; }
bool ScriptDrawsOpen() { return g_scriptDraws > 0; }

void SetScriptClip(int x, int y, int w, int h)
{
	g_scriptClipSet = true;
	g_scriptClip[0] = x;
	g_scriptClip[1] = y;
	g_scriptClip[2] = w;
	g_scriptClip[3] = h;
}

void ClearScriptClip() { g_scriptClipSet = false; }

bool ScriptClip(int &x, int &y, int &w, int &h)
{
	if (!g_scriptClipSet) return false;
	x = g_scriptClip[0];
	y = g_scriptClip[1];
	w = g_scriptClip[2];
	h = g_scriptClip[3];
	return true;
}

void Record2D(const Quad2D &drawn)
{
	Quad2D marked;
	const Quad2D *pick = &drawn;
	if (g_scriptDraws > 0 && drawn.script == 0)
	{
		marked = drawn;
		marked.script = 1;
		pick = &marked;
	}
	const Quad2D &q = *pick;
	if (g_capture != NULL)
	{
		if (g_capture->size() < 65536) g_capture->push_back(q);
		return;
	}
	// [rc4l] A ceiling far past a busy frame's few thousand quads, as the sprite stream has one since an unbounded level mesh once took the process to 47 GB.
	if (g_quads.Size() >= 65536) return;

	if (g_screenW == 0 && screen != NULL)
	{
		g_screenW = screen->GetWidth();
		g_screenH = screen->GetHeight();
	}
	g_quads.Push(q);
}

const Quad2D *Quads2D(int &count)
{
	count = (int)g_quads.Size();
	return count ? &g_quads[0] : NULL;
}

unsigned int Generation2D() { return g_gen; }

void GetScreen2D(int &w, int &h)
{
	w = g_screenW;
	h = g_screenH;
}


// [rc4l] fua_2d_list -- the last frame's 2D draws that cover at least a quarter of the screen, with their texture and window, for a picture something is drawn over.
DIAG_ONLY_CCMD(fua_2d_list)
{
	const float screenArea = (float)(g_screenW > 0 ? g_screenW : 1) * (g_screenH > 0 ? g_screenH : 1);
	int shown = 0;
	for (unsigned i = 0; i < g_quads.Size(); i++)
	{
		const Quad2D &q = g_quads[i];
		if (q.w * q.h < screenArea * 0.25f) continue;
		Printf("  %u: %.0f,%.0f %.0fx%.0f %s alpha %.2f\n", i, q.x, q.y, q.w, q.h, q.material != NULL ? zx::materials::MaterialName(q.material) : "(fill)", q.a);
		shown++;
	}
	Printf("%u 2D draws, %d of them a quarter of the screen or more\n", g_quads.Size(), shown);
}

}} // namespace zx::draw2d
