// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@e88d91289: an ID24 interlevel lump drawn as the intermission's background (wi_stuff.cpp's hooks).

#ifndef ZX_INTERLEVEL_H
#define ZX_INTERLEVEL_H

class FTexture;
struct level_info_t;

namespace zx { namespace interlevel {

// [Doruk-Aksoy] Loads the interlevel the map names for this screen, or prints why it cannot and forgets the name, as UZDoom does.
bool LoadScreen(level_info_t *info, bool entering);

void ClearScreen();
bool ScreenActive();
FTexture *ScreenBackground();
const char *ScreenMusic();

// [Doruk-Aksoy] Moves the anims on at the background's tic count.
void TickScreen(int bcnt);

// [Doruk-Aksoy] Draws each layer and anim whose conditions hold, scaled as the background is.
void DrawScreen(bool tally, const char *current, const char *next, double width, double height);

}} // namespace zx::interlevel

#endif
