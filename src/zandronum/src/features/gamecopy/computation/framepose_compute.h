// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A drawn frame's own pose of an actor record, which features/net-snapshot gives its mirrors between fills so they move on every frame and not once a tic.

#ifndef ZX_FRAMEPOSE_COMPUTE_H
#define ZX_FRAMEPOSE_COMPUTE_H

#include <string>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] Whether a pose of record index is taken: inside the frame's pose call, an index the last fill holds of count, and the id the source took at that fill still the record's.
inline bool ComputePoseAccepted(bool posing, int index, int count, unsigned int recordId, unsigned int id)
{
	return posing && index >= 0 && index < count && recordId == id;
}

// [Doruk-Aksoy] A record placed where the frame poses it, its tic-start place and angle the same, so the frame's blend between the two leaves it there.
template <class Record, class Fixed, class Angle> void ComputePose(Record &r, Fixed x, Fixed y, Fixed z, Angle angle)
{
	r.x = r.PrevX = x;
	r.y = r.PrevY = y;
	r.z = r.PrevZ = z;
	r.angle = r.PrevAngle = angle;
}

// [Doruk-Aksoy] fua_dev_pose's "Class x y": the class name and the map point its records are posed at; false, none, for any other text.
bool ComputeParsePoseSpec(const char *text, std::string &className, double &x, double &y);

}} // namespace zx::gamecopy

#endif // ZX_FRAMEPOSE_COMPUTE_H
