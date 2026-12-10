// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/objects/autosegs.h, adapted to FUA's object core inside namespace zs.
/*
** autosegs.h
**
** Arrays built at link-time
**
**---------------------------------------------------------------------------
**
** Copyright 1998-2016 Marisa Heit
** Copyright 2008-2016 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#ifndef ZS_AUTOSEGS_H
#define ZS_AUTOSEGS_H

#include <type_traits>
#include <cstdint>

#include "tarray.h"

namespace zs {

template<typename T>
class FAutoSeg
{ // register things automatically without segment hackery

	template <typename T2>
	struct ArgumentType;

	template <typename Ret, typename Func, typename Arg>
	struct ArgumentType<Ret(Func:: *)(Arg) const>
	{
		using Type = Arg;
	};

	template <typename Func>
	using ArgumentTypeT = typename ArgumentType<Func>::Type;

	template <typename Func>
	struct ReturnType
	{
		using Type = std::invoke_result_t<Func, ArgumentTypeT<decltype(&Func::operator())>>;
	};

	template <typename Func>
	using ReturnTypeT = typename ReturnType<Func>::Type;

	template <typename Func, typename Ret>
	struct HasReturnType
	{
		static constexpr bool Value = std::is_same_v<ReturnTypeT<Func>, Ret>;
	};

	template <typename Func, typename Ret>
	static constexpr bool HasReturnTypeV = HasReturnType<Func, Ret>::Value;

public:
	TArray<T*> fields {TArray<T*>::NoInit}; // skip constructor for fields, globals are zero-initialized, so this is fine

	template <typename Func>
	void ForEach(Func func, std::enable_if_t<HasReturnTypeV<Func, void>> * = nullptr)
	{
		for (T * elem : fields)
		{
			func(elem);
		}
	}

	template <typename Func>
	void ForEach(Func func, std::enable_if_t<HasReturnTypeV<Func, bool>> * = nullptr)
	{
		for (T * elem : fields)
		{
			if (!func(elem))
			{
				return;
			}
		}
	}
};

template<typename T>
struct FAutoSegEntry
{
	FAutoSegEntry(FAutoSeg<T> &seg, T* value)
	{
		seg.fields.push_back(value);
	}
};

struct AFuncDesc;
struct FieldDesc;
struct NativeStructDesc;

// [rc4l] Only the native functions, fields and engine-laid-out structs; FUA registers its classes through its own creg section.
namespace AutoSegs
{
	extern FAutoSeg<AFuncDesc> ActionFunctons;
	extern FAutoSeg<FieldDesc> ClassFields;
	extern FAutoSeg<NativeStructDesc> NativeStructs;
}


} // namespace zs

#endif
