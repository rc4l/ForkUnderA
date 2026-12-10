// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the ported ZScript code takes from UZDoom's basics.h, on FUA's own doomtype.h; FUA's 48.16 fixed_t stays FUA's.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include "doomtype.h"
#include "m_round.h"

class DObject;
struct PClass;
class AActor;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef MAKE_ID
#define MAKE_ID(a,b,c,d) ((uint32_t)((a)|((b)<<8)|((c)<<16)|((d)<<24)))
#endif

#ifndef ATTRIBUTE
#if defined __GNUC__
#define ATTRIBUTE(attrlist) __attribute__(attrlist)
#else
#define ATTRIBUTE(attrlist)
#endif
#endif

namespace zs {

using std::min;
using std::max;
using std::abs;
using std::fabs;
using INTBOOL = int;
using BITFIELD = uint32_t;

template<typename T>
inline T clamp(T val, T minval, T maxval)
{
	return std::max<T>(std::min<T>(val, maxval), minval);
}

} // namespace zs
