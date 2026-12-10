// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/predfields_compute.h"

#include <cstring>

namespace zs {

void ComputeSpansOut(const uint8_t *object, const std::vector<FieldSpan> &spans, std::vector<uint8_t> &blob)
{
	blob.clear();
	for (const FieldSpan &span : spans) blob.insert(blob.end(), object + span.Offset, object + span.Offset + span.Size);
}

bool ComputeSpansIn(uint8_t *object, const std::vector<FieldSpan> &spans, const std::vector<uint8_t> &blob)
{
	size_t total = 0;
	for (const FieldSpan &span : spans) total += span.Size;
	if (total != blob.size()) return false;
	size_t at = 0;
	for (const FieldSpan &span : spans)
	{
		if (span.Size > 0) memcpy(object + span.Offset, blob.data() + at, span.Size);
		at += span.Size;
	}
	return true;
}

void PredictedFieldRing::Save(unsigned tic, const std::vector<uint8_t> &blob)
{
	const size_t slot = tic % Blobs.size();
	Blobs[slot] = blob;
	Tics[slot] = tic;
	Held[slot] = true;
}

const std::vector<uint8_t> *PredictedFieldRing::At(unsigned tic) const
{
	const size_t slot = tic % Blobs.size();
	return Held[slot] && Tics[slot] == tic ? &Blobs[slot] : nullptr;
}

void PredictedFieldRing::Clear()
{
	for (size_t slot = 0; slot < Blobs.size(); slot++)
	{
		Blobs[slot].clear();
		Held[slot] = false;
	}
}

} // namespace zs
