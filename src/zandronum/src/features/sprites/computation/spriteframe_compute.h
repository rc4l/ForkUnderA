// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which of a sprite frame's eight rotations the viewer sees, as gl_GetSpriteFrame picks it.

#ifndef ZX_SPRITEFRAME_COMPUTE_H
#define ZX_SPRITEFRAME_COMPUTE_H

namespace zx { namespace sprites {

// [rc4l] The rotation for a view angle relative to the actor (BAM) and whether it is drawn mirrored, a symmetric frame (first two rotations sharing a texture) not being offset by half a step.
// [Doruk-Aksoy] With spriteFlip (RF_SPRITEFLIP) the angle is turned the other way round first, as UZDoom's spritedef_t::GetSpriteFrame does for flipagain.
int ComputeSpriteRotation(unsigned int angle, bool symmetric, unsigned int flipMask, bool &mirror, bool spriteFlip = false);

// [Doruk-Aksoy] uzdoom@dfed6ac1fb: the angle (BAM) an actor's rotation is picked by, its SpriteAngle under +SPRITEANGLE, else the view's angle to it less its angle and SpriteRotation.
unsigned int ComputeSpriteViewAngle(unsigned int viewToActor, unsigned int actorAngle, bool locked, unsigned int spriteAngle, unsigned int spriteRotation);

// [Doruk-Aksoy] Whether an actor's rotation is drawn mirrored once its RF_XFLIP and RF_SPRITEFLIP each turn it over, as UZDoom's HWSprite::Process.
bool ComputeSpriteDrawnMirror(bool rotationMirror, bool xflip, bool spriteFlip);

// [Doruk-Aksoy] A sprite's top and bottom texture coordinates, swapped for RF_YFLIP as UZDoom's HWSprite::Process.
void ComputeSpriteVFlip(bool yflip, float &vt, float &vb);

// [Doruk-Aksoy] Whether a view leaves an actor out for its mirror flags, as UZDoom's HWSprite::Process: RF2_INVISIBLEINMIRRORS inside a mirror, RF2_ONLYVISIBLEINMIRRORS outside one.
bool ComputeMirrorHidesSprite(bool inMirror, bool invisibleInMirrors, bool onlyVisibleInMirrors);

// [Doruk-Aksoy] The actor whose own view leaves this one out: its master under MF8_MASTERNOSEE (uzdoom@bb42e541e9), else itself.
const void *ComputeViewHider(const void *self, const void *master, bool masterNoSee);

// [Doruk-Aksoy] The first of a frame's 16 rotations it has, by the bits of validMask, or -1 for none; the one its missing rotations are drawn with.
int ComputeFirstRotation(unsigned int validMask);

}} // namespace zx::sprites

#endif // ZX_SPRITEFRAME_COMPUTE_H
