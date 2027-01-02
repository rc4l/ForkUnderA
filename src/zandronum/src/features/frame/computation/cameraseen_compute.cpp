// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/computation/cameraseen_compute.h"

#include <algorithm>

namespace zx { namespace frame {

void CamerasSeen::Begin(const std::vector<int> &cameras)
{
	for (int t : m_cameras) m_state[t] = kOther;
	m_cameras.clear();
	for (int t : cameras) if (t >= 0) m_cameras.push_back(t);
	if (m_cameras.empty()) return;
	m_state.resize(std::max(m_state.size(), (size_t)*std::max_element(m_cameras.begin(), m_cameras.end()) + 1), kOther);
	for (int t : m_cameras) m_state[t] = kAsked;
}

}} // namespace zx::frame
