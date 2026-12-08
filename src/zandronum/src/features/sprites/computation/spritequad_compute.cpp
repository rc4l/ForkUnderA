// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/spritequad_compute.h"

#include <math.h>
#include <string.h>

namespace zx { namespace sprites {

SpriteRect ComputeSpriteRect(const SpriteRect &frame, float ul, float ur, bool mirror, float scaleX, float scaleY,
	float &uLeft, float &uRight)
{
	SpriteRect r = frame;
	if (mirror)
	{
		r.left = -r.width - r.left;
		uLeft = ul; uRight = ur;
	}
	else
	{
		uLeft = ur; uRight = ul;
	}
	// [rc4l] FloatRect::Scale.
	r.left *= scaleX; r.width *= scaleX;
	r.top *= scaleY; r.height *= scaleY;
	return r;
}

void ComputeIsometricPullIn(float radius, float dirX, float dirY, SpriteEdges &e)
{
	const float push = radius * 1.41421356237f;
	e.x1 -= dirX * push; e.x2 -= dirX * push;
	e.y1 -= dirY * push; e.y2 -= dirY * push;
}

float ComputeIsometricScaleY(float radius, float frameWidth, float frameHeight, float yawCos, float yawSin, float pitchSin, float pitchCos)
{
	if (radius <= 0.f || frameHeight <= 0.f) return 1.f;
	const double ac = fabs((double)yawCos), as = fabs((double)yawSin);
	const double floorDistFact = 1.4142135623730951 + (ac > as ? 1.0 / ac : 1.0 / as);
	const double cotFloor = ac > as ? as / ac : ac / as;
	const double sine = (radius * floorDistFact - 0.5 * frameWidth * cotFloor) / frameHeight;
	const double scale = sqrt(1.0 + sine * sine - 2.0 * pitchSin * sine);
	const double flat = fabs((double)pitchCos);
	if (scale <= flat) return 1.f;
	return (float)(scale / (flat > 0.01 ? flat : 0.01));
}

SpriteEdges ComputeSpriteEdges(float x, float y, float z, const SpriteRect &r, bool wallSprite, float dirX, float dirY)
{
	const float rightfac = -r.left;
	const float leftfac = rightfac - r.width;
	SpriteEdges e;
	e.z1 = z - r.top;
	e.z2 = e.z1 - r.height;
	if (!wallSprite)
	{
		e.x1 = x - dirY * leftfac;
		e.x2 = x - dirY * rightfac;
		e.y1 = y + dirX * leftfac;
		e.y2 = y + dirX * rightfac;
	}
	else
	{
		e.x1 = x + dirY * leftfac;
		e.x2 = x + dirY * rightfac;
		e.y1 = y - dirX * leftfac;
		e.y2 = y - dirX * rightfac;
	}
	return e;
}

// [rc4l] GL's Matrix3x4 (gl_geometric.h), operation for operation, so the corners come out bit for bit.
struct M34
{
	float m[3][4];

	void Identity() { memset(m, 0, sizeof(m)); m[0][0] = m[1][1] = m[2][2] = 1.f; }

	void Translate(float x, float y, float z)
	{
		m[0][3] = m[0][0]*x + m[0][1]*y + m[0][2]*z + m[0][3];
		m[1][3] = m[1][0]*x + m[1][1]*y + m[1][2]*z + m[1][3];
		m[2][3] = m[2][0]*x + m[2][1]*y + m[2][2]*z + m[2][3];
	}

	M34 operator*(const M34 &o) const
	{
		M34 r;
		for (int i = 0; i < 3; i++)
		{
			r.m[i][0] = m[i][0]*o.m[0][0] + m[i][1]*o.m[1][0] + m[i][2]*o.m[2][0];
			r.m[i][1] = m[i][0]*o.m[0][1] + m[i][1]*o.m[1][1] + m[i][2]*o.m[2][1];
			r.m[i][2] = m[i][0]*o.m[0][2] + m[i][1]*o.m[1][2] + m[i][2]*o.m[2][2];
			r.m[i][3] = m[i][0]*o.m[0][3] + m[i][1]*o.m[1][3] + m[i][2]*o.m[2][3] + m[i][3];
		}
		return r;
	}

