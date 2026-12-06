// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/inbackground_compute.h"

#include <utility>

namespace zx {

std::vector<std::future<std::string>> ComputeInBackground(const std::vector<std::string> &inputs, const std::function<std::string(const std::string &)> &fn)
{
	std::vector<std::future<std::string>> pending;
	pending.reserve(inputs.size());
	for (const std::string &input : inputs)
	{
		pending.push_back(std::async(std::launch::async, fn, input));
	}
	return pending;
}

std::vector<std::string> ComputeTakeResults(std::vector<std::future<std::string>> &pending)
{
	std::vector<std::string> results;
	results.reserve(pending.size());
	for (std::future<std::string> &result : pending)
	{
		results.push_back(result.get());
	}
	pending.clear();
	return results;
}

} // namespace zx
