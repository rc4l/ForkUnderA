// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/scripting/core/dictionary.h, adapted to FUA's object core inside namespace zs.
/*
** dictionary.h
**
**
**
**---------------------------------------------------------------------------
**
** Copyright 2019 Alexander Kromm
** Copyright 2019-2025 GZDoom Maintainers and Contributors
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

#pragma once

#include "tarray.h"
#include "zstring.h"
#include "features/zscript/compat/objects.h"
#include "features/zscript/compat/serializer.h"

#include <memory>

namespace zs {

/**
 * @brief The Dictionary class exists to be exported to ZScript.
 *
 * It is a string-to-string map.
 *
 * It is derived from DObject to be a part of normal GC process.
 */
class Dictionary final : public DObject
{
	DECLARE_CLASS(Dictionary, DObject)

public:

	using StringMap = TMap<FString, FString>;
	using ConstIterator = StringMap::ConstIterator;
	using ConstPair = StringMap::ConstPair;

	// [rc4l] Not FUA's virtual Serialize(FArchive &): script objects join saves in phase 3.
	void Serialize(FSerializer &arc);

	StringMap Map;
};

/**
 * @brief The DictionaryIterator class exists to be exported to ZScript.
 *
 * It provides iterating over a Dictionary. The order is not specified.
 *
 * It is derived from DObject to be a part of normal GC process.
 */
class DictionaryIterator final : public DObject
{
	DECLARE_CLASS(DictionaryIterator, DObject)
	HAS_OBJECT_POINTERS

public:

	~DictionaryIterator() override = default;

	/**
	 * IMPLEMENT_CLASS macro needs a constructor without parameters.
	 *
	 * @see init().
	 */
	DictionaryIterator();

	void Serialize(FSerializer &arc);

	/**
	 * @brief init function complements constructor.
	 * @attention always call init after constructing DictionaryIterator.
	 */
	void init(Dictionary *dict);

	std::unique_ptr<Dictionary::ConstIterator> Iterator;
	Dictionary::ConstPair *Pair;

	/**
	 * @brief Dictionary attribute exists for holding a pointer to iterated
	 * dictionary, so it is known by GC.
	 */
	Dictionary *Dict;
};

// [rc4l] uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: the dictionary as JSON text, and back, for saves and scripts.
FString DictionaryToString(const Dictionary &dict);
Dictionary *DictionaryFromString(const FString &string);

} // namespace zs
