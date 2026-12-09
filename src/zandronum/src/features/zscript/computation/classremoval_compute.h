// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which classes outlive PClass::StaticRemoveSince, which a script load that leaves a mod out calls.
#pragma once

namespace zs {

// [rc4l] Whether the class at the index survives removing every class from mark on.
inline bool ComputeSurvivesRemoval(unsigned int classIndex, unsigned int mark)
{
	return classIndex < mark;
}

} // namespace zs
