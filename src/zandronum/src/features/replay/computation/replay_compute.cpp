// [rc4l] See replay_compute.h. Pure logic only — unit-tested at 100% line coverage off-engine.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "features/replay/computation/replay_compute.h"

#include <cstdio>

namespace zx {

int ComputeReplaySwitchFlags(bool built, int saved, int fixed)
{
	return built ? saved : fixed;
}

bool ComputeFrameDue(int64_t lastCaptureUs, int64_t nowUs, int targetFps)
{
	if (targetFps <= 0)
		return false;
	const int64_t intervalUs = 1000000 / targetFps;
	return (nowUs - lastCaptureUs) >= intervalUs;
}

bool ComputeStreamLive(unsigned framesIn, int64_t lastFrameUs, int64_t nowUs)
{
	return framesIn > 0 && nowUs - lastFrameUs <= 1000000;
}

int ComputeReplayPixelBytes(int format)
{
	return format == kReplayRGB24 ? 3 : 4;
}

void ComputeRowBand(int rows, int bands, int band, int &first, int &last)
{
	if (bands < 1) bands = 1;
	first = (int)((long long)rows * band / bands);
	last = (int)((long long)rows * (band + 1) / bands);
}

ScaledDims ComputeScaledDims(int srcW, int srcH, int maxH)
{
	int w = srcW;
	int h = srcH;
	if (maxH > 0 && srcH > maxH)
	{
		h = maxH;
		w = static_cast<int>(static_cast<int64_t>(srcW) * maxH / srcH);
	}
	// H.264 / NV12 need even dimensions; floor to even and keep a valid minimum surface.
	w &= ~1;
	h &= ~1;
	if (w < 2) w = 2;
	if (h < 2) h = 2;
	return ScaledDims{ w, h };
}

int ComputeRingCapacity(int durationSecs, int fps)
{
	if (durationSecs < 0) durationSecs = 0;
	if (fps < 1) fps = 1;
	return durationSecs * fps + 1;
}

void ComputeClipFilename(char *out, int outSize, const ClipStamp &s)
{
	if (out == nullptr || outSize <= 0)
		return;
	std::snprintf(out, static_cast<size_t>(outSize),
		"clip-%04d%02d%02d-%02d%02d%02d.mp4",
		s.year, s.month, s.day, s.hour, s.min, s.sec);
}

int ComputeClipStartIndex(const int64_t *tUs, const unsigned char *key, int count,
						  int64_t lastUs, int windowSecs)
{
	if (tUs == nullptr || key == nullptr || count <= 0)
		return -1;
	const int64_t cutoff = lastUs - static_cast<int64_t>(windowSecs) * 1000000;
	// Latest keyframe at/before the window start -> the clip is keyframe-aligned and covers the last
	// N seconds (a hair more, up to one GOP). Keep updating so we land on the newest such keyframe.
	int start = -1;
	for (int i = 0; i < count; ++i)
		if (key[i] && tUs[i] <= cutoff)
			start = i;
	if (start >= 0)
		return start;
	// Session shorter than the window: no keyframe sits before the cutoff, so start at the very
	// first keyframe (save whatever footage exists).
	for (int i = 0; i < count; ++i)
		if (key[i])
			return i;
	return -1; // nothing keyframed -> nothing decodable to save
}

PboAction ComputePboAction(bool haveBuffers, int curW, int curH, int reqW, int reqH)
{
	// Reuse only when we already own live buffers AND their size still matches. A framebuffer that
	// owns no buffers (fresh, or just after a GL context recreate on a video-mode switch) must always
	// allocate -- reusing a name from the destroyed context is the crash this guards against.
	if (haveBuffers && curW == reqW && curH == reqH)
		return PboAction::Reuse;
	return PboAction::Allocate;
}

int64_t ComputeRgbReadbackBytes(int reqW, int reqH)
{
	if (reqW <= 0 || reqH <= 0)
		return 0;
	return static_cast<int64_t>(reqW) * reqH * 3;
}

BottomUpView ComputeBottomUpView(int reqW, int reqH)
{
	if (reqW <= 0 || reqH <= 0)
		return BottomUpView{ 0, 0 };
	const int rowBytes = reqW * 3;
	return BottomUpView{ static_cast<int64_t>(reqH - 1) * rowBytes, -rowBytes };
}

int ComputeEncodableFramesAcrossSaves(const int *ops, int count, bool terminalFlushOnSave)
{
	bool encoderAtEof = false;
	int encoded = 0;
	for (int i = 0; i < count; ++i)
	{
		if (ops[i] == 1)                 // SaveClip
		{
			// A terminal flush (send_frame(NULL)) EOFs the live encoder for good; a non-destructive
			// save leaves it recording.
			if (terminalFlushOnSave) encoderAtEof = true;
		}
		else                             // AddFrame: rejected once the encoder is at EOF
		{
			if (!encoderAtEof) ++encoded;
		}
	}
	return encoded;
}

ClipsFolder ComputeClipsFolder(const char *givenUserDir, const std::string &videos, char sep)
{
	std::string given(givenUserDir != nullptr ? givenUserDir : "");
	while (given.size() > 1 && (given.back() == '/' || given.back() == '\\')) given.pop_back();
	if (!given.empty()) return { given, given + sep + "clips" };
	return { videos, videos + sep + "ZandroX" };
}

} // namespace zx
