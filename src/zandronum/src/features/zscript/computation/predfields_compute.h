// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A client's predicted script fields of its own pawn as bytes: the spans they take in the object, copied out to one blob and back, and a blob kept per tic.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zs {

// [rc4l] One field's bytes in an object.
struct FieldSpan
{
	size_t Offset;
	size_t Size;
};

// [rc4l] The object's bytes of each span, in order, as one blob.
void ComputeSpansOut(const uint8_t *object, const std::vector<FieldSpan> &spans, std::vector<uint8_t> &blob);

// [rc4l] Writes a blob ComputeSpansOut made back into the object's spans; false, writing nothing, when it is not their size.
bool ComputeSpansIn(uint8_t *object, const std::vector<FieldSpan> &spans, const std::vector<uint8_t> &blob);

// [rc4l] A blob per tic in a ring of slots, each slot knowing the tic it holds.
class PredictedFieldRing
{
public:
	explicit PredictedFieldRing(unsigned slots) : Blobs(slots), Tics(slots, 0), Held(slots, false) {}
	void Save(unsigned tic, const std::vector<uint8_t> &blob);
	// [rc4l] The blob saved for tic, null when its slot holds another tic or none.
	const std::vector<uint8_t> *At(unsigned tic) const;
	void Clear();

private:
	std::vector<std::vector<uint8_t>> Blobs;
	std::vector<unsigned> Tics;
	std::vector<bool> Held;
};

} // namespace zs
