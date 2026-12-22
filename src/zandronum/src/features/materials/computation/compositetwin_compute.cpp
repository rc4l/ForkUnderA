// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/compositetwin_compute.h"

#include <map>

namespace zx { namespace materials {

std::vector<int> ComputeCompositeTwins(const std::vector<CompositeShape> &shapes)
{
	std::vector<int> twins(shapes.size(), -1);
	std::map<std::vector<uintptr_t>, int> first;
	std::vector<uintptr_t> key;
	for (size_t i = 0; i < shapes.size(); i++)
	{
		const CompositeShape &s = shapes[i];
		if (!s.shareable || s.parts.empty()) continue;
		key.assign({ (uintptr_t)(intptr_t)s.width, (uintptr_t)(intptr_t)s.height, (uintptr_t)(intptr_t)s.use });
		for (const CompositePart &p : s.parts)
		{
			key.insert(key.end(), { (uintptr_t)p.texture, (uintptr_t)p.translation, (uintptr_t)(intptr_t)p.originX, (uintptr_t)(intptr_t)p.originY,
				(uintptr_t)(intptr_t)p.rotate, (uintptr_t)(intptr_t)p.op, (uintptr_t)p.blend, (uintptr_t)(intptr_t)p.alpha });
		}
		const auto found = first.emplace(key, (int)i);
		if (!found.second) twins[i] = found.first->second;
	}
	return twins;
}

}} // namespace zx::materials
