// [Doruk-Aksoy] A script UI mode's own animated pointer: the frames a CLIENTSIDE script gives, which one shows when, at what size, and only over its mode.
//
// Pure: no engine, so it is tested on its own; features/acs-keyinput/uicursor.cpp holds the textures and the OS cursors.

#ifndef ZX_FEATURES_ACS_KEYINPUT_UICURSOR_COMPUTE_H
#define ZX_FEATURES_ACS_KEYINPUT_UICURSOR_COMPUTE_H

#include <array>
#include <cstdint>
#include <string>

namespace zx { namespace keyinput {

// [Doruk-Aksoy] The ACS function numbers, ACSF_fua_*, checked against p_acs.cpp's.
enum : int { kSetUiCursorFrame = 24140, kSetUiCursor = 24141 };
// [Doruk-Aksoy] Frames a pointer holds, its longest side on screen in pixels, and the tic rate it animates at.
enum : int { kUiCursorFrames = 16, kUiCursorMaxPixels = 128, kUiCursorTicRate = 35 };

// [Doruk-Aksoy] A pointer's size on screen.
struct UiCursorSize { int w, h; };

// [Doruk-Aksoy] The frame showing `tic` tics in, looping through each frame's tics; 0 with no frame that lasts.
int ComputeUiCursorFrameAt(const int *tics, int count, int64_t tic);

// [Doruk-Aksoy] The tics since `startMs` at the tic rate, never negative.
int64_t ComputeUiCursorTic(int64_t nowMs, int64_t startMs);

// [Doruk-Aksoy] An image's size on screen: `height` (16.16) of the screen's height tall, or its own with 0, the shape kept and the longest side at most kUiCursorMaxPixels.
UiCursorSize ComputeUiCursorSize(int imageW, int imageH, int screenH, int height);

// [Doruk-Aksoy] A hot spot `hot` of an image `from` pixels across, moved with it to `to` pixels and kept inside.
int ComputeUiCursorHot(int hot, int from, int to);

// [Doruk-Aksoy] Scales 4-byte pixels from a sw by sh image (rows `srcPitch` bytes apart) into dw by dh packed ones, nearest, as pixel art wants.
void ComputeScaleNearest(const uint8_t *src, int sw, int sh, int srcPitch, uint8_t *dst, int dw, int dh);

// [Doruk-Aksoy] Whether the script's pointer shows: it has frames, its mode holds the cursor now (no menu, console or chat over it), and the window has focus.
bool ComputeUiCursorShown(bool hasFrames, bool scriptCursor, bool windowActive);

// [Doruk-Aksoy] The frames a script listed and the pointer it applied from them.
class UiCursorState
{
public:
	// [Doruk-Aksoy] fua_SetUiCursorFrame: lists a frame for the next apply; 1 when index was one of the frames.
	int SetFrame(int index, const std::string &texture, int tics);
	// [Doruk-Aksoy] fua_SetUiCursor: the first `frames` listed (up to one that lasts no tics) become the pointer, 0 the engine's again; the frames applied.
	int Apply(int frames, int height, int hotX, int hotY);
	// [Doruk-Aksoy] The mode ended or lost the cursor: the engine's pointer again, and the list kept for nothing.
	void Clear();

	int Count() const { return count_; }
	const std::string &Texture(int frame) const { return applied_[frame].texture; }
	const int *Tics() const { return tics_.data(); }
	int Height() const { return height_; }
	int HotX() const { return hotX_; }
	int HotY() const { return hotY_; }
	// [Doruk-Aksoy] Changes with every apply and clear, so the glue knows to build its cursors again.
	int Generation() const { return generation_; }

private:
	struct Frame { std::string texture; int tics = 0; };
	std::array<Frame, kUiCursorFrames> listed_ {}, applied_ {};
	std::array<int, kUiCursorFrames> tics_ {};
	int count_ = 0, height_ = 0, hotX_ = 0, hotY_ = 0, generation_ = 0;
};

// [Doruk-Aksoy] Runs fua_SetUiCursorFrame (with `texture` its name) or fua_SetUiCursor; 0 for a script not allowed, as the other fua_ key functions.
int ComputeUiCursorCall(UiCursorState &state, int func, const int *args, int argCount, const char *texture, bool allowed);

}} // namespace zx::keyinput

#endif
