// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A sprite's quad as GLSprite builds it: its edges from the frame's offsets, and the four corners a billboard, an XY billboard or a rolled sprite ends up with.

#ifndef ZX_SPRITEQUAD_COMPUTE_H
#define ZX_SPRITEQUAD_COMPUTE_H

namespace zx { namespace sprites {

// [rc4l] The frame's rectangle after scaling: left and top are the offsets from the actor's origin.
struct SpriteRect { float left, top, width, height; };

// [rc4l] Where the quad lies: x1,y1 to x2,y2 along the ground, z1 its top and z2 its bottom.
struct SpriteEdges { float x1, y1, x2, y2, z1, z2; };

// [rc4l] The frame's rectangle mirrored about the origin when the rotation is drawn flipped, then scaled; uLeft and uRight are the u coordinates GL draws its two sides with.
SpriteRect ComputeSpriteRect(const SpriteRect &frame, float ul, float ur, bool mirror, float scaleX, float scaleY,
	float &uLeft, float &uRight);

// [Doruk-Aksoy] UZDoom's square pixels: whether a rolled or +SQUAREPIXELS sprite, unless +STRETCHPIXELS, is drawn with the map's pixel stretch undone, and the scale its rectangle takes for it.
bool ComputeSpriteSquarePixels(bool roll, bool squarePixels, bool stretchPixels, float pixelStretch, float &scaleX, float &scaleY);

// [Doruk-Aksoy] UZDoom's face-camera choice (uzdoom@2b56800d): the setting, which unless forcePreference an actor's +BILLBOARDNOFACECAMERA turns off, else its +BILLBOARDFACECAMERA on.
bool ComputeSpriteFacesCamera(bool facesCamera, bool forcePreference, bool flagFace, bool flagNoFace);

// [rc4l] Edges for a sprite facing along (dirX, dirY): the view vector for a face sprite, the actor's angle for a wall sprite.
SpriteEdges ComputeSpriteEdges(float x, float y, float z, const SpriteRect &r, bool wallSprite, float dirX, float dirY);

// [Doruk-Aksoy] uzdoom@95b264bdb6's +ISOMETRICSPRITES: a face sprite's edges drawn toward the viewer, against the view's direction (dirX, dirY), by its radius times the square root of two.
void ComputeIsometricPullIn(float radius, float dirX, float dirY, SpriteEdges &e);

// [Doruk-Aksoy] uzdoom@95b264bdb6's isoscaleY: how much taller an +ISOMETRICSPRITES face sprite is drawn against the view's Y-billboarding, from its radius, its frame's width and height, the view's yaw (cos, sin) and pitch (sin, cos, down positive); 1 when none.
float ComputeIsometricScaleY(float radius, float frameWidth, float frameHeight, float yawCos, float yawSin, float pitchSin, float pitchCos);

// [Doruk-Aksoy] uzdoom@19291c5e5c's +ANGLEDROLL: the actor's yaw with its AngledRollOffset added, and the viewer's map position, which turn a roll's axis with the actor instead of the view.
struct AngledRoll
{
	double yawDeg;
	float viewX, viewY, viewZ;
};

// [rc4l] The four corners GLSprite::Draw hands GL as (x, height, y), top left to bottom right, an XY billboard tilted by the camera's pitch and a rolled sprite turned about the sight line, both about the quad's centre.
// [Doruk-Aksoy] With rollOrigin (map x, map y, height: the actor's origin) a roll turns, and an XY billboard's tilt with it, about that point instead, as UZDoom does unless +ROLLCENTER.
// [Doruk-Aksoy] Both turn with the map's pixel stretch undone, as UZDoom's do, the tilt inside the origin's offset and a roll alone outside it.
// [Doruk-Aksoy] With faceFrom (the camera's map x, y) the quad also turns about its middle to face that point, as UZDoom's gl_billboard_faces_camera, in the XY billboard's order.
// [Doruk-Aksoy] With angled, a Y-billboarded roll turns about the actor's own axis and is then billboarded about the rolled axis, as UZDoom's +ANGLEDROLL.
void ComputeSpriteCorners(const SpriteEdges &e, bool xyBillboard, bool roll, float viewYaw, float viewPitch,
	float rollDegrees, const float *rollOrigin, float pixelStretch, const float *faceFrom, float out[4][3], const AngledRoll *angled = nullptr);

// [Doruk-Aksoy] uzdoom@19291c5e5c: whether the viewer, (dx, dy, dz) from the viewer to the actor, sees an +ANGLEDROLL sprite rolled by rollDeg from behind, so its rotation is picked as if seen from 180 degrees less the angle.
bool ComputeAngledRollBackfaced(double dx, double dy, double dz, double yawDeg, double rollDeg);

// [Doruk-Aksoy] uzdoom@19291c5e5c: how far an +ANGLEDROLL sprite's sort point moves along the map, half the rolled sprite's lean from its height (z1 top, z2 bottom).
void ComputeAngledRollSortShift(float z1, float z2, double yawDeg, double rollDeg, float &dx, float &dy);

// [Doruk-Aksoy] uzdoom@66d20726c2 CalculateVertices for +FLATSPRITE: the frame laid flat at the origin's height, turned by yaw, tilted by pitch and rolled about the origin (or the middle with rollCenter), corners in the quad's (ul vt, ur vt, ul vb, ur vb) order as (x, height, y).
void ComputeFlatSpriteCorners(float x, float y, float z, const SpriteRect &r, float yawDegrees, float pitchDegrees, float rollDegrees, bool rollCenter, float out[4][3]);

// [Doruk-Aksoy] uzdoom@85759e3bd0's A_SpriteOffset (+X right, +Y down, each reversed by +FLIPSPRITEOFFSETX/Y) as the (x, height, y) shift every corner takes, up the view's tilted up when pitched, the height then unstretched.
void ComputeSpriteOffsetShift(float offsetX, float offsetY, bool flipX, bool flipY, float viewYaw, float viewPitch, bool pitched,
	float pixelStretch, float out[3]);

}} // namespace zx::sprites

#endif // ZX_SPRITEQUAD_COMPUTE_H
