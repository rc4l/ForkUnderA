// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which camera textures a frame's walk saw on a wall or a plane, so each is drawn again next frame as GL's binding it would have marked it.

#ifndef ZX_CAMERASEEN_COMPUTE_H
#define ZX_CAMERASEEN_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace frame {

// [Doruk-Aksoy] The cameras' textures as a table a walked surface is looked up in, where comparing each of thousands with every camera was 3% of an Ar Luminae frame.
class CamerasSeen
{
public:
	// [Doruk-Aksoy] A new frame's cameras by texture number, none seen; a number below zero is no texture.
	void Begin(const std::vector<int> &cameras);
	// [Doruk-Aksoy] A walked surface's texture.
	void Note(int texture) { if (Asks(texture)) m_state[texture] = kFound; }
	// [Doruk-Aksoy] Whether `texture` is a camera's and unseen so far, which lanes may ask together.
	bool Asks(int texture) const { return texture >= 0 && (size_t)texture < m_state.size() && m_state[texture] == kAsked; }
	// [rc4l] Whether camera texture `texture` was on a surface the walk saw.
	bool Seen(int texture) const { return texture >= 0 && (size_t)texture < m_state.size() && m_state[texture] == kFound; }

private:
	enum : unsigned char { kOther, kAsked, kFound };
	std::vector<unsigned char> m_state;
	std::vector<int> m_cameras;
};

}} // namespace zx::frame

#endif // ZX_CAMERASEEN_COMPUTE_H