	void Rotate(float ax, float ay, float az, float angle)
	{
		// [rc4l] Vector::Normalize: one over the float length, then a multiply each.
		const float l = 1.f / sqrtf((ax * ax) + (ay * ay) + (az * az));
		ax = ax * l; ay = ay * l; az = az * l;
		const double c = cos(angle * 3.14159265358979323846 / 180.), s = sin(angle * 3.14159265358979323846 / 180.), t = 1 - c;
		const double sx = s * ax, sy = s * ay, sz = s * az;
		double tx, ty, txx, tyy, u, v;
		M34 m1;
		tx = t * ax;
		m1.m[0][0] = float((txx = tx * ax) + c);
		m1.m[0][1] = float((u = tx * ay) - sz);
		m1.m[0][2] = float((v = tx * az) + sy);
		ty = t * ay;
		m1.m[1][0] = float(u + sz);
		m1.m[1][1] = float((tyy = ty * ay) + c);
		m1.m[1][2] = float((u = ty * az) - sx);
		m1.m[2][0] = float(v - sy);
		m1.m[2][1] = float(u + sx);
		m1.m[2][2] = float((t - txx - tyy) + c);
		m1.m[0][3] = m1.m[1][3] = m1.m[2][3] = 0.f;
		*this = (*this) * m1;
	}

	void Scale(float x, float y, float z)
	{
		for (int i = 0; i < 3; i++) { m[i][0] *= x; m[i][1] *= y; m[i][2] *= z; }
	}

