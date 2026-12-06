// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Work on each of a list of inputs started on threads of its own, its results taken back in order once they are wanted.

#ifndef ZX_INBACKGROUND_COMPUTE_H
#define ZX_INBACKGROUND_COMPUTE_H

#include <functional>
#include <future>
#include <string>
#include <vector>

namespace zx {

// [Doruk-Aksoy] Starts fn on each input, each on a thread of its own.
std::vector<std::future<std::string>> ComputeInBackground(const std::vector<std::string> &inputs, const std::function<std::string(const std::string &)> &fn);

// [Doruk-Aksoy] Waits for every result and hands them back in their inputs' order, leaving pending empty.
std::vector<std::string> ComputeTakeResults(std::vector<std::future<std::string>> &pending);

} // namespace zx

#endif // ZX_INBACKGROUND_COMPUTE_H
