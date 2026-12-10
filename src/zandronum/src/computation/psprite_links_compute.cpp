// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "computation/psprite_links_compute.h"

void ComputePSpriteLinks(const bool *active, size_t count, int *next, int *head)
{
	int after = -1;
	for (size_t i = count; i-- > 0;)
	{
		next[i] = after;
		if (active[i]) after = int(i);
	}
	*head = after;
}

void ComputeLayerReuse(const int *held, size_t heldCount, const int *brought, size_t broughtCount, int *reuse, bool *removes)
{
	for (size_t h = 0; h < heldCount; h++) removes[h] = true;
	for (size_t b = 0; b < broughtCount; b++)
	{
		reuse[b] = -1;
		for (size_t h = 0; h < heldCount; h++)
		{
			if (held[h] == brought[b] && removes[h])
			{
				reuse[b] = int(h);
				removes[h] = false;
				break;
			}
		}
	}
}
