// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the sky portal pass may draw: only what stands near its own camera, never the whole level.

#ifndef ZX_SKYPORTAL_COMPUTE_H
#define ZX_SKYPORTAL_COMPUTE_H

#include <string>

namespace zx { namespace hwrender {

// [rc4l] Does a box in the map plane lie wholly outside the square `reach` either side of the camera?
bool ComputeBeyondSkyPortalReach(float minX, float maxX, float minY, float maxY,
                                 float camX, float camY, float reach);

// [Doruk-Aksoy] Does the sky portal pass leave out a draw with this map-plane box, as one beyond its camera's reach when no skybox walk culls the pass (a reach of 0 or less keeps all)?
bool ComputeSkyPortalLeavesOut(bool skyPortalPass, bool skyboxWalked, float reach, float minX, float maxX, float minY, float maxY,
                               float camX, float camY);

// [rc4l] The eye a pass's constants carry (x, y, z in map units): the portal camera's in the sky portal pass, whose view the player's has replaced again by the time it draws, else the player's.
// [Doruk-Aksoy] Else `viewEye`, the eye a mirror's or a camera's pass is drawn from, when not NULL.
void ComputePassEye(bool skyPortalPass, const float *player, const float *portal, const float *viewEye, float *out);

// [Doruk-Aksoy] What a side of the sky picture is of the frame's (fua_dg_skyportal_scale), 1 to 4 times smaller.
int ComputeSkyPortalDivisor(int asked);

// [Doruk-Aksoy] A shader reading a picture that divisor smaller than the frame by screen position, its PICTURE_DIV made the number.
std::string ComputePictureDivShader(const char *shader, int divisor);

}} // namespace zx::hwrender

#endif // ZX_SKYPORTAL_COMPUTE_H
