// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/spriteframe_compute.h"

#include <cstddef>

namespace zx { namespace sprites {

int ComputeSpriteRotation(unsigned int angle, bool symmetric, unsigned int flipMask, bool &mirror, bool spriteFlip)
{
	const unsigned int half45 = 0x20000000u / 2;    // [rc4l] ANGLE_45 / 2
	const unsigned int sixteenth = 0x80000000u / 16; // [rc4l] ANGLE_180 / 16
	const unsigned int a = spriteFlip ? 0u - angle : angle;
	const int rot = symmetric ? (int)((a + half45 * 9) >> 28)
	                          : (int)((a + half45 * 9 - sixteenth) >> 28);
	mirror = (flipMask & (1u << rot)) != 0;
	return rot;
}

unsigned int ComputeSpriteViewAngle(unsigned int viewToActor, unsigned int actorAngle, bool locked, unsigned int spriteAngle, unsigned int spriteRotation)
{
	return locked ? spriteAngle : viewToActor - (actorAngle + spriteRotation);
}

bool ComputeSpriteDrawnMirror(bool rotationMirror, bool xflip, bool spriteFlip)
{
	return rotationMirror != (xflip != spriteFlip);
}

void ComputeSpriteVFlip(bool yflip, float &vt, float &vb)
{
	if (!yflip) return;
	const float t = vt;
	vt = vb;
	vb = t;
}

bool ComputeMirrorHidesSprite(bool inMirror, bool invisibleInMirrors, bool onlyVisibleInMirrors)
{
	return inMirror ? invisibleInMirrors : onlyVisibleInMirrors;
}

const void *ComputeViewHider(const void *self, const void *master, bool masterNoSee)
{
	return masterNoSee && master != NULL ? master : self;
}

int ComputeFirstRotation(unsigned int validMask)
{
	for (int rot = 0; rot < 16; ++rot)
		if (validMask & (1u << rot)) return rot;
	return -1;
}

}} // namespace zx::sprites
