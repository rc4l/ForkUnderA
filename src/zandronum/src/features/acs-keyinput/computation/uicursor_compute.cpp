// [Doruk-Aksoy] A script UI mode's own animated pointer, see uicursor_compute.h.

#include "uicursor_compute.h"

#include <algorithm>
#include <cstring>

namespace zx { namespace keyinput {

int ComputeUiCursorFrameAt(const int *tics, int count, int64_t tic)
{
	int64_t total = 0;
	for (int i = 0; i < count; i++)
		total += tics[i];
	if (total <= 0)
		return 0;
	int64_t at = (tic % total + total) % total;
	// [Doruk-Aksoy] Past every earlier frame's tics, it is the last.
	for (int i = 0; i + 1 < count; i++)
	{
		if (at < tics[i])
			return i;
		at -= tics[i];
	}
	return count - 1;
}

int64_t ComputeUiCursorTic(int64_t nowMs, int64_t startMs)
{
	return nowMs > startMs ? (nowMs - startMs) * kUiCursorTicRate / 1000 : 0;
}

UiCursorSize ComputeUiCursorSize(int imageW, int imageH, int screenH, int height)
{
	if (imageW <= 0 || imageH <= 0)
		return UiCursorSize { 0, 0 };
	int64_t h = height > 0 && screenH > 0 ? (static_cast<int64_t>(screenH) * height + 32768) / 65536 : imageH;
	int64_t w = (h * imageW + imageH / 2) / imageH;
	// [Doruk-Aksoy] The longest side caps both, so the shape holds at the cap too.
	const int64_t longest = std::max(w, h);
	if (longest > kUiCursorMaxPixels)
	{
		w = w * kUiCursorMaxPixels / longest;
		h = h * kUiCursorMaxPixels / longest;
	}
	return UiCursorSize { static_cast<int>(std::max<int64_t>(w, 1)), static_cast<int>(std::max<int64_t>(h, 1)) };
}

int ComputeUiCursorHot(int hot, int from, int to)
{
	if (from <= 0 || to <= 0)
		return 0;
	const int64_t scaled = static_cast<int64_t>(hot) * to / from;
	return static_cast<int>(std::min<int64_t>(std::max<int64_t>(scaled, 0), to - 1));
}

void ComputeScaleNearest(const uint8_t *src, int sw, int sh, int srcPitch, uint8_t *dst, int dw, int dh)
{
	for (int y = 0; y < dh; y++)
	{
		const uint8_t *row = src + static_cast<int64_t>(y) * sh / dh * srcPitch;
		for (int x = 0; x < dw; x++)
			std::memcpy(dst + (static_cast<int64_t>(y) * dw + x) * 4, row + static_cast<int64_t>(x) * sw / dw * 4, 4);
	}
}

bool ComputeUiCursorShown(bool hasFrames, bool scriptCursor, bool windowActive)
{
	return hasFrames && scriptCursor && windowActive;
}

int UiCursorState::SetFrame(int index, const std::string &texture, int tics)
{
	if (index < 0 || index >= kUiCursorFrames)
		return 0;
	listed_[index] = Frame { texture, tics };
	return 1;
}

int UiCursorState::Apply(int frames, int height, int hotX, int hotY)
{
	int count = 0;
	// [Doruk-Aksoy] A frame that lasts no tics ends the list, so one call can shorten it.
	while (count < std::min(frames, static_cast<int>(kUiCursorFrames)) && listed_[count].tics > 0)
	{
		applied_[count] = listed_[count];
		tics_[count] = listed_[count].tics;
		count++;
	}
	count_ = count;
	height_ = std::max(height, 0);
	hotX_ = std::max(hotX, 0);
	hotY_ = std::max(hotY, 0);
	generation_++;
	return count;
}

void UiCursorState::Clear()
{
	if (count_ == 0)
		return;
	count_ = 0;
	generation_++;
}

int ComputeUiCursorCall(UiCursorState &state, int func, const int *args, int argCount, const char *texture, bool allowed)
{
	if (!allowed)
		return 0;
	if (func == kSetUiCursorFrame)
		return argCount >= 3 ? state.SetFrame(args[0], texture != nullptr ? texture : "", args[2]) : 0;
	if (func == kSetUiCursor)
		return argCount >= 4 ? state.Apply(args[0], args[1], args[2], args[3]) : 0;
	return 0;
}

}} // namespace zx::keyinput
