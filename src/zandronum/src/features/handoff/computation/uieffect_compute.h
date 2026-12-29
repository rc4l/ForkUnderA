// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The UI effect the handoff runs, and one made from a call that owns what it needs, such as a path from a command's arguments.

#ifndef ZX_UIEFFECT_COMPUTE_H
#define ZX_UIEFFECT_COMPUTE_H

#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

namespace zx { namespace handoff {

// [rc4l] A UI effect: run(a, b) in the handoff.
struct UIEffect
{
	void (*run)(intptr_t a, intptr_t b);
	intptr_t a, b;
};

// [Doruk-Aksoy] An effect holding call by value, to run exactly once, which frees it.
template <typename F> UIEffect ComputeOwnedEffect(F &&call)
{
	typedef typename std::decay<F>::type Call;
	return { [](intptr_t p, intptr_t) { const std::unique_ptr<Call> owned(reinterpret_cast<Call *>(p)); (*owned)(); },
		reinterpret_cast<intptr_t>(new Call(std::forward<F>(call))), 0 };
}

}} // namespace zx::handoff

#endif // ZX_UIEFFECT_COMPUTE_H
