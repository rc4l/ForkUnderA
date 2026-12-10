// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The frame's 2D layer as a list of screen-space quads in draw order, recorded through Record2DCanvas for every renderer and cleared at the top of each frame.

#ifndef ZX_DRAW2D_RECORD_H
#define ZX_DRAW2D_RECORD_H

#include "features/draw2d/computation/quad2d_compute.h"   // [rc4l] Quad2D

#include <vector>

namespace zx { namespace draw2d {

// [rc4l] Drop last frame's list, once at the top of D_Display before anything draws.
void Clear2D();

// [rc4l] Record one quad, allocation-free once the list has settled at its high-water mark.
void Record2D(const Quad2D &q);

// [rc4l] Records into `into` instead of the frame's list until EndCapture2D, for 2D drawn once and replayed into later frames.
void BeginCapture2D(std::vector<Quad2D> &into);
void EndCapture2D();
// [rc4l] Records captured quads into this frame's list, each for the windows it was captured for.
void Replay2D(const std::vector<Quad2D> &quads);

// [rc4l] Marks the quads recorded until the matching EndScriptDraws as a script's ui code's (features/zscript); calls nest.
void BeginScriptDraws();
void EndScriptDraws();

// [rc4l] Whether script ui code may draw now, which only inside a BeginScriptDraws it may.
bool ScriptDrawsOpen();

// [rc4l] The clip rectangle a script set with Screen.SetClipRect or a status bar's SetClipRect, in screen pixels; the outermost BeginScriptDraws clears it.
void SetScriptClip(int x, int y, int w, int h);
void ClearScriptClip();
bool ScriptClip(int &x, int &y, int &w, int &h);

// [Doruk-Aksoy] Marks the quads recorded so far as the view's own (the weapon, the targeter and the screen's tint), which a post-process scene shader runs over.
void MarkViewQuads();
// [Doruk-Aksoy] How many of this frame's first quads are the view's own, 0 when no view was drawn.
int ViewQuads();

// [rc4l] This frame's quads in submission order, which is the draw order, since 2D is painted back to front.
const Quad2D *Quads2D(int &count);

// [rc4l] Bumped by every Clear2D, so a renderer builds its vertices once per frame rather than once per draw.
unsigned int Generation2D();

// [rc4l] The screen the coordinates are relative to, captured when the frame's first quad is recorded.
void GetScreen2D(int &w, int &h);

}} // namespace zx::draw2d

#endif // ZX_DRAW2D_RECORD_H