	void Apply(float x, float y, float z, float out[3]) const
	{
		out[0] = x*m[0][0] + y*m[0][1] + z*m[0][2] + m[0][3];
		out[1] = x*m[1][0] + y*m[1][1] + z*m[1][2] + m[1][3];
		out[2] = x*m[2][0] + y*m[2][1] + z*m[2][2] + m[2][3];
	}
};

static void Corner(float out[3], float a, float b, float c) { out[0] = a; out[1] = b; out[2] = c; }

bool ComputeSpriteSquarePixels(bool roll, bool squarePixels, bool stretchPixels, float pixelStretch, float &scaleX, float &scaleY)
{
	scaleX = scaleY = 1.f;
	if (!(roll || squarePixels) || stretchPixels) return false;
	// [Doruk-Aksoy] UZDoom's doubles, handed to FloatRect::Scale as floats.
	const double ps = pixelStretch;
	const double mult = 1.0 / sqrt(ps);
	scaleX = (float)(mult * ps);
	scaleY = (float)mult;
	return true;
}

bool ComputeSpriteFacesCamera(bool facesCamera, bool forcePreference, bool flagFace, bool flagNoFace)
{
	if (forcePreference) return facesCamera;
	if (flagNoFace) return false;
	return flagFace || facesCamera;
}

static const double kPi = 3.14159265358979323846;

// [Doruk-Aksoy] UZDoom's rolltilt: a vector turned by -rollDeg about the flat axis the actor faces along, in Matrix3x4's floats.
static void RollTilt(double yawDeg, float rollDeg, float x, float y, float z, float out[3])
{
	M34 tilt;
	tilt.Identity();
	tilt.Rotate((float)cos(yawDeg * (kPi / 180.)), (float)sin(yawDeg * (kPi / 180.)), 0.f, -rollDeg);
	tilt.Apply(x, y, z, out);
}

bool ComputeAngledRollBackfaced(double dx, double dy, double dz, double yawDeg, double rollDeg)
{
	const double ang = atan2(dy, dx) * (180. / kPi);
	float tilted[3];
	RollTilt(yawDeg, (float)rollDeg, (float)dx, (float)dy, (float)dz, tilted);
	const double tempang = atan2((double)tilted[1], (double)tilted[0]) * (180. / kPi);
	// [Doruk-Aksoy] UZDoom's raw difference of the two, never normalised.
	return fabs(ang - tempang) > 90.0;
}

void ComputeAngledRollSortShift(float z1, float z2, double yawDeg, double rollDeg, float &dx, float &dy)
{
	const double rollsin = sin(rollDeg * (kPi / 180.));
	const double ang = (yawDeg + (rollsin < 0.0 ? 90.0 : -90.0)) * (kPi / 180.);
	const double r2 = 0.5 * fabs((z2 - z1) * rollsin);
	dx = (float)(r2 * cos(ang));
	dy = (float)(r2 * sin(ang));
}

void ComputeSpriteCorners(const SpriteEdges &e, bool xyBillboard, bool roll, float viewYaw, float viewPitch,
	float rollDegrees, const float *rollOrigin, float pixelStretch, const float *faceFrom, float out[4][3], const AngledRoll *angled)
{
	if (!xyBillboard && !roll && faceFrom == nullptr)
	{
		Corner(out[0], e.x1, e.z1, e.y1);
		Corner(out[1], e.x2, e.z1, e.y2);
		Corner(out[2], e.x1, e.z2, e.y1);
		Corner(out[3], e.x2, e.z2, e.y2);
		return;
	}
	const float xc = (float)((e.x1 + e.x2) * 0.5);
	const float yc = (float)((e.y1 + e.y2) * 0.5);
	const float zc = (float)((e.z1 + e.z2) * 0.5);
	// [rc4l] DEG2RAD, whose PI is a double and whose divisor a float.
	const float angleRad = (float)((270. - viewYaw) * 3.14159265358979323846 / 180.f);
	M34 mat;
	mat.Identity();
	mat.Translate(xc, zc, yc);
	// [Doruk-Aksoy] UZDoom's 1.0/pixelstretch, a double handed to Scale as a float.
	const float unstretch = (float)(1.0 / pixelStretch);
	// [Doruk-Aksoy] A face-camera quad takes UZDoom's XY branch, the stretch undone outside the origin's offset.
	const bool xyOrder = xyBillboard || faceFrom != nullptr;
	if (xyOrder) mat.Scale(1.f, unstretch, 1.f);
	if (faceFrom != nullptr)
	{
		// [Doruk-Aksoy] UZDoom's turn from the view's heading to the camera's bearing, about the vertical through the middle.
		const float xrel = xc - faceFrom[0], yrel = yc - faceFrom[1];
		const float absAngleDeg = (float)(atan2f(-yrel, xrel) * (180 / 3.14159265358979323846));
		mat.Rotate(0, 1, 0, (float)(270. - viewYaw) + absAngleDeg);
	}
	// [Doruk-Aksoy] UZDoom's useOffsets: over to the origin, as its xx, zz, yy, and back after the turns.
	const bool aboutOrigin = roll && rollOrigin != nullptr;
	const float xx = aboutOrigin ? -xc + rollOrigin[0] : 0.f, yy = aboutOrigin ? -yc + rollOrigin[1] : 0.f, zz = aboutOrigin ? -zc + rollOrigin[2] : 0.f;
	if (aboutOrigin) mat.Translate(xx, zz, yy);
	// [Doruk-Aksoy] +ANGLEDROLL takes only the Y billboard's roll: the roll's axis from the actor's yaw and the billboard's turn about the rolled axis toward the viewer.
	const bool angledHere = angled != nullptr && roll && !xyOrder;
	float rollAxisRad = angleRad, rolled = rollDegrees, rolledYaw = 0.f;
	if (angledHere)
	{
		rolled = fmodf(rollDegrees, 360.f);
		rollAxisRad = (float)(((270.0 - viewYaw) + angled->yawDeg - 90.0) * (kPi / 180.));
		const float rel[3] = { xc - angled->viewX + xx, yc - angled->viewY + yy, zc - angled->viewZ + zz };
		float tilted[3];
		RollTilt(angled->yawDeg, rolled, rel[0], rel[1], rel[2], tilted);
		rolledYaw = (float)(270.0 - atan2((double)tilted[1], (double)tilted[0]) * (180. / kPi));
	}
	if (!xyOrder) mat.Scale(1.f, unstretch, 1.f);
	// [rc4l] The float sin and cos, which is what GLSprite::Draw's call on a float resolves to; the double ones differ in the last bit.
	if (xyBillboard) mat.Rotate(-sinf(angleRad), 0, cosf(angleRad), -viewPitch);
	if (angledHere) mat.Rotate(0, 1, 0, -viewYaw);
	if (roll) mat.Rotate(cosf(rollAxisRad), 0, sinf(rollAxisRad), rolled);
	if (angledHere) mat.Rotate(0, 1, 0, rolledYaw);
	if (!xyOrder) mat.Scale(1.f, pixelStretch, 1.f);
	if (aboutOrigin) mat.Translate(-xx, -zz, -yy);
	if (xyOrder) mat.Scale(1.f, pixelStretch, 1.f);
	mat.Translate(-xc, -zc, -yc);
	mat.Apply(e.x1, e.z1, e.y1, out[0]);
	mat.Apply(e.x2, e.z1, e.y2, out[1]);
	mat.Apply(e.x1, e.z2, e.y1, out[2]);
	mat.Apply(e.x2, e.z2, e.y2, out[3]);
}

void ComputeFlatSpriteCorners(float x, float y, float z, const SpriteRect &r, float yawDegrees, float pitchDegrees, float rollDegrees, bool rollCenter, float out[4][3])
{
	const float rightfac = -r.left;
	const float leftfac = rightfac - r.width;
	const float bottomfac = -r.top;
	const float topfac = bottomfac - r.height;
	const float x1 = x + leftfac, x2 = x + rightfac;
	const float y1 = y - topfac, y2 = y - bottomfac;
	// [Doruk-Aksoy] UZDoom's FAngle pitch, the actor's negated and held within -180..180.
	const float pitch = (float)remainder(-(double)pitchDegrees, 360.0);
	M34 mat;
	mat.Identity();
	mat.Translate(x, z, y);
	mat.Rotate(0, 1, 0, (float)(270. - yawDegrees));
	mat.Rotate(1, 0, 0, pitch);
	if (rollCenter)
	{
		const float cx = (float)((x1 + x2) * 0.5), cy = (float)((y1 + y2) * 0.5);
		mat.Translate(cx - x, 0, cy - y);
		mat.Rotate(0, 1, 0, -rollDegrees);
		mat.Translate(-cx, -z, -cy);
	}
	else
	{
		mat.Rotate(0, 1, 0, -rollDegrees);
		mat.Translate(-x, -z, -y);
	}
	mat.Apply(x2, z, y2, out[0]);
	mat.Apply(x1, z, y2, out[1]);
	mat.Apply(x2, z, y1, out[2]);
	mat.Apply(x1, z, y1, out[3]);
}

void ComputeSpriteOffsetShift(float offsetX, float offsetY, bool flipX, bool flipY, float viewYaw, float viewPitch, bool pitched,
	float pixelStretch, float out[3])
{
	// [Doruk-Aksoy] UZDoom's GetSpriteOffset, then HandleSpriteOffsets: across along the view's left, up along its up (tilted by the pitch only when pitched).
	const float offx = flipX ? offsetX : -offsetX;
	const float offy = flipY ? offsetY : -offsetY;
	const double yaw = (270. - viewYaw) * 3.14159265358979323846 / 180.;
	const double pitch = pitched ? viewPitch * 3.14159265358979323846 / 180. : 0.;
	const double sideX = -sin(yaw), sideY = cos(yaw);
	const double upX = sin(pitch) * cos(yaw), upY = sin(pitch) * sin(yaw), upZ = cos(pitch);
	out[0] = (float)(sideX * offx + upX * offy);
	out[1] = (float)(upZ * offy * (pitched ? 1.0 / pixelStretch : 1.0));
	out[2] = (float)(sideY * offx + upY * offy);
}

}} // namespace zx::sprites
